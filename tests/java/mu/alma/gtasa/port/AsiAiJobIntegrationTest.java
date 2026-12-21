// PRODUCTION: AsiAiLifecycle.java
package mu.alma.gtasa.port;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.Random;
import java.util.concurrent.atomic.AtomicLong;

/**
 * EOL 74 P04: Behavioral integration tests for unified client/service/native job identity and cancellation.
 * Reproduces Codex's v73 cross-namespace cancellation bug and service-recreation native watermark collision,
 * and exercises 1,000+ randomized deterministic interleavings.
 */
public final class AsiAiJobIntegrationTest {
    static final String SRC = System.getProperty("gtaind.javasrc", "port/android/app/src/main/java");

    /** Faithful model of native Engine::Impl monotonic watermark & unload behavior in asi_ai_engine.cpp. */
    static final class NativeEngineModel {
        long cancelledUpToJobId = 0L;
        long lastAssignedJobId = 0L;

        void cancelJob(long execJobId) {
            if (execJobId > cancelledUpToJobId)
                cancelledUpToJobId = execJobId;
        }

        void requestCancel() {
            if (lastAssignedJobId > 0L && lastAssignedJobId > cancelledUpToJobId)
                cancelledUpToJobId = lastAssignedJobId;
        }

        void unloadModel() {
            requestCancel();
        }

        boolean loadAndInfer(long execJobId) {
            if (execJobId > lastAssignedJobId)
                lastAssignedJobId = execJobId;
            return !(execJobId > 0L && cancelledUpToJobId >= execJobId);
        }
    }

    public static void main(String[] args) throws Exception {
        Check.begin("Reproducer: client1 cancel pre-bind -> client2(svc1) cancel -> client3(svc2) runs cleanly", "AI74-01");
        {
            AtomicLong processSeq = new AtomicLong(0L);
            AsiAiLifecycle client = new AsiAiLifecycle();
            long session = AsiAiLifecycle.nextClientSessionId();
            AsiAiLifecycle.ServiceJobRegistry service = new AsiAiLifecycle.ServiceJobRegistry(processSeq);
            NativeEngineModel nativeEng = new NativeEngineModel();

            // 1. Client job 1 cancelled before bind (never sent to service)
            long c1 = client.startNewJob();
            Check.eq(c1, 1L, "c1");
            client.cancelActive();

            // 2. Client job 2 reaches service -> allocated execJobId = 1
            long c2 = client.startNewJob();
            Check.eq(c2, 2L, "c2");
            AsiAiLifecycle.ServiceJobRegistry.JobTicket t2 = service.beginJob(session, c2);
            Check.that(!t2.preCancelled, "t2 not pre-cancelled");
            Check.eq(t2.execJobId, 1L, "t2 execJobId");

            // 3. Client cancels job 2 -> sends MSG_CANCEL(session, c2=2) -> service cancels ONLY execJobId=1!
            long cancelClientJob = client.cancelActive();
            Check.eq(cancelClientJob, 2L, "client cancel id");
            long cancelExec = service.cancelClientJob(session, cancelClientJob);
            Check.eq(cancelExec, 1L, "native cancel id is execJobId 1, NOT clientJobId 2");
            nativeEng.cancelJob(cancelExec);
            Check.that(t2.isCancelled(), "t2 cancelled");
            Check.that(!nativeEng.loadAndInfer(t2.execJobId), "t2 aborted in native");
            service.completeJob(t2);

            // 4. Client retries with job 3 -> service allocates execJobId=2 -> MUST NOT BE CANCELLED!
            long c3 = client.startNewJob();
            Check.eq(c3, 3L, "c3");
            AsiAiLifecycle.ServiceJobRegistry.JobTicket t3 = service.beginJob(session, c3);
            Check.that(!t3.preCancelled && !t3.isCancelled(), "t3 not cancelled in service");
            Check.eq(t3.execJobId, 2L, "t3 execJobId");
            Check.that(nativeEng.loadAndInfer(t3.execJobId), "t3 runs cleanly in native");
            Check.that(client.shouldDeliverCallback(c3), "c3 callback accepted");
            Check.that(!client.shouldDeliverCallback(c2), "stale c2 callback rejected");
            service.completeJob(t3);
            client.completeJob(c3);
        }

        Check.begin("Service recreation inside same :asi_ai process never collides with native watermark", "AI74-02");
        {
            AtomicLong processSeq = new AtomicLong(0L);
            NativeEngineModel nativeEng = new NativeEngineModel();
            long session1 = AsiAiLifecycle.nextClientSessionId();

            // Instance 1 runs 3 jobs, cancels job 3, unloads and stops
            AsiAiLifecycle.ServiceJobRegistry svc1 = new AsiAiLifecycle.ServiceJobRegistry(processSeq);
            for (int i = 1; i <= 3; i++) {
                AsiAiLifecycle.ServiceJobRegistry.JobTicket t = svc1.beginJob(session1, i);
                if (i == 3) {
                    nativeEng.cancelJob(svc1.cancelClientJob(session1, i));
                } else {
                    Check.that(nativeEng.loadAndInfer(t.execJobId), "svc1 job " + i);
                }
                svc1.completeJob(t);
            }
            nativeEng.unloadModel();

            // Instance 2 created in SAME :asi_ai process with new client (clientJobId restarts at 1)
            AsiAiLifecycle.ServiceJobRegistry svc2 = new AsiAiLifecycle.ServiceJobRegistry(processSeq);
            long session2 = AsiAiLifecycle.nextClientSessionId();
            AsiAiLifecycle.ServiceJobRegistry.JobTicket nt1 = svc2.beginJob(session2, 1L);
            Check.that(!nt1.preCancelled && !nt1.isCancelled(), "recreated service job 1 not cancelled");
            Check.that(nt1.execJobId > nativeEng.cancelledUpToJobId, "execJobId exceeds prior watermark");
            Check.that(nativeEng.loadAndInfer(nt1.execJobId), "recreated service job 1 succeeds in native");
            svc2.completeJob(nt1);
        }

        Check.begin("Stale cancel, out-of-order pre-cancel, idle unload, trimMemory, and watchdog timeout isolation", "AI74-03");
        {
            AtomicLong processSeq = new AtomicLong(0L);
            NativeEngineModel nativeEng = new NativeEngineModel();
            AsiAiLifecycle.ServiceJobRegistry svc = new AsiAiLifecycle.ServiceJobRegistry(processSeq);
            long sA = AsiAiLifecycle.nextClientSessionId();
            long sB = AsiAiLifecycle.nextClientSessionId();

            // Idle unload before any job runs must NOT set native watermark to 1
            nativeEng.unloadModel();
            Check.eq(nativeEng.cancelledUpToJobId, 0L, "idle unload keeps watermark at 0");

            // Stale cancel for old client job 1 while job 2 is active must NOT cancel job 2
            AsiAiLifecycle.ServiceJobRegistry.JobTicket t2 = svc.beginJob(sA, 2L);
            Check.eq(svc.cancelClientJob(sA, 1L), 0L, "stale cancel ignored for active job 2");
            Check.that(!t2.isCancelled(), "job 2 unaffected");
            Check.that(nativeEng.loadAndInfer(t2.execJobId), "job 2 succeeds");
            svc.completeJob(t2);

            // Out-of-order cancel arrives before MSG_INFER for (sA, 5)
            Check.eq(svc.cancelClientJob(sA, 5L), 0L, "pre-cancel recorded");
            AsiAiLifecycle.ServiceJobRegistry.JobTicket t5 = svc.beginJob(sA, 5L);
            Check.that(t5.preCancelled && t5.isCancelled(), "job 5 caught as pre-cancelled");
            // Different client session with jobId 5 is NOT affected!
            AsiAiLifecycle.ServiceJobRegistry.JobTicket t5b = svc.beginJob(sB, 5L);
            Check.that(!t5b.preCancelled && !t5b.isCancelled(), "other session job 5 unaffected");
            Check.that(nativeEng.loadAndInfer(t5b.execJobId), "other session job 5 succeeds");
            svc.completeJob(t5b);

            // TrimMemory / onLowMemory / timeout while idle returns 0 (does not break next job)
            Check.eq(svc.cancelActive(), 0L, "cancelActive while idle returns 0");
            AsiAiLifecycle.ServiceJobRegistry.JobTicket t6 = svc.beginJob(sA, 6L);
            Check.that(nativeEng.loadAndInfer(t6.execJobId), "job 6 after idle trimMemory succeeds");
            // Watchdog timeout cancels ONLY ticket t6
            long killerExec = svc.cancelTicket(t6);
            Check.eq(killerExec, t6.execJobId, "watchdog cancels exact ticket");
            nativeEng.cancelJob(killerExec);
            Check.that(!nativeEng.loadAndInfer(t6.execJobId), "t6 stopped");
            svc.completeJob(t6);

            // Next job after watchdog timeout runs cleanly
            AsiAiLifecycle.ServiceJobRegistry.JobTicket t7 = svc.beginJob(sA, 7L);
            Check.that(nativeEng.loadAndInfer(t7.execJobId), "job 7 after timeout succeeds");
            svc.completeJob(t7);
        }

        Check.begin("1,000 randomized deterministic client/service/recreation interleavings", "AI74-04");
        {
            Random rng = new Random(0xA174CAFE1234L);
            AtomicLong processSeq = new AtomicLong(0L);
            NativeEngineModel nativeEng = new NativeEngineModel();
            AsiAiLifecycle client = new AsiAiLifecycle();
            long session = AsiAiLifecycle.nextClientSessionId();
            AsiAiLifecycle.ServiceJobRegistry svc = new AsiAiLifecycle.ServiceJobRegistry(processSeq);
            int succeeded = 0;
            int cancelled = 0;

            for (int step = 0; step < 1000; step++) {
                int op = rng.nextInt(10);
                if (op == 0) {
                    // Recreate service in same :asi_ai process
                    nativeEng.unloadModel();
                    svc = new AsiAiLifecycle.ServiceJobRegistry(processSeq);
                } else if (op == 1) {
                    // Recreate client (new session, counter restarts at 1)
                    client = new AsiAiLifecycle();
                    session = AsiAiLifecycle.nextClientSessionId();
                } else if (op == 2) {
                    // Cancel before bind (never reaches service)
                    client.startNewJob();
                    client.cancelActive();
                    cancelled++;
                } else if (op == 3) {
                    // Idle trimMemory / unload
                    long c = svc.cancelActive();
                    if (c > 0L) nativeEng.cancelJob(c);
                    nativeEng.unloadModel();
                } else {
                    // Normal job, optionally cancelled mid-flight or stale-cancelled
                    long cid = client.startNewJob();
                    AsiAiLifecycle.ServiceJobRegistry.JobTicket t = svc.beginJob(session, cid);
                    Check.that(!t.preCancelled, "fresh job must never be preCancelled at step " + step);
                    if (rng.nextInt(3) == 0) {
                        // Cancel active job
                        long cancelId = client.cancelActive();
                        long execCancel = svc.cancelClientJob(session, cancelId);
                        Check.eq(execCancel, t.execJobId, "active cancel matches execJobId");
                        nativeEng.cancelJob(execCancel);
                        Check.that(!nativeEng.loadAndInfer(t.execJobId), "cancelled job stopped");
                        Check.that(!client.shouldDeliverCallback(cid), "cancelled callback blocked");
                        cancelled++;
                    } else {
                        // Send stale cancel for earlier client job -> must NOT hurt active job!
                        if (cid > 1L) {
                            long stale = svc.cancelClientJob(session, cid - 1L);
                            Check.eq(stale, 0L, "stale cancel must not hit active job");
                        }
                        Check.that(!t.isCancelled(), "active job unaffected at step " + step);
                        Check.that(nativeEng.loadAndInfer(t.execJobId), "active job succeeds at step " + step);
                        Check.that(client.shouldDeliverCallback(cid), "callback delivered");
                        succeeded++;
                    }
                    svc.completeJob(t);
                    client.completeJob(cid);
                }
            }
            Check.that(succeeded > 200 && cancelled > 100, "exercised both paths: ok=" + succeeded + " cancel=" + cancelled);
        }

        Check.begin("Production wiring: ServiceJobRegistry, KEY_CLIENT_SESSION_ID, and native requestCancel guard", "AI74-05");
        {
            String svcSrc = new String(Files.readAllBytes(Paths.get(SRC + "/mu/alma/gtasa/port/AsiAiService.java")),
                    StandardCharsets.UTF_8);
            String cliSrc = new String(Files.readAllBytes(Paths.get(SRC + "/mu/alma/gtasa/port/AsiAiClient.java")),
                    StandardCharsets.UTF_8);
            String engSrc = new String(Files.readAllBytes(Paths.get("port/android/app/src/main/cpp/asi_ai/asi_ai_engine.cpp")),
                    StandardCharsets.UTF_8);
            Check.that(svcSrc.contains("ServiceJobRegistry"), "AsiAiService uses ServiceJobRegistry");
            Check.that(svcSrc.contains("KEY_CLIENT_SESSION_ID"), "AsiAiService reads client session ID");
            Check.that(svcSrc.contains("KEY_RELEASE_ID"), "AsiAiService echoes release ID");
            Check.that(cliSrc.contains("KEY_CLIENT_SESSION_ID"), "AsiAiClient sends client session ID");
            Check.that(cliSrc.contains("KEY_RELEASE_ID"), "AsiAiClient tags release ID");
            Check.that(!engSrc.contains("target > 0 ? target : 1"), "native requestCancel never sets watermark=1 when idle");
        }

        Check.finish("AsiAiJobIntegrationTest");
    }
}
