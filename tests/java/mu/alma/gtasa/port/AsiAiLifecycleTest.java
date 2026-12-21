// PRODUCTION: AsiAiLifecycle.java
package mu.alma.gtasa.port;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;

/**
 * EOL 73 P06: Host tests for AsiAiLifecycle job-generation cancellation, stale callback rejection,
 * honest release outcomes before PLAY, stage labels, and non-blocking service/native contracts.
 */
public final class AsiAiLifecycleTest {
    static final String SRC = System.getProperty("gtaind.javasrc", "port/android/app/src/main/java");

    public static void main(String[] args) throws Exception {
        Check.begin("Monotonic job IDs and cancellation watermarks never drop cancellations", "AI-P06-01");
        AsiAiLifecycle lc = new AsiAiLifecycle();
        long j1 = lc.startNewJob();
        Check.eq(j1, 1L, "first job id");
        Check.that(lc.shouldDeliverCallback(j1), "active job delivers callback");
        Check.that(!lc.isCancelled(j1), "job 1 not cancelled initially");

        // Cancel job 1 -> stays cancelled forever even after a new job starts
        lc.cancelJob(j1);
        Check.that(lc.isCancelled(j1), "job 1 cancelled");
        Check.that(!lc.shouldDeliverCallback(j1), "stale job 1 callback rejected");

        // Repeated analysis: job 2 starts clean without resetting job 1 watermark
        long j2 = lc.startNewJob();
        Check.eq(j2, 2L, "second job id");
        Check.that(!lc.isCancelled(j2), "job 2 unaffected by job 1 cancel");
        Check.that(lc.shouldDeliverCallback(j2), "job 2 delivers callback");
        Check.that(!lc.shouldDeliverCallback(j1), "job 1 still rejected while job 2 active");

        // Cancel active job 2 (e.g. PLAY pressed mid-analysis)
        long water = lc.cancelActive();
        Check.eq(water, 2L, "cancelActive advances watermark to 2");
        Check.that(lc.isCancelled(j2), "job 2 cancelled");
        Check.that(!lc.shouldDeliverCallback(j2), "job 2 callback suppressed after cancel");
        lc.completeJob(j2);
        Check.eq(lc.currentJobId(), 0L, "no active job after completion");

        Check.begin("Honest release outcomes distinguish clean ack from timeout/disconnect", "AI-P06-02");
        Check.eq(lc.lastReleaseOutcome(), AsiAiLifecycle.ReleaseOutcome.NOT_BOUND, "initial outcome");
        lc.noteReleaseOutcome(AsiAiLifecycle.ReleaseOutcome.RELEASED_TIMEOUT);
        Check.eq(lc.lastReleaseOutcome(), AsiAiLifecycle.ReleaseOutcome.RELEASED_TIMEOUT, "timeout preserved");
        lc.noteReleaseOutcome(AsiAiLifecycle.ReleaseOutcome.RELEASED_CLEAN);
        Check.eq(lc.lastReleaseOutcome(), AsiAiLifecycle.ReleaseOutcome.RELEASED_CLEAN, "clean release recorded");

        Check.begin("Real lifecycle stages have honest Indonesian labels with no fake percentages", "AI-P06-03");
        int[] stages = {
                AsiAiLifecycle.STAGE_CHECKING_FILES, AsiAiLifecycle.STAGE_CHECKING_RAM,
                AsiAiLifecycle.STAGE_PREPARING_RUNTIME, AsiAiLifecycle.STAGE_LOADING_MODEL,
                AsiAiLifecycle.STAGE_ANALYZING, AsiAiLifecycle.STAGE_BUILDING_RESULT,
                AsiAiLifecycle.STAGE_CANCELLING, AsiAiLifecycle.STAGE_RELEASING,
                AsiAiLifecycle.STAGE_DONE, AsiAiLifecycle.STAGE_FAILED
        };
        for (int st : stages) {
            String lbl = AsiAiLifecycle.stageLabel(st);
            Check.that(lbl != null && !lbl.isEmpty() && !lbl.contains("%"), "stage label valid & no fake %: " + lbl);
        }

        Check.begin("AsiAiService never blocks main thread on nativeUnloadModel & engine uses monotonic job cancellation", "AI-P06-04");
        String svc = new String(Files.readAllBytes(Paths.get(SRC + "/mu/alma/gtasa/port/AsiAiService.java")),
                StandardCharsets.UTF_8);
        String client = new String(Files.readAllBytes(Paths.get(SRC + "/mu/alma/gtasa/port/AsiAiClient.java")),
                StandardCharsets.UTF_8);
        String eng = new String(Files.readAllBytes(Paths.get("port/android/app/src/main/cpp/asi_ai/asi_ai_engine.cpp")),
                StandardCharsets.UTF_8);
        Check.that(svc.contains("scheduleWorkerUnload()"), "AsiAiService offloads unload to worker");
        Check.that(svc.contains("cancelNativeAsync("), "AsiAiService triggers lock-free cancel immediately");
        Check.that(!svc.contains("releaseNativeModel();"), "no synchronous releaseNativeModel() on main thread");
        Check.that(client.contains("shouldDeliverCallback"), "AsiAiClient filters stale job callbacks");
        Check.that(client.contains("ReleaseOutcome.RELEASED_TIMEOUT"), "AsiAiClient distinguishes timeout from clean release");
        Check.that(eng.contains("cancelledUpToJobId"), "native engine uses monotonic cancel watermark");
        Check.that(eng.contains("loadProgressCallback"), "native loadModel supports mid-load cancellation");
        Check.that(!eng.contains("cancelFlag.store(false"), "native engine never resets cancelFlag to false");

        Check.finish("AsiAiLifecycleTest");
    }
}
