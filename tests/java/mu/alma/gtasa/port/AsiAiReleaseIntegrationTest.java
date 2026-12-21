// PRODUCTION: AsiAiLifecycle.java
package mu.alma.gtasa.port;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;

/**
 * EOL 74 P04: Behavioral integration tests for idle-resident AI model release before PLAY,
 * release-ID correlation, double-PLAY tap protection, Activity destruction guard, and honest outcomes.
 */
public final class AsiAiReleaseIntegrationTest {
    static final String SRC = System.getProperty("gtaind.javasrc", "port/android/app/src/main/java");

    public static void main(String[] args) throws Exception {
        Check.begin("Idle-resident model after finished analysis MUST wait for release before PLAY", "AIREL74-01");
        {
            AsiAiLifecycle.LaunchReleaseGate gate = new AsiAiLifecycle.LaunchReleaseGate();
            // No AI bound -> immediate launch
            Check.eq(gate.decidePlay(false, false, false),
                    AsiAiLifecycle.LaunchReleaseGate.Action.LAUNCH_NOW, "not bound launches immediately");
            // Busy AI -> asks confirmation dialog first
            Check.eq(gate.decidePlay(false, true, true),
                    AsiAiLifecycle.LaunchReleaseGate.Action.ASK_STOP_BUSY_AI, "busy AI asks user");
            // Finished analysis (busy == false) BUT service still bound with mapped GGUF -> MUST wait for release!
            Check.eq(gate.decidePlay(false, false, true),
                    AsiAiLifecycle.LaunchReleaseGate.Action.WAIT_IDLE_AI_RELEASE, "idle resident waits for release");

            Check.that(gate.beginRelease(), "begin idle release");
            // Repeated PLAY tap during release MUST be ignored (no double launch!)
            Check.eq(gate.decidePlay(false, false, true),
                    AsiAiLifecycle.LaunchReleaseGate.Action.IGNORE_IN_FLIGHT, "double tap ignored while releasing");
            Check.that(!gate.beginRelease(), "second beginRelease blocked");
            // Release completes -> gate allows continuing into checkPluginsThenLaunch
            Check.that(gate.completeRelease(), "completeRelease returns true while alive");
            // Duplicate completion callback does NOT launch twice
            Check.that(!gate.completeRelease(), "duplicate completeRelease returns false");
            // Now AI is unbound -> PLAY proceeds immediately
            Check.eq(gate.decidePlay(false, false, false),
                    AsiAiLifecycle.LaunchReleaseGate.Action.LAUNCH_NOW, "after release, launches now");
        }

        Check.begin("Activity destroyed during async release MUST NOT launch :game", "AIREL74-02");
        {
            AsiAiLifecycle.LaunchReleaseGate gate = new AsiAiLifecycle.LaunchReleaseGate();
            Check.eq(gate.decidePlay(false, false, true),
                    AsiAiLifecycle.LaunchReleaseGate.Action.WAIT_IDLE_AI_RELEASE, "wait idle");
            Check.that(gate.beginRelease(), "begin release");
            gate.markDestroyed();
            Check.that(!gate.completeRelease(), "destroyed activity suppresses launch");
            Check.eq(gate.decidePlay(false, false, false),
                    AsiAiLifecycle.LaunchReleaseGate.Action.IGNORE_IN_FLIGHT, "destroyed gate rejects new PLAY");
        }

        Check.begin("Release-ID correlation ignores stale MSG_RELEASED acks and records honest outcomes", "AIREL74-03");
        {
            AsiAiLifecycle lc = new AsiAiLifecycle();
            long r1 = lc.startRelease();
            Check.eq(r1, 1L, "first release id");
            // Calling startRelease while r1 is active returns the same r1 (coalesced)
            Check.eq(lc.startRelease(), 1L, "coalesced release id");
            // r1 times out
            Check.that(lc.completeRelease(r1, AsiAiLifecycle.ReleaseOutcome.RELEASED_TIMEOUT), "r1 timeout completes");
            Check.eq(lc.lastReleaseOutcome(), AsiAiLifecycle.ReleaseOutcome.RELEASED_TIMEOUT, "outcome is timeout");

            // Start second release r2
            long r2 = lc.startRelease();
            Check.eq(r2, 2L, "second release id");
            // Late MSG_RELEASED from r1 MUST BE IGNORED while r2 is active!
            Check.that(!lc.matchesActiveRelease(r1), "stale r1 does not match active r2");
            Check.that(!lc.completeRelease(r1, AsiAiLifecycle.ReleaseOutcome.RELEASED_CLEAN), "stale r1 rejected");
            Check.eq(lc.activeReleaseId(), r2, "r2 still active");

            // Matching r2 clean ack completes cleanly
            Check.that(lc.matchesActiveRelease(r2), "r2 matches");
            Check.that(lc.completeRelease(r2, AsiAiLifecycle.ReleaseOutcome.RELEASED_CLEAN), "r2 completes cleanly");
            Check.eq(lc.lastReleaseOutcome(), AsiAiLifecycle.ReleaseOutcome.RELEASED_CLEAN, "outcome is clean");
            Check.eq(lc.activeReleaseId(), 0L, "no active release");
        }

        Check.begin("Production wiring: GateActivity waits for idle-resident release and guards destruction", "AIREL74-04");
        {
            String gateSrc = new String(Files.readAllBytes(Paths.get(SRC + "/mu/alma/gtasa/port/GateActivity.java")),
                    StandardCharsets.UTF_8);
            String cliSrc = new String(Files.readAllBytes(Paths.get(SRC + "/mu/alma/gtasa/port/AsiAiClient.java")),
                    StandardCharsets.UTF_8);
            Check.that(cliSrc.contains("boolean needsReleaseBeforePlay()"), "AsiAiClient exposes needsReleaseBeforePlay");
            Check.that(gateSrc.contains("needsReleaseBeforePlay()"), "GateActivity checks idle-resident model");
            Check.that(gateSrc.contains("WAIT_IDLE_AI_RELEASE"), "GateActivity handles idle-resident wait");
            Check.that(gateSrc.contains("playReleaseGate.markDestroyed()"), "GateActivity marks gate destroyed in onDestroy");
            Check.that(gateSrc.contains("!isFinishing() && !isDestroyed()"), "GateActivity checks finishing/destroyed before relaunch");
            // Ensure old fire-and-forget releaseBeforePlay(null) inside checkPluginsThenLaunch is gone
            int at = gateSrc.indexOf("private void checkPluginsThenLaunch(");
            int end = gateSrc.indexOf("\n    }\n", at);
            String body = at > 0 && end > at ? gateSrc.substring(at, end) : "";
            Check.that(!body.contains("releaseBeforePlay(null)"), "no fire-and-forget releaseBeforePlay(null) in launch path");
        }

        Check.begin("PLAY deadline keeps active release until actual acknowledgement", "AIREL75-01");
        {
            AsiAiLifecycle client = new AsiAiLifecycle();
            AsiAiLifecycle.LaunchReleaseGate gate = new AsiAiLifecycle.LaunchReleaseGate();
            long rel = client.startRelease();
            Check.that(gate.beginRelease(), "first PLAY");
            Check.that(client.expirePlayWait() && !client.readyForPlay(), "deadline cannot launch");
            Check.that(gate.completeRelease(), "UI is free to retry");
            Check.that(!client.matchesActiveRelease(0) && !client.matchesActiveRelease(rel + 1), "no stale ACK");
            Check.eq(client.startRelease(), rel, "same pending request");
            Check.that(client.completeRelease(rel, AsiAiLifecycle.ReleaseOutcome.RELEASED_CLEAN), "late ACK");
            Check.that(client.readyForPlay() && !gate.completeRelease(), "no launch after timeout");
            Check.that(!client.expirePlayWait(), "stale timer ignored");
        }
        Check.finish("AsiAiReleaseIntegrationTest");
    }
}
