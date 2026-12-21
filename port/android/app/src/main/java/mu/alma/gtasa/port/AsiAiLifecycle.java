package mu.alma.gtasa.port;

import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicLong;

/**
 * EOL 73 P06 / EOL 74 P04: Pure Java job-generation, isolated service-job registry, and PLAY release gate
 * for AsiAiClient, AsiAiService, and GateActivity.
 * Guarantees monotonic cancellation without client/service ID namespace collisions or process-wide
 * service-recreation leaks, ignores stale IPC callbacks and stale release acks, waits for idle-resident
 * model release before PLAY, and maps real lifecycle stages to Indonesian labels without fake percentages.
 */
final class AsiAiLifecycle {
    enum ReleaseOutcome {
        NOT_BOUND,
        RELEASED_CLEAN,
        RELEASED_TIMEOUT,
        RELEASED_DISCONNECTED
    }

    static final int STAGE_CHECKING_FILES = 1;
    static final int STAGE_CHECKING_RAM = 2;
    static final int STAGE_PREPARING_RUNTIME = 3;
    static final int STAGE_LOADING_MODEL = 4;
    static final int STAGE_ANALYZING = 5;
    static final int STAGE_BUILDING_RESULT = 6;
    static final int STAGE_CANCELLING = 7;
    static final int STAGE_RELEASING = 8;
    static final int STAGE_DONE = 9;
    static final int STAGE_FAILED = 10;

    private static final AtomicLong CLIENT_SESSION_SEQ = new AtomicLong(0L);
    private static final AtomicLong PROCESS_EXEC_SEQ = new AtomicLong(0L);

    private final AtomicLong nextId = new AtomicLong(0L);
    private final AtomicLong activeJobId = new AtomicLong(0L);
    private final AtomicLong cancelledUpTo = new AtomicLong(0L);
    private final AtomicLong releaseSeq = new AtomicLong(0L);
    private final AtomicLong activeReleaseId = new AtomicLong(0L);
    private volatile ReleaseOutcome lastReleaseOutcome = ReleaseOutcome.NOT_BOUND;

    static long nextClientSessionId() {
        return CLIENT_SESSION_SEQ.incrementAndGet();
    }

    long startNewJob() {
        long id = nextId.incrementAndGet();
        activeJobId.set(id);
        return id;
    }

    long currentJobId() {
        return activeJobId.get();
    }

    long cancelJob(long jobId) {
        long target = jobId > 0L ? jobId : Math.max(activeJobId.get(), nextId.get());
        if (target <= 0L)
            return 0L;
        while (true) {
            long prev = cancelledUpTo.get();
            if (target <= prev)
                return prev;
            if (cancelledUpTo.compareAndSet(prev, target))
                return target;
        }
    }

    long cancelActive() {
        long id = activeJobId.get();
        if (id > 0L)
            return cancelJob(id);
        return cancelJob(nextId.get());
    }

    boolean isCancelled(long jobId) {
        return jobId > 0L && cancelledUpTo.get() >= jobId;
    }

    /** True only if jobId is still the active job and has not been cancelled. */
    boolean shouldDeliverCallback(long jobId) {
        if (jobId <= 0L)
            return false;
        return activeJobId.get() == jobId && !isCancelled(jobId);
    }

    void completeJob(long jobId) {
        activeJobId.compareAndSet(jobId, 0L);
    }

    long startRelease() {
        long cur = activeReleaseId.get();
        if (cur > 0L)
            return cur;
        long next = releaseSeq.incrementAndGet();
        if (activeReleaseId.compareAndSet(0L, next))
            return next;
        return activeReleaseId.get();
    }

    long activeReleaseId() {
        return activeReleaseId.get();
    }

    boolean matchesActiveRelease(long releaseId) {
        long cur = activeReleaseId.get();
        return cur > 0L && releaseId == cur;
    }

    // A UI deadline expires the PLAY attempt, not the worker's unload.
    boolean expirePlayWait() {
        if (activeReleaseId.get() <= 0L)
            return false;
        noteReleaseOutcome(ReleaseOutcome.RELEASED_TIMEOUT);
        return true;
    }

    boolean readyForPlay() {
        return activeReleaseId.get() == 0L && lastReleaseOutcome != ReleaseOutcome.RELEASED_TIMEOUT;
    }

    boolean completeRelease(long expectedReleaseId, ReleaseOutcome outcome) {
        long cur = activeReleaseId.get();
        if (cur == 0L) {
            noteReleaseOutcome(outcome);
            return false;
        }
        if (expectedReleaseId > 0L && cur != expectedReleaseId)
            return false;
        if (!activeReleaseId.compareAndSet(cur, 0L))
            return false;
        noteReleaseOutcome(outcome);
        return true;
    }

    void noteReleaseOutcome(ReleaseOutcome outcome) {
        lastReleaseOutcome = outcome == null ? ReleaseOutcome.NOT_BOUND : outcome;
    }

    ReleaseOutcome lastReleaseOutcome() {
        return lastReleaseOutcome;
    }

    /**
     * Service-side job registry isolating client job IDs from native execution IDs.
     * Uses a process-wide monotonic execution counter so recreating AsiAiService inside the same :asi_ai process
     * never collides with a prior native cancellation watermark, and maps exact (clientSessionId, clientJobId)
     * pairs so cancelling client job N never cancels an unrelated later execution token.
     */
    static final class ServiceJobRegistry {
        private static final int PRE_CANCEL_RING_SIZE = 32;

        static final class JobTicket {
            final long clientSessionId;
            final long clientJobId;
            final long execJobId;
            final boolean preCancelled;
            private final AtomicBoolean cancelled;

            JobTicket(long clientSessionId, long clientJobId, long execJobId, boolean preCancelled) {
                this.clientSessionId = clientSessionId;
                this.clientJobId = clientJobId;
                this.execJobId = execJobId;
                this.preCancelled = preCancelled;
                this.cancelled = new AtomicBoolean(preCancelled);
            }

            boolean isCancelled() {
                return cancelled.get();
            }

            void markCancelled() {
                cancelled.set(true);
            }

            boolean matchesClient(long sessionId, long jobId) {
                if (jobId <= 0L)
                    return true;
                if (this.clientJobId != jobId)
                    return false;
                return sessionId <= 0L || this.clientSessionId <= 0L || this.clientSessionId == sessionId;
            }
        }

        private final AtomicLong execSeq;
        private final long[] preCancelSession = new long[PRE_CANCEL_RING_SIZE];
        private final long[] preCancelJob = new long[PRE_CANCEL_RING_SIZE];
        private int preCancelPos = 0;
        private JobTicket active;

        ServiceJobRegistry() {
            this(PROCESS_EXEC_SEQ);
        }

        ServiceJobRegistry(AtomicLong sharedExecSeq) {
            this.execSeq = sharedExecSeq != null ? sharedExecSeq : PROCESS_EXEC_SEQ;
        }

        synchronized JobTicket beginJob(long clientSessionId, long clientJobId) {
            boolean preCancelled = clientJobId > 0L && isPreCancelledLocked(clientSessionId, clientJobId);
            if (preCancelled) {
                return new JobTicket(clientSessionId, clientJobId, 0L, true);
            }
            long execId = execSeq.incrementAndGet();
            JobTicket ticket = new JobTicket(clientSessionId, clientJobId, execId, false);
            active = ticket;
            return ticket;
        }

        /** Cancels exact (clientSessionId, clientJobId); returns native execJobId to cancel, or 0 if none active. */
        synchronized long cancelClientJob(long clientSessionId, long clientJobId) {
            if (clientJobId > 0L) {
                rememberPreCancelLocked(clientSessionId, clientJobId);
            }
            if (active != null && active.matchesClient(clientSessionId, clientJobId)) {
                active.markCancelled();
                return active.execJobId;
            }
            return 0L;
        }

        /** Cancels ONLY the currently active execution ticket (used by timeout, trimMemory, release, destroy). */
        synchronized long cancelTicket(JobTicket ticket) {
            if (ticket == null)
                return 0L;
            ticket.markCancelled();
            return ticket.execJobId;
        }

        /** Cancels the currently active job if any; returns its native execJobId, or 0 if idle. */
        synchronized long cancelActive() {
            if (active == null)
                return 0L;
            active.markCancelled();
            return active.execJobId;
        }

        synchronized void completeJob(JobTicket ticket) {
            if (active == ticket) {
                active = null;
            }
        }

        synchronized JobTicket currentActive() {
            return active;
        }

        private void rememberPreCancelLocked(long sessionId, long jobId) {
            preCancelSession[preCancelPos] = sessionId;
            preCancelJob[preCancelPos] = jobId;
            preCancelPos = (preCancelPos + 1) % PRE_CANCEL_RING_SIZE;
        }

        private boolean isPreCancelledLocked(long sessionId, long jobId) {
            for (int i = 0; i < PRE_CANCEL_RING_SIZE; i++) {
                if (preCancelJob[i] == jobId) {
                    long s = preCancelSession[i];
                    if (s == sessionId || s <= 0L || sessionId <= 0L) {
                        return true;
                    }
                }
            }
            return false;
        }
    }

    /**
     * Pure-Java PLAY launch gate coordinating active/idle AI model release before starting :game.
     * Prevents duplicate launches on repeated PLAY taps and suppresses launch after Activity destruction.
     */
    static final class LaunchReleaseGate {
        enum Action {
            LAUNCH_NOW,
            ASK_STOP_BUSY_AI,
            WAIT_IDLE_AI_RELEASE,
            IGNORE_IN_FLIGHT
        }

        private boolean releasePending;
        private boolean destroyed;

        synchronized Action decidePlay(boolean pluginCheckRunning, boolean aiBusy, boolean aiNeedsRelease) {
            if (destroyed || pluginCheckRunning || releasePending)
                return Action.IGNORE_IN_FLIGHT;
            if (aiBusy)
                return Action.ASK_STOP_BUSY_AI;
            if (aiNeedsRelease)
                return Action.WAIT_IDLE_AI_RELEASE;
            return Action.LAUNCH_NOW;
        }

        synchronized boolean isPending() {
            return releasePending;
        }

        synchronized boolean beginRelease() {
            if (destroyed || releasePending)
                return false;
            releasePending = true;
            return true;
        }

        /** Returns true iff launch should proceed (gate was pending and Activity is not destroyed). */
        synchronized boolean completeRelease() {
            if (!releasePending)
                return false;
            releasePending = false;
            return !destroyed;
        }

        synchronized void markDestroyed() {
            destroyed = true;
            releasePending = false;
        }
    }

    static String stageLabel(int stage) {
        switch (stage) {
            case STAGE_CHECKING_FILES: return "Memeriksa file...";
            case STAGE_CHECKING_RAM: return "Memeriksa kapasitas RAM...";
            case STAGE_PREPARING_RUNTIME: return "Menyiapkan runtime...";
            case STAGE_LOADING_MODEL: return "Memuat model...";
            case STAGE_ANALYZING: return "Menganalisis...";
            case STAGE_BUILDING_RESULT: return "Menyusun hasil...";
            case STAGE_CANCELLING: return "Membatalkan...";
            case STAGE_RELEASING: return "Melepaskan model...";
            case STAGE_DONE: return "Selesai.";
            case STAGE_FAILED: return "Gagal.";
            default: return "Memproses...";
        }
    }
}
