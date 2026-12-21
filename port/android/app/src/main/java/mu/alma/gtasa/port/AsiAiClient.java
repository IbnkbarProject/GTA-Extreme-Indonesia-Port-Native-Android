package mu.alma.gtasa.port;

import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.ServiceConnection;
import android.os.Bundle;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.Message;
import android.os.Messenger;
import android.os.RemoteException;

import java.util.Map;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * EOL (65) P04: Launcher-side client for the isolated :asi_ai process.
 * Binds ONLY when the user starts an AI analysis. Releases model + stops service cleanly before PLAY.
 * Crash or OOM in :asi_ai resets client state and never crashes the launcher.
 */
final class AsiAiClient {
    interface Callback {
        default void onProgress(int stage) {}
        void onResult(String rawModelOutput, long loadMs, long inferMs, int generatedTokens, long peakRssKb);
        void onError(String message);
    }

    static final long RELEASE_TIMEOUT_MS = 2500L;

    private final Context appContext;
    private final Handler main = new Handler(Looper.getMainLooper());
    private final Messenger replyMessenger;
    private final AtomicBoolean busy = new AtomicBoolean(false);
    private final AsiAiLifecycle lifecycle = new AsiAiLifecycle();
    private final long clientSessionId = AsiAiLifecycle.nextClientSessionId();
    private Messenger serviceMessenger;
    private boolean bound;
    private Callback pendingCallback;
    private Bundle pendingRequest;
    private Runnable pendingReleaseDone;

    private final ServiceConnection connection = new ServiceConnection() {
        @Override
        public void onServiceConnected(ComponentName name, IBinder service) {
            if (!bound) return;
            serviceMessenger = new Messenger(service);
            long pendingRelId = lifecycle.activeReleaseId();
            if (pendingRelId > 0L) {
                pendingRequest = null;
                pendingCallback = null;
                sendReleaseNow(pendingRelId);
                return;
            }
            if (pendingRequest != null) {
                Bundle req = pendingRequest;
                pendingRequest = null;
                long jobId = req.getLong(AsiAiService.KEY_JOB_ID, 0L);
                if (lifecycle.isCancelled(jobId)) {
                    busy.set(false);
                    pendingCallback = null;
                    return;
                }
                sendInferNow(req);
            }
        }

        @Override
        public void onServiceDisconnected(ComponentName name) {
            serviceMessenger = null;
            busy.set(false);
            long jobId = lifecycle.currentJobId();
            lifecycle.cancelActive();
            if (pendingCallback != null) {
                AsiAiClient.Callback cb = pendingCallback;
                pendingCallback = null;
                lifecycle.completeJob(jobId);
                cb.onError("Proses AI terhenti tiba-tiba (mungkin memori penuh). Menggunakan analisis dasar.");
            }
            finishRelease(lifecycle.activeReleaseId(), AsiAiLifecycle.ReleaseOutcome.RELEASED_DISCONNECTED);
        }
    };

    // Main-thread owner survives GateActivity recreation during an in-flight unload.
    private static AsiAiClient instance;
    static AsiAiClient shared(Context context) {
        if (instance == null)
            instance = new AsiAiClient(context);
        return instance;
    }

    private AsiAiClient(Context context) {
        this.appContext = context.getApplicationContext();
        this.replyMessenger = new Messenger(new ReplyHandler(Looper.getMainLooper()));
    }

    static int inferenceLimitMs(AsiAiCatalog.ModelSpec spec) {
        return AsiAiCatalog.MODE_PRO.equals(spec.mode) ? 120000 : 90000;
    }

    boolean isBusy() {
        return busy.get() && lifecycle.activeReleaseId() == 0L;
    }

    /** True whenever :asi_ai is bound, busy, or holding an idle-resident model that must be released before PLAY. */
    boolean needsReleaseBeforePlay() {
        return bound || serviceMessenger != null || busy.get() || pendingRequest != null
                || lifecycle.activeReleaseId() > 0L;
    }

    boolean confirmedForPlay() {
        return lifecycle.readyForPlay() && !needsReleaseBeforePlay();
    }

    AsiAiLifecycle.ReleaseOutcome lastReleaseOutcome() {
        return lifecycle.lastReleaseOutcome();
    }

    void analyze(AsiAiCatalog.ModelSpec spec, long availRamBytes, String systemPrompt, String userPrompt,
                 String grammar, Callback callback) {
        if (spec == null || !android.os.Process.is64Bit()) {
            callback.onError("AI lokal hanya tersedia untuk perangkat ARM64 dengan model terpasang.");
            return;
        }
        if (lifecycle.activeReleaseId() != 0L) {
            callback.onError("Model AI masih dilepas dari RAM. Coba lagi sebentar.");
            return;
        }
        if (!busy.compareAndSet(false, true)) {
            callback.onError("Analisis AI lain sedang berlangsung.");
            return;
        }
        final long jobId = lifecycle.startNewJob();
        int threads = AsiAiCatalog.MODE_PRO.equals(spec.mode)
                ? (availRamBytes >= 4L * AsiAiCatalog.GIB ? 4 : 2) : 2;
        int ctx = AsiAiCatalog.MODE_PRO.equals(spec.mode)
                ? (availRamBytes >= 4L * AsiAiCatalog.GIB ? 3072 : 2048) : 1536;
        int batch = AsiAiCatalog.MODE_PRO.equals(spec.mode) ? 256 : 128;

        Bundle b = new Bundle();
        b.putLong(AsiAiService.KEY_CLIENT_SESSION_ID, clientSessionId);
        b.putLong(AsiAiService.KEY_JOB_ID, jobId);
        b.putString(AsiAiService.KEY_MODEL_FILENAME, spec.filename);
        b.putString(AsiAiService.KEY_ARCH, spec.architecture);
        b.putInt(AsiAiService.KEY_THREADS, threads);
        b.putInt(AsiAiService.KEY_CTX, ctx);
        b.putInt(AsiAiService.KEY_BATCH, batch);
        b.putString(AsiAiService.KEY_SYSTEM_PROMPT, systemPrompt);
        b.putString(AsiAiService.KEY_USER_PROMPT, userPrompt);
        b.putString(AsiAiService.KEY_GRAMMAR, grammar == null ? "" : grammar);
        b.putInt(AsiAiService.KEY_MAX_TOKENS, 384);
        b.putInt(AsiAiService.KEY_TIMEOUT_MS, inferenceLimitMs(spec));
        b.putBoolean(AsiAiService.KEY_ENABLE_THINKING, false);

        pendingCallback = callback;
        if (serviceMessenger != null) {
            sendInferNow(b);
            return;
        }
        pendingRequest = b;
        Intent intent = new Intent(appContext, AsiAiService.class);
        try {
            bound = appContext.bindService(intent, connection, Context.BIND_AUTO_CREATE);
            if (!bound) {
                pendingRequest = null;
                pendingCallback = null;
                busy.set(false);
                callback.onError("Tidak dapat memulai layanan AI terisolasi.");
            }
        } catch (RuntimeException e) {
            pendingRequest = null;
            pendingCallback = null;
            busy.set(false);
            callback.onError("Gagal menghubungkan layanan AI: " + e.getMessage());
        }
    }

    private void sendInferNow(Bundle req) {
        Message m = Message.obtain(null, AsiAiService.MSG_INFER);
        m.setData(req);
        m.replyTo = replyMessenger;
        try {
            serviceMessenger.send(m);
        } catch (RemoteException e) {
            busy.set(false);
            AsiAiClient.Callback cb = pendingCallback;
            pendingCallback = null;
            if (cb != null) {
                cb.onError("Komunikasi dengan proses AI terputus.");
            }
        }
    }

    void cancel() {
        long cancelled = lifecycle.cancelActive();
        pendingRequest = null;
        pendingCallback = null;
        busy.set(false);
        if (serviceMessenger != null) {
            try {
                Message m = Message.obtain(null, AsiAiService.MSG_CANCEL);
                Bundle b = new Bundle();
                b.putLong(AsiAiService.KEY_CLIENT_SESSION_ID, clientSessionId);
                b.putLong(AsiAiService.KEY_JOB_ID, cancelled);
                m.setData(b);
                m.replyTo = replyMessenger;
                serviceMessenger.send(m);
            } catch (RemoteException ignored) {
            }
        }
    }

    /** Cancels any active analysis, requests unload & stop of :asi_ai, and proceeds within RELEASE_TIMEOUT_MS. */
    void releaseBeforePlay(final Runnable onReleased) {
        lifecycle.cancelActive();
        pendingRequest = null;
        pendingCallback = null;
        if (!bound && serviceMessenger == null && lifecycle.activeReleaseId() == 0L) {
            busy.set(false);
            lifecycle.noteReleaseOutcome(AsiAiLifecycle.ReleaseOutcome.NOT_BOUND);
            if (onReleased != null) {
                onReleased.run();
            }
            return;
        }
        final boolean alreadyReleasing = lifecycle.activeReleaseId() > 0L;
        final long releaseId = lifecycle.startRelease();
        if (onReleased != null) {
            final Runnable prev = pendingReleaseDone;
            pendingReleaseDone = prev == null ? onReleased : () -> {
                prev.run();
                onReleased.run();
            };
        }
        if (alreadyReleasing) {
            // Reuse the same worker request. PLAY can retry after a visible timeout.
            if (onReleased != null && lastReleaseOutcome() == AsiAiLifecycle.ReleaseOutcome.RELEASED_TIMEOUT) {
                main.removeCallbacks(releaseTimeoutTask);
                main.postDelayed(releaseTimeoutTask, RELEASE_TIMEOUT_MS);
                if (serviceMessenger != null) sendReleaseNow(releaseId);
            }
            return;
        }
        main.postDelayed(releaseTimeoutTask, RELEASE_TIMEOUT_MS);
        if (serviceMessenger != null) {
            sendReleaseNow(releaseId);
            return;
        }
        // If bindService() is still connecting, onServiceConnected() will immediately dispatch sendReleaseNow().
        if (!bound) {
            finishRelease(releaseId, AsiAiLifecycle.ReleaseOutcome.RELEASED_DISCONNECTED);
        }
    }

    private void sendReleaseNow(long releaseId) {
        try {
            Message m = Message.obtain(null, AsiAiService.MSG_RELEASE_AND_STOP);
            Bundle b = new Bundle();
            b.putLong(AsiAiService.KEY_RELEASE_ID, releaseId);
            m.setData(b);
            m.replyTo = replyMessenger;
            serviceMessenger.send(m);
        } catch (RemoteException ignored) {
            finishRelease(releaseId, AsiAiLifecycle.ReleaseOutcome.RELEASED_DISCONNECTED);
        }
    }

    private final Runnable releaseTimeoutTask = () -> {
        // Keep the connection and release ID for the late ACK or binder death.
        if (!lifecycle.expirePlayWait()) return;
        Runnable expired = pendingReleaseDone;
        pendingReleaseDone = null;
        if (expired != null) expired.run();
    };

    private void finishRelease(long releaseId, AsiAiLifecycle.ReleaseOutcome outcome) {
        if (releaseId > 0L && !lifecycle.matchesActiveRelease(releaseId)) return;
        if (!lifecycle.completeRelease(releaseId, outcome) && pendingReleaseDone == null && !bound
                && serviceMessenger == null) {
            return;
        }
        main.removeCallbacks(releaseTimeoutTask);
        if (bound) {
            try {
                appContext.unbindService(connection);
            } catch (IllegalArgumentException ignored) {
            }
            bound = false;
        }
        serviceMessenger = null;
        busy.set(false);
        try {
            appContext.stopService(new Intent(appContext, AsiAiService.class));
        } catch (RuntimeException ignored) {
        }
        Runnable done = pendingReleaseDone;
        pendingReleaseDone = null;
        if (done != null) {
            done.run();
        }
    }

    private final class ReplyHandler extends Handler {
        ReplyHandler(Looper looper) {
            super(looper);
        }

        @Override
        public void handleMessage(Message msg) {
            Bundle data = msg.getData();
            if (msg.what == AsiAiService.MSG_RELEASED) {
                long replyReleaseId = data != null ? data.getLong(AsiAiService.KEY_RELEASE_ID, 0L) : 0L;
                if (lifecycle.matchesActiveRelease(replyReleaseId)) {
                    finishRelease(replyReleaseId, AsiAiLifecycle.ReleaseOutcome.RELEASED_CLEAN);
                }
                return;
            }
            long replyJobId = data != null ? data.getLong(AsiAiService.KEY_JOB_ID, 0L) : 0L;
            if (msg.what == AsiAiService.MSG_ENGINE || msg.what == AsiAiService.MSG_MODEL
                    || msg.what == AsiAiService.MSG_INFERENCE) {
                if (pendingCallback != null && (replyJobId == 0L || lifecycle.shouldDeliverCallback(replyJobId))) {
                    pendingCallback.onProgress(msg.what);
                }
                return;
            }
            if (msg.what != AsiAiService.MSG_RESULT) {
                return;
            }
            // Ignore stale results belonging to a cancelled or superseded job.
            if (replyJobId > 0L && !lifecycle.shouldDeliverCallback(replyJobId)) {
                return;
            }
            lifecycle.completeJob(replyJobId);
            busy.set(false);
            AsiAiClient.Callback cb = pendingCallback;
            pendingCallback = null;
            if (cb == null) {
                return;
            }
            if (data == null) {
                cb.onError("Respons AI kosong.");
                return;
            }
            String err = data.getString(AsiAiService.KEY_ERROR, "");
            if (!err.isEmpty()) {
                cb.onError(err);
                return;
            }
            String json = data.getString(AsiAiService.KEY_RESPONSE_JSON, "");
            try {
                Map<String, Object> m = MiniJson.object(json);
                boolean ok = MiniJson.bool(m, "ok", false);
                if (!ok) {
                    cb.onError(MiniJson.str(m, "error", "Analisis AI gagal."));
                    return;
                }
                cb.onResult(
                        MiniJson.str(m, "output", ""),
                        MiniJson.num(m, "loadMs", 0L),
                        MiniJson.num(m, "inferMs", 0L),
                        (int) MiniJson.num(m, "generatedTokens", 0L),
                        MiniJson.num(m, "peakRssKb", 0L));
            } catch (IllegalArgumentException e) {
                cb.onError("Metadata respons AI tidak valid.");
            }
        }
    }
}
