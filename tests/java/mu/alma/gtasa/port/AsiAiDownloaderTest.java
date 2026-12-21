// PRODUCTION: AtomicText.java AsiAiCatalog.java GgufHeaderValidator.java AsiAiStorage.java AsiModelDownloader.java
package mu.alma.gtasa.port;

import com.sun.net.httpserver.HttpExchange;
import com.sun.net.httpserver.HttpHandler;
import com.sun.net.httpserver.HttpServer;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.OutputStream;
import java.net.InetSocketAddress;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.security.MessageDigest;
import java.util.Arrays;
import java.util.Locale;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * EOL (65) P17A: Host tests for AsiModelDownloader, GgufHeaderValidator, and AsiAiCatalog URL/size safety.
 */
public final class AsiAiDownloaderTest {

    static byte[] buildSyntheticGguf(String arch, int payloadBytes) {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] archBytes = arch.getBytes(StandardCharsets.UTF_8);
        byte[] keyBytes = "general.architecture".getBytes(StandardCharsets.UTF_8);
        try {
            ByteBuffer head = ByteBuffer.allocate(24).order(ByteOrder.LITTLE_ENDIAN);
            head.putInt(GgufHeaderValidator.GGUF_MAGIC);
            head.putInt(3);        // GGUF v3
            head.putLong(12L);     // tensor count
            head.putLong(1L);      // kv count
            out.write(head.array());

            ByteBuffer klen = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putLong(keyBytes.length);
            out.write(klen.array());
            out.write(keyBytes);
            out.write(ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(8).array()); // TYPE_STRING
            out.write(ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putLong(archBytes.length).array());
            out.write(archBytes);

            byte[] payload = new byte[payloadBytes];
            for (int i = 0; i < payload.length; i++) {
                payload[i] = (byte) ((i * 31 + 7) & 0xFF);
            }
            out.write(payload);
        } catch (IOException e) {
            throw new RuntimeException(e);
        }
        return out.toByteArray();
    }

    static String sha256(byte[] d) throws Exception {
        byte[] h = MessageDigest.getInstance("SHA-256").digest(d);
        StringBuilder b = new StringBuilder(64);
        for (byte x : h) b.append(String.format(Locale.ROOT, "%02x", x & 0xFF));
        return b.toString();
    }

    static AsiAiCatalog.ModelSpec testSpec(String id, String file, String arch, byte[] data, String urlOverride)
            throws Exception {
        return new AsiAiCatalog.ModelSpec(id, AsiAiCatalog.MODE_LITE, "Test Model", "Test", arch, "Q4_K_M",
                "Qwen/Qwen2.5-Coder-1.5B-Instruct-GGUF", "f86cb2c1fa58255f8052cc32aeede1b7482d4361",
                file, data.length, sha256(data), "Apache-2.0", "arm64-v8a", 1,
                4L * AsiAiCatalog.GIB, AsiAiCatalog.GIB, 2048, "test") {
            @Override
            String downloadUrl() {
                return urlOverride != null ? urlOverride : super.downloadUrl();
            }
        };
    }

    static AsiModelDownloader.NetworkProbe wifiOnline() {
        return new AsiModelDownloader.NetworkProbe() {
            @Override public boolean isConnected() { return true; }
            @Override public boolean isWifiOrUnmetered() { return true; }
        };
    }

    static AsiModelDownloader.NetworkProbe offline() {
        return new AsiModelDownloader.NetworkProbe() {
            @Override public boolean isConnected() { return false; }
            @Override public boolean isWifiOrUnmetered() { return false; }
        };
    }

    static AsiModelDownloader.NetworkProbe cellular() {
        return new AsiModelDownloader.NetworkProbe() {
            @Override public boolean isConnected() { return true; }
            @Override public boolean isWifiOrUnmetered() { return false; }
        };
    }

    public static void main(String[] args) throws Exception {
        File tmpRoot = Files.createTempDirectory("gtaind-ai-dl-test").toFile();
        try {
            byte[] modelBytes = buildSyntheticGguf("qwen2", 4096);
            String goodSha = sha256(modelBytes);

            // 1. Official URL validation & redirect host allowlist
            Check.begin("URL policy rejects non-TLS, arbitrary hosts, shorteners, credentials", "EOL65-DL-URL");
            Check.that(AsiAiCatalog.isAllowedUrl(AsiAiCatalog.MODEL_LITE.downloadUrl()), "official lite URL allowed");
            Check.that(AsiAiCatalog.isAllowedUrl("https://us.aws.cdn.hf.co/repos/model.gguf"), "hf.co CDN allowed");
            Check.that(!AsiAiCatalog.isAllowedUrl("http://huggingface.co/file.gguf"), "HTTP rejected");
            Check.that(!AsiAiCatalog.isAllowedUrl("https://evil.example.com/file.gguf"), "arbitrary host rejected");
            Check.that(!AsiAiCatalog.isAllowedUrl("https://bit.ly/abc123"), "shortener rejected");
            Check.that(!AsiAiCatalog.isAllowedUrl("https://user:pass@huggingface.co/a"), "userinfo rejected");

            // 2. > 2 GiB long offset math (Qwen3-4B is 2,497,280,256 bytes > Integer.MAX_VALUE)
            Check.begin("64-bit long progress math handles > 2 GiB AI Pro model", "EOL65-DL-LONG");
            Check.that(AsiAiCatalog.MODEL_PRO.expectedSize > Integer.MAX_VALUE, "Pro exceeds signed 32-bit int");
            AsiModelDownloader.Snapshot bigHalf = new AsiModelDownloader.Snapshot(
                    AsiAiCatalog.MODEL_PRO.modelId, AsiModelDownloader.State.DOWNLOADING,
                    AsiAiCatalog.MODEL_PRO.expectedSize / 2L, AsiAiCatalog.MODEL_PRO.expectedSize, 1024L, 100L, "");
            Check.eq(bigHalf.percent(), 50, "50% on 2.33 GiB model");
            Check.that(AsiModelDownloader.isValidContentRange("bytes 1500000000-2497280255/2497280256",
                    1500000000L, AsiAiCatalog.MODEL_PRO.expectedSize), "valid >2GB Content-Range");
            Check.that(!AsiModelDownloader.isValidContentRange("bytes 0-100/2497280256",
                    1500000000L, AsiAiCatalog.MODEL_PRO.expectedSize), "mismatched start rejected");

            // Local HTTP server for real streaming downloader tests
            HttpServer server = HttpServer.create(new InetSocketAddress("127.0.0.1", 0), 0);
            int port = server.getAddress().getPort();
            String baseUrl = "http://127.0.0.1:" + port;
            AtomicInteger mode429Left = new AtomicInteger(0);
            AtomicInteger ignoreRange = new AtomicInteger(0);
            AtomicInteger statusOverride = new AtomicInteger(0);
            AtomicInteger redirectEvil = new AtomicInteger(0);
            AtomicInteger serveCorrupt = new AtomicInteger(0);

            server.createContext("/model.gguf", new HttpHandler() {
                @Override
                public void handle(HttpExchange ex) throws IOException {
                    if (redirectEvil.get() > 0) {
                        ex.getResponseHeaders().add("Location", "https://evil.example.org/payload.gguf");
                        ex.sendResponseHeaders(302, -1);
                        ex.close();
                        return;
                    }
                    int ov = statusOverride.get();
                    if (ov != 0) {
                        ex.sendResponseHeaders(ov, -1);
                        ex.close();
                        return;
                    }
                    if (mode429Left.getAndDecrement() > 0) {
                        ex.getResponseHeaders().add("Retry-After", "0");
                        ex.sendResponseHeaders(429, -1);
                        ex.close();
                        return;
                    }
                    byte[] payload = modelBytes;
                    if (serveCorrupt.get() > 0) {
                        payload = Arrays.copyOf(modelBytes, modelBytes.length);
                        payload[payload.length - 1] ^= 0x5A;
                    }
                    ex.getResponseHeaders().add("ETag", "\"etag-v1\"");
                    String range = ex.getRequestHeaders().getFirst("Range");
                    if (range != null && ignoreRange.get() == 0 && range.startsWith("bytes=")) {
                        long start = Long.parseLong(range.substring(6).replace("-", "").trim());
                        if (start >= payload.length) {
                            ex.sendResponseHeaders(416, -1);
                            ex.close();
                            return;
                        }
                        int len = (int) (payload.length - start);
                        ex.getResponseHeaders().add("Content-Range",
                                "bytes " + start + "-" + (payload.length - 1) + "/" + payload.length);
                        ex.sendResponseHeaders(206, len);
                        try (OutputStream os = ex.getResponseBody()) {
                            os.write(payload, (int) start, len);
                        }
                    } else {
                        ex.sendResponseHeaders(200, payload.length);
                        try (OutputStream os = ex.getResponseBody()) {
                            os.write(payload);
                        }
                    }
                }
            });
            server.start();
            try {
                AsiModelDownloader.UrlPolicy testPolicy = u -> u.startsWith(baseUrl) || AsiAiCatalog.isAllowedUrl(u);
                AsiModelDownloader.Sleeper noSleep = ms -> {};
                long hugeFree = 10L * AsiAiCatalog.GIB;

                // 3. Happy download + SHA-256 + GGUF + atomic install
                Check.begin("Full download succeeds, verifies SHA-256 & GGUF, installs atomically", "EOL65-DL-OK");
                AsiAiStorage st1 = new AsiAiStorage(new File(tmpRoot, "c1"));
                AsiAiCatalog.ModelSpec sp1 = testSpec("m1", "m1.gguf", "qwen2", modelBytes, baseUrl + "/model.gguf");
                AsiModelDownloader dl1 = new AsiModelDownloader(st1,
                        u -> (java.net.HttpURLConnection) new java.net.URL(u).openConnection(),
                        wifiOnline(), noSleep, testPolicy);
                AsiModelDownloader.Snapshot r1 = dl1.download(sp1, true, hugeFree, true, false, null);
                Check.eq(r1.state, AsiModelDownloader.State.INSTALLED, "installed state");
                Check.that(st1.isModelInstalled(sp1), "model file installed");
                Check.that(!st1.partialFile(sp1).exists(), "partial cleaned");

                // 4. Resume HTTP 206 from existing .part
                Check.begin("Resume sends Range and completes via HTTP 206", "EOL65-DL-206");
                AsiAiStorage st2 = new AsiAiStorage(new File(tmpRoot, "c2"));
                st2.ensureDirs();
                try (FileOutputStream fos = new FileOutputStream(st2.partialFile(sp1))) {
                    fos.write(modelBytes, 0, 1024);
                }
                AsiModelDownloader dl2 = new AsiModelDownloader(st2,
                        u -> (java.net.HttpURLConnection) new java.net.URL(u).openConnection(),
                        wifiOnline(), noSleep, testPolicy);
                AsiModelDownloader.Snapshot r2 = dl2.download(sp1, true, hugeFree, true, false, null);
                Check.eq(r2.state, AsiModelDownloader.State.INSTALLED, "resumed 206 installed");

                // 5. Server ignores Range (returns HTTP 200) -> MUST NOT append!
                Check.begin("Server returning HTTP 200 on resume restarts cleanly (no append)", "EOL65-DL-200");
                AsiAiStorage st3 = new AsiAiStorage(new File(tmpRoot, "c3"));
                st3.ensureDirs();
                try (FileOutputStream fos = new FileOutputStream(st3.partialFile(sp1))) {
                    byte[] garbage = new byte[1024];
                    Arrays.fill(garbage, (byte) 0xAA);
                    fos.write(garbage);
                }
                ignoreRange.set(1);
                AsiModelDownloader dl3 = new AsiModelDownloader(st3,
                        u -> (java.net.HttpURLConnection) new java.net.URL(u).openConnection(),
                        wifiOnline(), noSleep, testPolicy);
                AsiModelDownloader.Snapshot r3 = dl3.download(sp1, true, hugeFree, true, false, null);
                ignoreRange.set(0);
                Check.eq(r3.state, AsiModelDownloader.State.INSTALLED, "HTTP 200 restart matches SHA-256");
                Check.eq(AsiModelDownloader.computeSha256Streaming(st3.modelFile(sp1)), goodSha, "exact bytes, not appended");

                // 6. Retry HTTP 429 then succeed
                Check.begin("HTTP 429 retries with backoff and recovers", "EOL65-DL-429");
                mode429Left.set(2);
                AsiAiStorage st4 = new AsiAiStorage(new File(tmpRoot, "c4"));
                AsiModelDownloader dl4 = new AsiModelDownloader(st4,
                        u -> (java.net.HttpURLConnection) new java.net.URL(u).openConnection(),
                        wifiOnline(), noSleep, testPolicy);
                Check.eq(dl4.download(sp1, true, hugeFree, true, false, null).state,
                        AsiModelDownloader.State.INSTALLED, "429 recovered");

                // 7. HTTP 403 / 404 / 416 / 503 handling
                Check.begin("HTTP 403, 404, 416, and 503 fail cleanly with explicit states", "EOL65-DL-ERR");
                for (int code : new int[]{403, 404, 416, 503}) {
                    statusOverride.set(code);
                    AsiAiStorage stE = new AsiAiStorage(new File(tmpRoot, "e" + code));
                    AsiModelDownloader dlE = new AsiModelDownloader(stE,
                            u -> (java.net.HttpURLConnection) new java.net.URL(u).openConnection(),
                            wifiOnline(), noSleep, testPolicy);
                    Check.eq(dlE.download(sp1, true, hugeFree, true, false, null).state,
                            AsiModelDownloader.State.FAILED, "HTTP " + code + " -> FAILED");
                }
                statusOverride.set(0);

                // 8. Disallowed redirect rejected
                Check.begin("Redirect outside allowlisted Hugging Face hosts is rejected", "EOL65-DL-REDIR");
                redirectEvil.set(1);
                AsiAiStorage stR = new AsiAiStorage(new File(tmpRoot, "cR"));
                AsiModelDownloader dlR = new AsiModelDownloader(stR,
                        u -> (java.net.HttpURLConnection) new java.net.URL(u).openConnection(),
                        wifiOnline(), noSleep, testPolicy);
                Check.eq(dlR.download(sp1, true, hugeFree, true, false, null).state,
                        AsiModelDownloader.State.FAILED, "evil redirect blocked");
                redirectEvil.set(0);

                // 9. Hash mismatch -> CORRUPTED, existing valid model preserved!
                Check.begin("Hash mismatch marks CORRUPTED and preserves existing valid model", "EOL65-DL-SHA");
                serveCorrupt.set(1);
                AsiModelDownloader.Snapshot rc = dl1.download(sp1, true, hugeFree, true, false, null);
                serveCorrupt.set(0);
                Check.eq(rc.state, AsiModelDownloader.State.CORRUPTED, "corrupt detected");
                Check.that(st1.isModelInstalled(sp1), "previous valid model preserved");
                Check.eq(AsiModelDownloader.computeSha256Streaming(st1.modelFile(sp1)), goodSha, "old bytes intact");

                // 10. Network gates, storage gate, offline import
                Check.begin("Offline, Wi-Fi-only, low storage, ARMv7, and offline import", "EOL65-DL-GATES");
                AsiAiStorage stG = new AsiAiStorage(new File(tmpRoot, "cG"));
                AsiModelDownloader dlOff = new AsiModelDownloader(stG,
                        u -> (java.net.HttpURLConnection) new java.net.URL(u).openConnection(),
                        offline(), noSleep, testPolicy);
                Check.eq(dlOff.download(sp1, true, hugeFree, true, false, null).state,
                        AsiModelDownloader.State.WAITING_FOR_NETWORK, "offline -> WAITING_FOR_NETWORK");
                AsiModelDownloader dlCell = new AsiModelDownloader(stG,
                        u -> (java.net.HttpURLConnection) new java.net.URL(u).openConnection(),
                        cellular(), noSleep, testPolicy);
                Check.eq(dlCell.download(sp1, true, hugeFree, true, false, null).state,
                        AsiModelDownloader.State.WAITING_FOR_WIFI, "wifi-only blocks cellular");
                Check.eq(dl1.download(sp1, true, 1024L, true, false, null).state,
                        AsiModelDownloader.State.INSUFFICIENT_STORAGE, "low disk rejected");
                Check.eq(dl1.download(sp1, false, hugeFree, true, false, null).state,
                        AsiModelDownloader.State.UNSUPPORTED_DEVICE, "ARMv7 rejected");

                // Valid offline import
                Check.eq(dlOff.importOfflineModel(new ByteArrayInputStream(modelBytes), modelBytes.length,
                        sp1, hugeFree, null).state, AsiModelDownloader.State.INSTALLED, "offline import ok");
                // Corrupt offline import (wrong arch) rejected
                byte[] wrongArch = buildSyntheticGguf("llama", 4096);
                AsiAiCatalog.ModelSpec spWrong = testSpec("mW", "mW.gguf", "qwen2", wrongArch, null);
                Check.eq(dlOff.importOfflineModel(new ByteArrayInputStream(wrongArch), wrongArch.length,
                        spWrong, hugeFree, null).state, AsiModelDownloader.State.CORRUPTED, "wrong GGUF arch rejected");
                // Fake .gguf extension rejected
                byte[] fake = "NOT_A_GGUF_AT_ALL_0123456789".getBytes(StandardCharsets.US_ASCII);
                AsiAiCatalog.ModelSpec spFake = testSpec("mF", "fake.gguf", "qwen2", fake, null);
                Check.eq(dlOff.importOfflineModel(new ByteArrayInputStream(fake), fake.length,
                        spFake, hugeFree, null).state, AsiModelDownloader.State.CORRUPTED, "fake gguf rejected");
            } finally {
                server.stop(0);
            }
            Check.finish("AsiAiDownloaderTest");
        } finally {
            deleteTree(tmpRoot);
        }
    }

    private static void deleteTree(File f) {
        if (f.isDirectory()) {
            File[] kids = f.listFiles();
            if (kids != null) {
                for (File k : kids) deleteTree(k);
            }
        }
        f.delete();
    }
}
