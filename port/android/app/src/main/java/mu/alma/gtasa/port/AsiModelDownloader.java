package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.RandomAccessFile;
import java.net.HttpURLConnection;
import java.net.URI;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * EOL (65) P02: Resumable HTTPS model downloader and offline importer with strict integrity checks.
 * Uses long for all sizes/offsets/progress (supports > 2 GiB models such as Qwen3-4B Q4_K_M).
 * Never stores temporary signed CDN URLs, never appends HTTP 200 responses onto partial files,
 * validates redirects against official Hugging Face hosts, verifies SHA-256 and GGUF header before
 * atomic installation, and never deletes an existing valid model on failure.
 * Pure Java (pluggable HttpOpener & NetworkProbe) for full host unit testing.
 */
final class AsiModelDownloader {
    static final int BUFFER_BYTES = 64 * 1024;
    static final int MAX_REDIRECTS = 5;
    static final int MAX_RETRIES = 4;
    static final long META_CHECKPOINT_BYTES = 2L * 1024L * 1024L;
    static final long META_CHECKPOINT_MS = 1500L;

    enum State {
        NOT_INSTALLED,
        CHECKING,
        READY_TO_DOWNLOAD,
        DOWNLOADING,
        PAUSED,
        WAITING_FOR_NETWORK,
        WAITING_FOR_WIFI,
        VERIFYING,
        INSTALLING,
        INSTALLED,
        FAILED,
        CORRUPTED,
        CANCELLED,
        INSUFFICIENT_STORAGE,
        UNSUPPORTED_DEVICE
    }

    static final class Snapshot {
        final String modelId;
        final State state;
        final long downloadedBytes;
        final long totalBytes;
        final long speedBytesPerSec;
        final long etaSeconds;
        final String message;

        Snapshot(String modelId, State state, long downloadedBytes, long totalBytes,
                 long speedBytesPerSec, long etaSeconds, String message) {
            this.modelId = modelId;
            this.state = state;
            this.downloadedBytes = downloadedBytes;
            this.totalBytes = totalBytes;
            this.speedBytesPerSec = speedBytesPerSec;
            this.etaSeconds = etaSeconds;
            this.message = message == null ? "" : message;
        }

        int percent() {
            if (totalBytes <= 0L) {
                return 0;
            }
            if (downloadedBytes >= totalBytes) {
                return 100;
            }
            return (int) Math.min(99L, (downloadedBytes * 100L) / totalBytes);
        }
    }

    interface ProgressListener {
        void onProgress(Snapshot snapshot);
    }

    interface HttpOpener {
        HttpURLConnection open(String url) throws IOException;
    }

    interface NetworkProbe {
        boolean isConnected();
        boolean isWifiOrUnmetered();
    }

    interface Sleeper {
        void sleep(long ms) throws InterruptedException;
    }

    static final class UrlValidator {
        private UrlValidator() {
        }

        static boolean isAllowed(String url) {
            return AsiAiCatalog.isAllowedUrl(url);
        }
    }

    private static final Set<String> ACTIVE_MODELS = new HashSet<String>();
    private static final Object ACTIVE_LOCK = new Object();

    private final AsiAiStorage storage;
    private final HttpOpener httpOpener;
    private final NetworkProbe networkProbe;
    private final Sleeper sleeper;
    private final UrlPolicy urlPolicy;
    private final AtomicBoolean pauseRequested = new AtomicBoolean(false);
    private final AtomicBoolean cancelRequested = new AtomicBoolean(false);

    interface UrlPolicy {
        boolean isAllowed(String url);
    }

    AsiModelDownloader(AsiAiStorage storage, NetworkProbe networkProbe) {
        this(storage,
                url -> (HttpURLConnection) new URL(url).openConnection(),
                networkProbe,
                Thread::sleep,
                UrlValidator::isAllowed);
    }

    /** Host-test constructor with injectable HTTP opener, sleeper, and URL policy. */
    AsiModelDownloader(AsiAiStorage storage, HttpOpener httpOpener, NetworkProbe networkProbe,
                       Sleeper sleeper, UrlPolicy urlPolicy) {
        this.storage = storage;
        this.httpOpener = httpOpener;
        this.networkProbe = networkProbe;
        this.sleeper = sleeper;
        this.urlPolicy = urlPolicy;
    }

    void requestPause() {
        pauseRequested.set(true);
    }

    void requestCancel() {
        cancelRequested.set(true);
    }

    void resetFlags() {
        pauseRequested.set(false);
        cancelRequested.set(false);
    }

    static boolean isDownloading(String modelId) {
        synchronized (ACTIVE_LOCK) {
            return ACTIVE_MODELS.contains(modelId);
        }
    }

    /** Reads persisted status for UI without loading the model or touching the network. */
    Snapshot inspectStatus(AsiAiCatalog.ModelSpec spec, boolean abi64, long freeStorageBytes) {
        if (spec == null) {
            return new Snapshot("", State.NOT_INSTALLED, 0L, 0L, 0L, -1L, "Model tidak dipilih");
        }
        if (storage.isModelInstalled(spec)) {
            return new Snapshot(spec.modelId, State.INSTALLED, spec.expectedSize, spec.expectedSize,
                    0L, 0L, "Model terpasang dan siap dipakai offline.");
        }
        if (!abi64) {
            return new Snapshot(spec.modelId, State.UNSUPPORTED_DEVICE, 0L, spec.expectedSize,
                    0L, -1L, "Perangkat ARMv7 tidak mendukung runtime AI ARM64.");
        }
        File part = storage.partialFile(spec);
        long partLen = part.isFile() ? part.length() : 0L;
        if (partLen > spec.expectedSize) {
            partLen = 0L;
        }
        Map<String, String> meta = readMeta(storage.downloadMetaFile(spec));
        String savedState = meta.get("state");
        if (partLen > 0L) {
            State st = State.PAUSED;
            if (State.WAITING_FOR_NETWORK.name().equals(savedState)) {
                st = State.WAITING_FOR_NETWORK;
            } else if (State.WAITING_FOR_WIFI.name().equals(savedState)) {
                st = State.WAITING_FOR_WIFI;
            } else if (State.FAILED.name().equals(savedState)) {
                st = State.FAILED;
            } else if (State.CORRUPTED.name().equals(savedState)) {
                st = State.CORRUPTED;
            }
            return new Snapshot(spec.modelId, st, partLen, spec.expectedSize, 0L, -1L,
                    "Unduhan tersimpan sebagian (" + AsiAiCatalog.formatBytes(partLen) + "). Siap dilanjutkan.");
        }
        long need = spec.requiredFreeStorageBytes(0L);
        if (freeStorageBytes >= 0L && !storage.hasEnoughSpace(freeStorageBytes, need)) {
            return new Snapshot(spec.modelId, State.INSUFFICIENT_STORAGE, 0L, spec.expectedSize, 0L, -1L,
                    "Ruang kurang: butuh " + AsiAiCatalog.formatBytes(need)
                            + ", tersedia " + AsiAiCatalog.formatBytes(freeStorageBytes));
        }
        return new Snapshot(spec.modelId, State.READY_TO_DOWNLOAD, 0L, spec.expectedSize, 0L, -1L,
                "Siap diunduh (" + spec.sizeLabel() + ").");
    }

    /** Executes a full resumable download with validation and atomic install. */
    Snapshot download(AsiAiCatalog.ModelSpec spec, boolean abi64, long freeStorageBytes,
                      boolean wifiOnly, boolean mobileDataConfirmed, ProgressListener listener) {
        resetFlags();
        storage.ensureDirs();
        if (spec == null) {
            return emit(listener, new Snapshot("", State.FAILED, 0L, 0L, 0L, -1L, "Spesifikasi model tidak valid."));
        }
        if (!abi64) {
            return emit(listener, new Snapshot(spec.modelId, State.UNSUPPORTED_DEVICE, 0L, spec.expectedSize,
                    0L, -1L, "Runtime AI hanya mendukung ARM64 (arm64-v8a)."));
        }
        synchronized (ACTIVE_LOCK) {
            if (!ACTIVE_MODELS.add(spec.modelId)) {
                return emit(listener, new Snapshot(spec.modelId, State.FAILED, 0L, spec.expectedSize,
                        0L, -1L, "Unduhan untuk model ini sedang berjalan."));
            }
        }
        try {
            return runDownloadLocked(spec, freeStorageBytes, wifiOnly, mobileDataConfirmed, listener);
        } finally {
            synchronized (ACTIVE_LOCK) {
                ACTIVE_MODELS.remove(spec.modelId);
            }
        }
    }

    private Snapshot runDownloadLocked(AsiAiCatalog.ModelSpec spec, long freeStorageBytes,
                                       boolean wifiOnly, boolean mobileDataConfirmed, ProgressListener listener) {
        String sourceUrl = spec.downloadUrl();
        if (!urlPolicy.isAllowed(sourceUrl)) {
            return emit(listener, new Snapshot(spec.modelId, State.FAILED, 0L, spec.expectedSize,
                    0L, -1L, "URL sumber model tidak berada di daftar resmi."));
        }
        File part = storage.partialFile(spec);
        File metaFile = storage.downloadMetaFile(spec);
        Map<String, String> meta = readMeta(metaFile);
        String savedEtag = meta.get("etag");
        if (savedEtag == null) {
            savedEtag = "";
        }
        String savedSha = meta.get("sha256");
        if (savedSha != null && !savedSha.isEmpty() && !savedSha.equalsIgnoreCase(spec.sha256)) {
            storage.clearPartialDownload(spec);
            savedEtag = "";
        }

        long existing = part.isFile() ? part.length() : 0L;
        if (existing > spec.expectedSize) {
            storage.clearPartialDownload(spec);
            existing = 0L;
            savedEtag = "";
        }

        emit(listener, new Snapshot(spec.modelId, State.CHECKING, existing, spec.expectedSize, 0L, -1L,
                "Memeriksa penyimpanan dan jaringan..."));

        long requiredFree = spec.requiredFreeStorageBytes(existing);
        if (!storage.hasEnoughSpace(freeStorageBytes, requiredFree)) {
            saveMeta(metaFile, spec, existing, savedEtag, State.INSUFFICIENT_STORAGE);
            return emit(listener, new Snapshot(spec.modelId, State.INSUFFICIENT_STORAGE, existing, spec.expectedSize,
                    0L, -1L, "Ruang penyimpanan kurang. Butuh " + AsiAiCatalog.formatBytes(requiredFree)
                    + ", tersedia " + AsiAiCatalog.formatBytes(freeStorageBytes) + "."));
        }

        if (networkProbe != null) {
            if (!networkProbe.isConnected()) {
                saveMeta(metaFile, spec, existing, savedEtag, State.WAITING_FOR_NETWORK);
                return emit(listener, new Snapshot(spec.modelId, State.WAITING_FOR_NETWORK, existing, spec.expectedSize,
                        0L, -1L, "Tidak ada koneksi internet. Progres disimpan."));
            }
            if (!networkProbe.isWifiOrUnmetered() && (wifiOnly || !mobileDataConfirmed)) {
                saveMeta(metaFile, spec, existing, savedEtag, State.WAITING_FOR_WIFI);
                return emit(listener, new Snapshot(spec.modelId, State.WAITING_FOR_WIFI, existing, spec.expectedSize,
                        0L, -1L, wifiOnly ? "Menunggu jaringan Wi-Fi (opsi Wi-Fi only aktif)."
                        : "Konfirmasi penggunaan data seluler diperlukan."));
            }
        }

        int attempt = 0;
        while (existing < spec.expectedSize) {
            if (cancelRequested.get()) {
                storage.clearPartialDownload(spec);
                return emit(listener, new Snapshot(spec.modelId, State.CANCELLED, 0L, spec.expectedSize,
                        0L, -1L, "Unduhan dibatalkan."));
            }
            if (pauseRequested.get()) {
                saveMeta(metaFile, spec, existing, savedEtag, State.PAUSED);
                return emit(listener, new Snapshot(spec.modelId, State.PAUSED, existing, spec.expectedSize,
                        0L, -1L, "Unduhan dijeda."));
            }

            HttpURLConnection conn = null;
            try {
                boolean requestedRange = existing > 0L;
                conn = openFollowingRedirects(sourceUrl, requestedRange ? existing : 0L, savedEtag);
                int code = conn.getResponseCode();

                if (code == 403) {
                    saveMeta(metaFile, spec, existing, savedEtag, State.FAILED);
                    return emit(listener, new Snapshot(spec.modelId, State.FAILED, existing, spec.expectedSize,
                            0L, -1L, "Akses ditolak server (HTTP 403)."));
                }
                if (code == 404) {
                    saveMeta(metaFile, spec, existing, savedEtag, State.FAILED);
                    return emit(listener, new Snapshot(spec.modelId, State.FAILED, existing, spec.expectedSize,
                            0L, -1L, "File model tidak ditemukan di revisi yang dipin (HTTP 404)."));
                }
                if (code == 416) {
                    // Range invalid (file upstream changed or partial corrupt): reset cleanly once.
                    storage.clearPartialDownload(spec);
                    existing = 0L;
                    savedEtag = "";
                    attempt++;
                    if (attempt > MAX_RETRIES) {
                        return emit(listener, new Snapshot(spec.modelId, State.FAILED, 0L, spec.expectedSize,
                                0L, -1L, "Server menolak resume (HTTP 416). Silakan ulangi unduhan."));
                    }
                    continue;
                }
                if (code == 429 || (code >= 500 && code <= 599)) {
                    attempt++;
                    if (attempt > MAX_RETRIES) {
                        saveMeta(metaFile, spec, existing, savedEtag, State.FAILED);
                        return emit(listener, new Snapshot(spec.modelId, State.FAILED, existing, spec.expectedSize,
                                0L, -1L, "Server sibuk/gangguan (HTTP " + code + "). Coba lagi nanti."));
                    }
                    long backoffMs = retryDelayMs(conn.getHeaderField("Retry-After"), attempt);
                    emit(listener, new Snapshot(spec.modelId, State.WAITING_FOR_NETWORK, existing, spec.expectedSize,
                            0L, -1L, "HTTP " + code + ", mencoba ulang (" + attempt + "/" + MAX_RETRIES + ")..."));
                    sleepInterruptible(backoffMs);
                    continue;
                }
                if (code != 200 && code != 206) {
                    saveMeta(metaFile, spec, existing, savedEtag, State.FAILED);
                    return emit(listener, new Snapshot(spec.modelId, State.FAILED, existing, spec.expectedSize,
                            0L, -1L, "Respons HTTP tidak terduga: " + code));
                }

                String responseEtag = firstNonEmpty(conn.getHeaderField("X-Linked-ETag"), conn.getHeaderField("ETag"));
                boolean append = false;
                if (code == 206) {
                    String contentRange = conn.getHeaderField("Content-Range");
                    if (!isValidContentRange(contentRange, existing, spec.expectedSize)) {
                        storage.clearPartialDownload(spec);
                        existing = 0L;
                        savedEtag = "";
                        return emit(listener, new Snapshot(spec.modelId, State.CORRUPTED, 0L, spec.expectedSize,
                                0L, -1L, "Header Content-Range tidak valid. File parsial direset."));
                    }
                    if (!savedEtag.isEmpty() && !responseEtag.isEmpty() && !savedEtag.equals(responseEtag)) {
                        storage.clearPartialDownload(spec);
                        existing = 0L;
                        savedEtag = responseEtag;
                        attempt++;
                        if (attempt > MAX_RETRIES) {
                            return emit(listener, new Snapshot(spec.modelId, State.FAILED, 0L, spec.expectedSize,
                                    0L, -1L, "Identitas file upstream berubah (ETag tidak cocok)."));
                        }
                        continue;
                    }
                    long contentLen = headerLong(conn, "Content-Length");
                    if (contentLen > 0L && existing + contentLen != spec.expectedSize) {
                        storage.clearPartialDownload(spec);
                        existing = 0L;
                        savedEtag = "";
                        return emit(listener, new Snapshot(spec.modelId, State.CORRUPTED, 0L, spec.expectedSize,
                                0L, -1L, "Content-Length resume tidak cocok dengan ukuran model."));
                    }
                    append = true;
                } else {
                    // HTTP 200: NEVER append onto old partial data even if we sent Range!
                    long contentLen = headerLong(conn, "Content-Length");
                    if (contentLen > 0L && contentLen != spec.expectedSize) {
                        saveMeta(metaFile, spec, 0L, "", State.FAILED);
                        return emit(listener, new Snapshot(spec.modelId, State.FAILED, 0L, spec.expectedSize,
                                0L, -1L, "Ukuran file server tidak cocok (" + contentLen
                                + " != " + spec.expectedSize + ")."));
                    }
                    existing = 0L;
                    append = false;
                    if (!responseEtag.isEmpty()) {
                        savedEtag = responseEtag;
                    }
                }
                if (savedEtag.isEmpty() && !responseEtag.isEmpty()) {
                    savedEtag = responseEtag;
                }
                saveMeta(metaFile, spec, existing, savedEtag, State.DOWNLOADING);

                // Stream response to .part file
                long received = streamToPart(conn.getInputStream(), part, existing, append, spec, metaFile,
                        savedEtag, listener);
                existing = received;
                if (cancelRequested.get()) {
                    storage.clearPartialDownload(spec);
                    return emit(listener, new Snapshot(spec.modelId, State.CANCELLED, 0L, spec.expectedSize,
                            0L, -1L, "Unduhan dibatalkan."));
                }
                if (pauseRequested.get()) {
                    saveMeta(metaFile, spec, existing, savedEtag, State.PAUSED);
                    return emit(listener, new Snapshot(spec.modelId, State.PAUSED, existing, spec.expectedSize,
                            0L, -1L, "Unduhan dijeda."));
                }
                if (existing > spec.expectedSize) {
                    storage.clearPartialDownload(spec);
                    return emit(listener, new Snapshot(spec.modelId, State.CORRUPTED, 0L, spec.expectedSize,
                            0L, -1L, "Data unduhan melebihi ukuran yang diharapkan."));
                }
                if (existing < spec.expectedSize) {
                    attempt++;
                    if (attempt > MAX_RETRIES) {
                        saveMeta(metaFile, spec, existing, savedEtag, State.WAITING_FOR_NETWORK);
                        return emit(listener, new Snapshot(spec.modelId, State.WAITING_FOR_NETWORK, existing,
                                spec.expectedSize, 0L, -1L, "Koneksi terputus. Progres disimpan untuk dilanjutkan."));
                    }
                    sleepInterruptible(retryDelayMs(null, attempt));
                }
            } catch (DisallowedRedirectException e) {
                saveMeta(metaFile, spec, existing, savedEtag, State.FAILED);
                return emit(listener, new Snapshot(spec.modelId, State.FAILED, existing, spec.expectedSize,
                        0L, -1L, e.getMessage()));
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
                saveMeta(metaFile, spec, existing, savedEtag, State.PAUSED);
                return emit(listener, new Snapshot(spec.modelId, State.PAUSED, existing, spec.expectedSize,
                        0L, -1L, "Unduhan dijeda."));
            } catch (IOException e) {
                if (part.isFile()) {
                    existing = Math.min(part.length(), spec.expectedSize);
                }
                attempt++;
                if (attempt > MAX_RETRIES) {
                    saveMeta(metaFile, spec, existing, savedEtag, State.WAITING_FOR_NETWORK);
                    return emit(listener, new Snapshot(spec.modelId, State.WAITING_FOR_NETWORK, existing,
                            spec.expectedSize, 0L, -1L, "Jaringan bermasalah: " + e.getMessage()));
                }
                try {
                    sleepInterruptible(retryDelayMs(null, attempt));
                } catch (InterruptedException ie) {
                    Thread.currentThread().interrupt();
                    saveMeta(metaFile, spec, existing, savedEtag, State.PAUSED);
                    return emit(listener, new Snapshot(spec.modelId, State.PAUSED, existing, spec.expectedSize,
                            0L, -1L, "Unduhan dijeda."));
                }
            } finally {
                if (conn != null) {
                    conn.disconnect();
                }
            }
        }

        // Strict verification & atomic installation
        Snapshot result = verifyAndInstall(part, spec, listener, true);
        if (result.state == State.INSTALLED) {
            File m = storage.downloadMetaFile(spec);
            if (m.exists()) {
                m.delete();
            }
        }
        return result;
    }

    private long streamToPart(InputStream in, File part, long startOffset, boolean append,
                              AsiAiCatalog.ModelSpec spec, File metaFile, String etag,
                              ProgressListener listener) throws IOException {
        byte[] buf = new byte[BUFFER_BYTES];
        long current = startOffset;
        long windowStartMs = System.currentTimeMillis();
        long windowStartBytes = startOffset;
        long lastMetaMs = windowStartMs;
        long lastMetaBytes = startOffset;
        long lastEmitMs = 0L;

        RandomAccessFile raf = new RandomAccessFile(part, "rw");
        try {
            if (append) {
                raf.seek(startOffset);
            } else {
                raf.setLength(0L);
                raf.seek(0L);
            }
            while (!pauseRequested.get() && !cancelRequested.get()) {
                int n = in.read(buf);
                if (n <= 0) {
                    break;
                }
                if (current + n > spec.expectedSize) {
                    raf.write(buf, 0, n);
                    current += n;
                    break;
                }
                raf.write(buf, 0, n);
                current += n;

                long now = System.currentTimeMillis();
                if (now - lastMetaMs >= META_CHECKPOINT_MS || current - lastMetaBytes >= META_CHECKPOINT_BYTES) {
                    saveMeta(metaFile, spec, current, etag, State.DOWNLOADING);
                    lastMetaMs = now;
                    lastMetaBytes = current;
                }
                if (now - lastEmitMs >= 200L || current == spec.expectedSize) {
                    long dt = Math.max(1L, now - windowStartMs);
                    long speed = ((current - windowStartBytes) * 1000L) / dt;
                    long remaining = Math.max(0L, spec.expectedSize - current);
                    long eta = speed > 0L ? remaining / speed : -1L;
                    emit(listener, new Snapshot(spec.modelId, State.DOWNLOADING, current, spec.expectedSize,
                            Math.max(0L, speed), eta, "Mengunduh..."));
                    lastEmitMs = now;
                    if (dt > 5000L) {
                        windowStartMs = now;
                        windowStartBytes = current;
                    }
                }
            }
        } finally {
            raf.close();
            try {
                in.close();
            } catch (IOException ignored) {
            }
        }
        return current;
    }

    /** Offline import from a local stream (e.g. Android SAF picker). Does not touch existing valid model on error. */
    Snapshot importOfflineModel(InputStream input, long knownSize, AsiAiCatalog.ModelSpec spec,
                                long freeStorageBytes, ProgressListener listener) {
        resetFlags();
        storage.ensureDirs();
        if (input == null || spec == null) {
            return emit(listener, new Snapshot(spec == null ? "" : spec.modelId, State.FAILED, 0L,
                    spec == null ? 0L : spec.expectedSize, 0L, -1L, "Sumber file impor tidak valid."));
        }
        synchronized (ACTIVE_LOCK) {
            if (!ACTIVE_MODELS.add(spec.modelId)) {
                return emit(listener, new Snapshot(spec.modelId, State.FAILED, 0L, spec.expectedSize,
                        0L, -1L, "Operasi lain untuk model ini sedang berjalan."));
            }
        }
        File staged = storage.importTempFile(spec);
        try {
            if (knownSize > 0L && knownSize != spec.expectedSize) {
                return emit(listener, new Snapshot(spec.modelId, State.CORRUPTED, 0L, spec.expectedSize,
                        0L, -1L, "Ukuran file impor tidak cocok (" + knownSize
                        + " != " + spec.expectedSize + ")."));
            }
            long need = spec.requiredFreeStorageBytes(0L);
            if (!storage.hasEnoughSpace(freeStorageBytes, need)) {
                return emit(listener, new Snapshot(spec.modelId, State.INSUFFICIENT_STORAGE, 0L, spec.expectedSize,
                        0L, -1L, "Ruang penyimpanan tidak cukup untuk impor (" + AsiAiCatalog.formatBytes(need) + ")."));
            }
            byte[] buf = new byte[BUFFER_BYTES];
            long copied = 0L;
            long lastEmit = 0L;
            try (FileOutputStream out = new FileOutputStream(staged)) {
                int n;
                while ((n = input.read(buf)) > 0) {
                    if (cancelRequested.get()) {
                        staged.delete();
                        return emit(listener, new Snapshot(spec.modelId, State.CANCELLED, 0L, spec.expectedSize,
                                0L, -1L, "Impor model dibatalkan."));
                    }
                    copied += n;
                    if (copied > spec.expectedSize) {
                        staged.delete();
                        return emit(listener, new Snapshot(spec.modelId, State.CORRUPTED, copied, spec.expectedSize,
                                0L, -1L, "File impor lebih besar dari spesifikasi model."));
                    }
                    out.write(buf, 0, n);
                    long now = System.currentTimeMillis();
                    if (now - lastEmit >= 200L || copied == spec.expectedSize) {
                        emit(listener, new Snapshot(spec.modelId, State.DOWNLOADING, copied, spec.expectedSize,
                                0L, -1L, "Menyalin file model lokal..."));
                        lastEmit = now;
                    }
                }
            }
            if (copied != spec.expectedSize) {
                staged.delete();
                return emit(listener, new Snapshot(spec.modelId, State.CORRUPTED, copied, spec.expectedSize,
                        0L, -1L, "File impor terpotong (" + copied + " / " + spec.expectedSize + " byte)."));
            }
            return verifyAndInstall(staged, spec, listener, true);
        } catch (IOException e) {
            if (staged.exists()) {
                staged.delete();
            }
            return emit(listener, new Snapshot(spec.modelId, State.FAILED, 0L, spec.expectedSize,
                    0L, -1L, "Gagal mengimpor file model: " + e.getMessage()));
        } finally {
            synchronized (ACTIVE_LOCK) {
                ACTIVE_MODELS.remove(spec.modelId);
            }
        }
    }

    /** Re-verifies an already installed model file without deleting it if valid. */
    Snapshot verifyInstalled(AsiAiCatalog.ModelSpec spec, ProgressListener listener) {
        if (spec == null) {
            return emit(listener, new Snapshot("", State.FAILED, 0L, 0L, 0L, -1L, "Model tidak dipilih."));
        }
        File f = storage.modelFile(spec);
        if (!f.isFile()) {
            return emit(listener, new Snapshot(spec.modelId, State.NOT_INSTALLED, 0L, spec.expectedSize,
                    0L, -1L, "File model tidak ditemukan."));
        }
        return verifyAndInstall(f, spec, listener, false);
    }

    private Snapshot verifyAndInstall(File staged, AsiAiCatalog.ModelSpec spec, ProgressListener listener,
                                      boolean moveToModels) {
        emit(listener, new Snapshot(spec.modelId, State.VERIFYING, spec.expectedSize, spec.expectedSize,
                0L, -1L, "Memverifikasi ukuran, SHA-256, dan header GGUF..."));
        if (!staged.isFile() || staged.length() != spec.expectedSize) {
            if (moveToModels && staged.exists()) {
                staged.delete();
            }
            return emit(listener, new Snapshot(spec.modelId, State.CORRUPTED, 0L, spec.expectedSize,
                    0L, -1L, "Ukuran file tidak cocok setelah selesai."));
        }
        String actualSha = computeSha256Streaming(staged);
        if (actualSha.isEmpty() || !actualSha.equalsIgnoreCase(spec.sha256)) {
            if (moveToModels && staged.exists()) {
                staged.delete();
            }
            return emit(listener, new Snapshot(spec.modelId, State.CORRUPTED, 0L, spec.expectedSize,
                    0L, -1L, "SHA-256 tidak cocok (file rusak atau berubah)."));
        }
        GgufHeaderValidator.Info gguf = GgufHeaderValidator.validate(staged, spec.architecture);
        if (!gguf.valid) {
            if (moveToModels && staged.exists()) {
                staged.delete();
            }
            return emit(listener, new Snapshot(spec.modelId, State.CORRUPTED, 0L, spec.expectedSize,
                    0L, -1L, "Header GGUF tidak valid: " + gguf.error));
        }
        if (moveToModels) {
            emit(listener, new Snapshot(spec.modelId, State.INSTALLING, spec.expectedSize, spec.expectedSize,
                    0L, -1L, "Memasang model secara atomik..."));
            File finalFile = storage.modelFile(spec);
            if (!storage.installAtomically(staged, finalFile)) {
                return emit(listener, new Snapshot(spec.modelId, State.FAILED, spec.expectedSize, spec.expectedSize,
                        0L, -1L, "Gagal memindahkan model ke penyimpanan aplikasi."));
            }
        }
        String installedMeta = "model_id=" + spec.modelId + "\n"
                + "revision=" + spec.pinnedRevision + "\n"
                + "size=" + spec.expectedSize + "\n"
                + "sha256=" + actualSha + "\n"
                + "arch=" + gguf.architecture + "\n"
                + "gguf_version=" + gguf.version + "\n"
                + "verified_at=" + System.currentTimeMillis() + "\n";
        AtomicText.write(storage.installedMetaFile(spec), installedMeta);
        return emit(listener, new Snapshot(spec.modelId, State.INSTALLED, spec.expectedSize, spec.expectedSize,
                0L, 0L, "Model terverifikasi dan siap dipakai offline."));
    }

    private HttpURLConnection openFollowingRedirects(String initialUrl, long rangeStart, String etag)
            throws IOException {
        String current = initialUrl;
        for (int hop = 0; hop <= MAX_REDIRECTS; hop++) {
            if (!urlPolicy.isAllowed(current)) {
                throw new DisallowedRedirectException("Redirect ke host tidak diizinkan.");
            }
            HttpURLConnection conn = httpOpener.open(current);
            conn.setInstanceFollowRedirects(false);
            conn.setConnectTimeout(15000);
            conn.setReadTimeout(30000);
            conn.setRequestProperty("User-Agent", "GTAIND-Launcher/EOL-65");
            if (rangeStart > 0L) {
                conn.setRequestProperty("Range", "bytes=" + rangeStart + "-");
                if (etag != null && !etag.isEmpty()) {
                    conn.setRequestProperty("If-Range", etag);
                }
            }
            int code = conn.getResponseCode();
            if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
                String loc = conn.getHeaderField("Location");
                conn.disconnect();
                if (loc == null || loc.isEmpty()) {
                    throw new DisallowedRedirectException("Redirect tanpa header Location.");
                }
                String resolved = resolveRedirect(current, loc);
                if (!urlPolicy.isAllowed(resolved)) {
                    throw new DisallowedRedirectException("Redirect di luar domain resmi Hugging Face ditolak.");
                }
                current = resolved;
                continue;
            }
            return conn;
        }
        throw new IOException("Terlalu banyak redirect HTTP");
    }

    static String resolveRedirect(String baseUrl, String location) {
        try {
            return URI.create(baseUrl).resolve(location).toString();
        } catch (IllegalArgumentException e) {
            return "";
        }
    }

    static boolean isValidContentRange(String header, long expectedStart, long expectedTotal) {
        if (header == null) {
            return false;
        }
        String h = header.trim();
        if (!h.toLowerCase(Locale.ROOT).startsWith("bytes ")) {
            return false;
        }
        String spec = h.substring(6).trim();
        int slash = spec.indexOf('/');
        int dash = spec.indexOf('-');
        if (slash <= 0 || dash <= 0 || dash >= slash) {
            return false;
        }
        try {
            long start = Long.parseLong(spec.substring(0, dash).trim());
            long end = Long.parseLong(spec.substring(dash + 1, slash).trim());
            long total = Long.parseLong(spec.substring(slash + 1).trim());
            return start == expectedStart && end >= start && end < total && total == expectedTotal;
        } catch (NumberFormatException e) {
            return false;
        }
    }

    static long headerLong(HttpURLConnection conn, String name) {
        String v = conn.getHeaderField(name);
        if (v == null || v.trim().isEmpty()) {
            return -1L;
        }
        try {
            return Long.parseLong(v.trim());
        } catch (NumberFormatException e) {
            return -1L;
        }
    }

    static String computeSha256Streaming(File file) {
        try {
            MessageDigest md = MessageDigest.getInstance("SHA-256");
            byte[] buf = new byte[BUFFER_BYTES];
            try (FileInputStream in = new FileInputStream(file)) {
                int n;
                while ((n = in.read(buf)) > 0) {
                    md.update(buf, 0, n);
                }
            }
            byte[] digest = md.digest();
            StringBuilder b = new StringBuilder(64);
            for (byte x : digest) {
                b.append(String.format(Locale.ROOT, "%02x", x & 0xFF));
            }
            return b.toString();
        } catch (NoSuchAlgorithmException | IOException e) {
            return "";
        }
    }

    private long retryDelayMs(String retryAfter, int attempt) {
        if (retryAfter != null && !retryAfter.trim().isEmpty()) {
            try {
                long sec = Long.parseLong(retryAfter.trim());
                return Math.max(500L, Math.min(30_000L, sec * 1000L));
            } catch (NumberFormatException ignored) {
            }
        }
        long base = 1000L << Math.min(attempt, 4);
        return Math.min(16_000L, base);
    }

    private void sleepInterruptible(long totalMs) throws InterruptedException {
        long left = totalMs;
        while (left > 0L && !cancelRequested.get() && !pauseRequested.get()) {
            long step = Math.min(left, 200L);
            sleeper.sleep(step);
            left -= step;
        }
    }

    private static String firstNonEmpty(String a, String b) {
        if (a != null && !a.trim().isEmpty()) {
            return a.trim();
        }
        if (b != null && !b.trim().isEmpty()) {
            return b.trim();
        }
        return "";
    }

    private static void saveMeta(File metaFile, AsiAiCatalog.ModelSpec spec, long downloaded,
                                 String etag, State state) {
        String text = "model_id=" + spec.modelId + "\n"
                + "expected_size=" + spec.expectedSize + "\n"
                + "sha256=" + spec.sha256 + "\n"
                + "downloaded=" + downloaded + "\n"
                + "etag=" + (etag == null ? "" : etag.replace('\n', ' ').replace('\r', ' ')) + "\n"
                + "state=" + state.name() + "\n"
                + "updated_at=" + System.currentTimeMillis() + "\n";
        AtomicText.write(metaFile, text);
    }

    static Map<String, String> readMeta(File metaFile) {
        Map<String, String> out = new HashMap<String, String>();
        String text = metaFile != null && metaFile.isFile() ? AtomicText.read(metaFile) : null;
        if (text == null) {
            return out;
        }
        for (String line : text.split("\n")) {
            int eq = line.indexOf('=');
            if (eq > 0) {
                out.put(line.substring(0, eq).trim(), line.substring(eq + 1).trim());
            }
        }
        return out;
    }

    private static Snapshot emit(ProgressListener listener, Snapshot s) {
        if (listener != null) {
            listener.onProgress(s);
        }
        return s;
    }

    private static final class DisallowedRedirectException extends IOException {
        DisallowedRedirectException(String message) {
            super(message);
        }
    }
}
