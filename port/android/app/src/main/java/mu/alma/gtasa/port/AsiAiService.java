package mu.alma.gtasa.port;

import android.app.Service;
import android.content.ComponentCallbacks2;
import android.content.Intent;
import android.os.Bundle;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.Message;
import android.os.Messenger;
import android.os.RemoteException;

import java.io.File;
import java.io.IOException;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * EOL (65) P04: Isolated non-exported inference service running in android:process=":asi_ai".
 * Separates GGUF mmap and CPU inference completely from the launcher UI and the :game process.
 * Handles bounded JSON IPC, single active job, watchdog timeout, low-memory auto-unload, and clean shutdown.
 */
public final class AsiAiService extends Service {
    static final int MSG_INFER = 1;
    static final int MSG_CANCEL = 2;
    static final int MSG_RELEASE_AND_STOP = 3;
    static final int MSG_RESULT = 10;
    static final int MSG_RELEASED = 11;
    static final int MSG_ENGINE = 12;
    static final int MSG_MODEL = 13;
    static final int MSG_INFERENCE = 14;

    static final int MAX_PAYLOAD_CHARS = 32 * 1024;
    static final String KEY_MODEL_FILENAME = "model_file";
    static final String KEY_ARCH = "arch";
    static final String KEY_THREADS = "threads";
    static final String KEY_CTX = "ctx";
    static final String KEY_BATCH = "batch";
    static final String KEY_SYSTEM_PROMPT = "system_prompt";
    static final String KEY_USER_PROMPT = "user_prompt";
    static final String KEY_GRAMMAR = "grammar";
    static final String KEY_MAX_TOKENS = "max_tokens";
    static final String KEY_TIMEOUT_MS = "timeout_ms";
    static final String KEY_ENABLE_THINKING = "thinking";
    static final String KEY_RESPONSE_JSON = "response_json";
    static final String KEY_ERROR = "error";
    static final String KEY_JOB_ID = "job_id";
    static final String KEY_CLIENT_SESSION_ID = "client_session_id";
    static final String KEY_RELEASE_ID = "release_id";

    private final ExecutorService worker = Executors.newSingleThreadExecutor();
    private final AsiAiLifecycle.ServiceJobRegistry jobRegistry = new AsiAiLifecycle.ServiceJobRegistry();
    private final Handler watchdog = new Handler(Looper.getMainLooper());
    private final AtomicBoolean busy = new AtomicBoolean(false);
    private Messenger messenger;
    // Owned exclusively by the single-thread worker executor to guarantee consistency with native state.
    private String loadedModelPath = "";

    @Override
    public void onCreate() {
        super.onCreate();
        messenger = new Messenger(new IncomingHandler(Looper.getMainLooper()));
    }

    @Override
    public IBinder onBind(Intent intent) {
        return messenger.getBinder();
    }

    @Override
    public void onTrimMemory(int level) {
        super.onTrimMemory(level);
        if (level >= ComponentCallbacks2.TRIM_MEMORY_RUNNING_LOW
                || level >= ComponentCallbacks2.TRIM_MEMORY_BACKGROUND) {
            // EOL 73 P06 / EOL 74 P04: Never block service main thread on native inference mutex,
            // and only advance native cancellation when an active execution ticket exists.
            cancelNativeAsync(jobRegistry.cancelActive());
            scheduleWorkerUnload();
        }
    }

    @Override
    public void onLowMemory() {
        super.onLowMemory();
        cancelNativeAsync(jobRegistry.cancelActive());
        scheduleWorkerUnload();
    }

    @Override
    public void onDestroy() {
        watchdog.removeCallbacksAndMessages(null);
        cancelNativeAsync(jobRegistry.cancelActive());
        scheduleWorkerUnload();
        worker.shutdown();
        super.onDestroy();
    }

    private void cancelNativeAsync(long execJobId) {
        if (execJobId <= 0L) {
            return;
        }
        if (AsiAiNative.isLoaded()) {
            try {
                AsiAiNative.nativeCancelJob(execJobId);
            } catch (UnsatisfiedLinkError ignored) {
            }
        }
    }

    private void scheduleWorkerUnload() {
        if (worker.isShutdown()) {
            return;
        }
        try {
            worker.execute(this::releaseNativeModelOnWorker);
        } catch (RuntimeException ignored) {
        }
    }

    private void releaseNativeModelOnWorker() {
        if (AsiAiNative.isLoaded()) {
            try {
                AsiAiNative.nativeUnloadModel();
            } catch (UnsatisfiedLinkError ignored) {
            }
        }
        loadedModelPath = "";
    }

    private File resolveSafeModelFile(String filename) {
        if (filename == null || filename.isEmpty() || filename.contains("/")
                || filename.contains("\\") || filename.contains("..")) {
            return null;
        }
        AsiAiStorage storage = new AsiAiStorage(getFilesDir());
        File candidate = new File(storage.modelsDir, filename);
        try {
            String root = storage.modelsDir.getCanonicalPath() + File.separator;
            String actual = candidate.getCanonicalPath();
            if (!actual.startsWith(root) || !candidate.isFile()) {
                return null;
            }
            return candidate;
        } catch (IOException e) {
            return null;
        }
    }

    private final class IncomingHandler extends Handler {
        IncomingHandler(Looper looper) {
            super(looper);
        }

        @Override
        public void handleMessage(Message msg) {
            final Messenger replyTo = msg.replyTo;
            final Bundle msgData = msg.getData();
            final long msgJobId = msgData != null ? msgData.getLong(KEY_JOB_ID, 0L) : 0L;
            final long msgSessionId = msgData != null ? msgData.getLong(KEY_CLIENT_SESSION_ID, 0L) : 0L;
            final long msgReleaseId = msgData != null ? msgData.getLong(KEY_RELEASE_ID, 0L) : 0L;
            switch (msg.what) {
                case MSG_CANCEL: {
                    long execToCancel = jobRegistry.cancelClientJob(msgSessionId, msgJobId);
                    if (execToCancel > 0L) {
                        watchdog.removeCallbacksAndMessages(null);
                        cancelNativeAsync(execToCancel);
                    }
                    break;
                }
                case MSG_RELEASE_AND_STOP: {
                    // Signal lock-free native cancellation IMMEDIATELY if an execution ticket is active
                    // so any active load/prefill/generation aborts in milliseconds before worker unload.
                    long execToCancel = jobRegistry.cancelActive();
                    watchdog.removeCallbacksAndMessages(null);
                    cancelNativeAsync(execToCancel);
                    if (!worker.isShutdown()) {
                        worker.execute(() -> {
                            releaseNativeModelOnWorker();
                            busy.set(false);
                            sendReleaseAck(replyTo, msgReleaseId);
                            watchdog.post(() -> stopSelf());
                        });
                    } else {
                        busy.set(false);
                        sendReleaseAck(replyTo, msgReleaseId);
                        watchdog.post(() -> stopSelf());
                    }
                    break;
                }
                case MSG_INFER:
                    handleInfer(msgData, replyTo);
                    break;
                default:
                    super.handleMessage(msg);
            }
        }
    }

    private void handleInfer(final Bundle data, final Messenger replyTo) {
        if (data == null) {
            sendError(replyTo, 0L, "Permintaan analisis kosong.");
            return;
        }
        final long clientJobId = data.getLong(KEY_JOB_ID, 0L);
        final long clientSessionId = data.getLong(KEY_CLIENT_SESSION_ID, 0L);
        if (!busy.compareAndSet(false, true)) {
            sendError(replyTo, clientJobId, "Proses AI lain masih berjalan.");
            return;
        }
        final AsiAiLifecycle.ServiceJobRegistry.JobTicket ticket =
                jobRegistry.beginJob(clientSessionId, clientJobId);
        if (ticket.preCancelled) {
            busy.set(false);
            sendError(replyTo, clientJobId, "Analisis dibatalkan.");
            return;
        }
        final long execJobId = ticket.execJobId;
        final String modelName = data.getString(KEY_MODEL_FILENAME, "");
        final String arch = data.getString(KEY_ARCH, "");
        final String sysPrompt = data.getString(KEY_SYSTEM_PROMPT, "");
        final String userPrompt = data.getString(KEY_USER_PROMPT, "");
        final String grammar = data.getString(KEY_GRAMMAR, "");
        final int threads = Math.max(1, Math.min(4, data.getInt(KEY_THREADS, 2)));
        final int ctx = Math.max(512, Math.min(4096, data.getInt(KEY_CTX, 1536)));
        final int batch = Math.max(64, Math.min(512, data.getInt(KEY_BATCH, 256)));
        final int maxTokens = Math.max(32, Math.min(768, data.getInt(KEY_MAX_TOKENS, 384)));
        final int timeoutMs = Math.max(5000, Math.min(180000, data.getInt(KEY_TIMEOUT_MS, 45000)));
        final boolean thinking = data.getBoolean(KEY_ENABLE_THINKING, false);

        if (sysPrompt.length() + userPrompt.length() + grammar.length() > MAX_PAYLOAD_CHARS) {
            jobRegistry.completeJob(ticket);
            busy.set(false);
            sendError(replyTo, clientJobId, "Ukuran input analisis melebihi batas IPC (32 KiB).");
            return;
        }
        final File modelFile = resolveSafeModelFile(modelName);
        if (modelFile == null) {
            jobRegistry.completeJob(ticket);
            busy.set(false);
            sendError(replyTo, clientJobId, "File model tidak valid atau tidak berada di penyimpanan aplikasi.");
            return;
        }

        final Runnable killer = () -> cancelNativeAsync(jobRegistry.cancelTicket(ticket));

        worker.execute(() -> {
            try {
                if (ticket.isCancelled()) {
                    sendError(replyTo, clientJobId, "Analisis dibatalkan.");
                    return;
                }
                sendAck(replyTo, MSG_ENGINE, clientJobId);
                if (!AsiAiNative.ensureLoaded()) {
                    sendError(replyTo, clientJobId, AsiAiNative.lastLoadError());
                    return;
                }
                String path = modelFile.getAbsolutePath();
                if (!path.equals(loadedModelPath)) {
                    sendAck(replyTo, MSG_MODEL, clientJobId);
                    String err = AsiAiNative.nativeLoadModelJob(path, arch, threads, ctx, batch, execJobId);
                    if (err != null && !err.isEmpty()) {
                        loadedModelPath = "";
                        sendError(replyTo, clientJobId, err);
                        return;
                    }
                    loadedModelPath = path;
                }
                // Loading a GGUF on slow storage must not consume the native inference budget.
                if (ticket.isCancelled()) {
                    sendError(replyTo, clientJobId, "Analisis dibatalkan sebelum inferensi.");
                    return;
                }
                watchdog.postDelayed(killer, timeoutMs + 3000L);
                sendAck(replyTo, MSG_INFERENCE, clientJobId);
                String response = AsiAiNative.nativeInferJsonJob(sysPrompt, userPrompt, grammar,
                        maxTokens, timeoutMs, thinking, execJobId);
                Bundle out = new Bundle();
                out.putLong(KEY_JOB_ID, clientJobId);
                out.putString(KEY_RESPONSE_JSON, response == null ? "" : response);
                Message reply = Message.obtain(null, MSG_RESULT);
                reply.setData(out);
                if (replyTo != null) {
                    replyTo.send(reply);
                }
            } catch (Throwable t) {
                releaseNativeModelOnWorker();
                sendError(replyTo, clientJobId, "Kesalahan runtime AI: " + t.getMessage());
            } finally {
                watchdog.removeCallbacks(killer);
                jobRegistry.completeJob(ticket);
                busy.set(false);
            }
        });
    }

    private void sendReleaseAck(Messenger replyTo, long releaseId) {
        if (replyTo == null) {
            return;
        }
        try {
            Message m = Message.obtain(null, MSG_RELEASED);
            if (releaseId > 0L) {
                Bundle b = new Bundle();
                b.putLong(KEY_RELEASE_ID, releaseId);
                m.setData(b);
            }
            replyTo.send(m);
        } catch (RemoteException ignored) {
        }
    }

    private void sendAck(Messenger replyTo, int what, long clientJobId) {
        if (replyTo == null) {
            return;
        }
        try {
            Message m = Message.obtain(null, what);
            if (clientJobId > 0L) {
                Bundle b = new Bundle();
                b.putLong(KEY_JOB_ID, clientJobId);
                m.setData(b);
            }
            replyTo.send(m);
        } catch (RemoteException ignored) {
        }
    }

    private void sendError(Messenger replyTo, long clientJobId, String error) {
        if (replyTo == null) {
            return;
        }
        Bundle b = new Bundle();
        if (clientJobId > 0L) {
            b.putLong(KEY_JOB_ID, clientJobId);
        }
        b.putString(KEY_ERROR, error == null ? "Kesalahan AI tidak dikenal." : error);
        Message m = Message.obtain(null, MSG_RESULT);
        m.setData(b);
        try {
            replyTo.send(m);
        } catch (RemoteException ignored) {
        }
    }
}
