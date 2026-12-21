// PRODUCTION: PerfMonitor.java
package mu.alma.gtasa.port;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.ArrayList;
import java.util.List;

/** v1.1.0 (55) P09: the Performance Monitor's overlay text, report and wiring (REG-166..REG-168). */
public class PerfMonitorTest {
    static float[] snap(int seq) {
        float[] s = new float[PerfMonitor.F_COUNT];
        for (int i = 0; i < s.length; i++)
            s[i] = -1;
        s[PerfMonitor.F_SEQUENCE] = seq;
        return s;
    }

    public static void main(String[] args) throws Exception {
        Check.begin("the Java fields follow perf_monitor.h's Field order", "REG-166");
        String header = new String(Files.readAllBytes(Paths.get("port/linux/platform/perf_monitor.h")),
                StandardCharsets.UTF_8).replace("\r\n", "\n");
        int from = header.indexOf("enum Field"), to = header.indexOf("F_COUNT", from);
        List<String> names = new ArrayList<String>();
        for (String line : header.substring(from, to).split("\n")) {
            String t = line.trim();
            if (t.startsWith("F_"))
                names.add(t.substring(0, t.indexOf(',')));
        }
        String[] expect = {"F_FPS", "F_FRAME_MS", "F_P95_MS", "F_P99_MS", "F_WORST_MS", "F_RSS_MB", "F_STREAM_MB",
                "F_STREAM_CAP_MB", "F_STREAM_PENDING", "F_CLEO_MS", "F_LUA_MS", "F_PEDS", "F_PEDS_MAX", "F_CARS",
                "F_CARS_MAX", "F_OBJECTS", "F_OBJECTS_MAX", "F_TRIMS", "F_SEQUENCE"};
        Check.eq(names, java.util.Arrays.asList(expect), "names and order");
        for (int i = 0; i < expect.length; i++)
            Check.eq(PerfMonitor.class.getDeclaredField(expect[i]).getInt(null), i, expect[i]);
        Check.eq(PerfMonitor.F_COUNT, expect.length, "count");
        Check.that(header.contains("F_COUNT\n};"), "F_COUNT closes the enum");

        Check.begin("overlay text: modes, N/A for what is not measured, the scope keeps it to one line", "REG-166");
        float[] s = snap(3);
        s[PerfMonitor.F_FPS] = 59.6f;
        s[PerfMonitor.F_FRAME_MS] = 16.78f;
        s[PerfMonitor.F_P99_MS] = 33.2f;
        s[PerfMonitor.F_RSS_MB] = 812f;
        s[PerfMonitor.F_STREAM_MB] = 140f;
        s[PerfMonitor.F_STREAM_CAP_MB] = 256f;
        s[PerfMonitor.F_PEDS] = 12f;
        s[PerfMonitor.F_PEDS_MAX] = 140f;
        Check.eq(PerfMonitor.format(s, PerfMonitor.OFF), null, "off: nothing");
        Check.eq(PerfMonitor.format(snap(0), PerfMonitor.COMPACT), null, "no snapshot yet");
        Check.eq(PerfMonitor.format(s, PerfMonitor.FPS_ONLY), "60 FPS", "fps only");
        Check.eq(PerfMonitor.format(s, PerfMonitor.COMPACT), "60 FPS  16.8 ms  P99 33 ms  RAM 812 MB", "compact");
        String d = PerfMonitor.format(s, PerfMonitor.DETAILED);
        Check.that(d.startsWith("60 FPS  16.8 ms") && d.contains("Streaming 140/256 MB  antre N/A")
                && d.contains("CLEO N/A ms") && d.contains("Ped 12/140  Mobil N/A") && d.contains("GPU/VRAM/suhu: N/A"),
                d);
        Check.that(!d.contains("-1"), "never a raw -1");
        Check.eq(PerfMonitor.effectiveMode(PerfMonitor.DETAILED, true), PerfMonitor.FPS_ONLY, "scope: one line");
        Check.eq(PerfMonitor.effectiveMode(PerfMonitor.COMPACT, true), PerfMonitor.FPS_ONLY, "scope: compact too");
        Check.eq(PerfMonitor.effectiveMode(PerfMonitor.OFF, true), PerfMonitor.OFF, "scope: off stays off");
        Check.eq(PerfMonitor.effectiveMode(PerfMonitor.DETAILED, false), PerfMonitor.DETAILED, "no scope");
        Check.eq(PerfMonitor.mode(7), PerfMonitor.OFF, "unknown mode");
        Check.eq(PerfMonitor.interval(750), 1000, "unknown interval");
        Check.eq(PerfMonitor.interval(500), 500, "interval");
        Check.eq(PerfMonitor.index(9, 4, 0), 0, "corner fallback");

        Check.begin("the report: bounded history, repeated snapshots once, min/mean/max, N/A", "REG-167");
        PerfMonitor.History h = new PerfMonitor.History();
        Check.that(!h.add(snap(0)) && !h.add(null) && !h.add(new float[3]), "no snapshot / malformed: refused");
        for (int i = 1; i <= PerfMonitor.REPORT_MAX_SAMPLES + 50; i++) {
            float[] x = snap(i);
            x[PerfMonitor.F_FPS] = i <= 50 ? 10 : 60;
            x[PerfMonitor.F_RSS_MB] = 500;
            Check.that(h.add(x) && !h.add(x), "once: " + i);
        }
        Check.eq(h.size(), PerfMonitor.REPORT_MAX_SAMPLES, "bounded");
        String r = PerfMonitor.report(h, "model: X");
        Check.that(r.contains("model: X") && r.contains("600 sampel"), "header");
        Check.that(r.matches("(?s).*FPS\\s+60\\.00\\s+60\\.00\\s+60\\.00.*"), "the oldest dropped: " + r);
        Check.that(r.matches("(?s).*RSS \\(MB\\)\\s+500\\.00.*"), "RSS");
        Check.that(r.matches("(?s).*CLEO \\(ms/frame\\)\\s+N/A\\s+N/A\\s+N/A.*"), "never measured: N/A");
        Check.that(r.contains("GPU, VRAM, suhu: N/A"), "no made-up GPU numbers");

        Check.begin("wiring: OFF by default, polled only while on, the scope shrinks it, report on pause", "REG-168");
        String root = System.getProperty("gtaind.javasrc", "port/android/app/src/main/java") + "/mu/alma/gtasa/port/";
        String game = new String(Files.readAllBytes(Paths.get(root + "GameActivity.java")), StandardCharsets.UTF_8)
                .replace("\r\n", "\n");
        String gate = new String(Files.readAllBytes(Paths.get(root + "GateActivity.java")), StandardCharsets.UTF_8)
                .replace("\r\n", "\n");
        String dialog = new String(Files.readAllBytes(Paths.get(root + "InGameSettingsDialog.java")),
                StandardCharsets.UTF_8).replace("\r\n", "\n");
        int tick = game.indexOf("private final Runnable perfTick");
        String tickBody = game.substring(tick, game.indexOf("\n    };\n", tick));
        int offAt = tickBody.indexOf("perfMode == PerfMonitor.OFF)\n                return;");
        Check.that(offAt >= 0 && offAt < tickBody.indexOf("nativePerfSnapshot("), "OFF: no poll");
        Check.that(tickBody.contains("PerfMonitor.effectiveMode(perfMode, perfScope)"), "the scope is honoured");
        Check.that(game.contains("perfScope = (state & SniperScopeToggle.SNIPER_SCOPE_BIT) != 0;"), "scope bit");
        int pause = game.indexOf("protected void onPause()");
        String pauseBody = game.substring(pause, game.indexOf("\n    }\n", pause));
        Check.that(pauseBody.contains("fpsHandler.removeCallbacks(perfTick);") && pauseBody.contains("writePerfReport();"),
                "pause: poll stopped, report written");
        int report = game.indexOf("private void writePerfReport()");
        String reportBody = game.substring(report, game.indexOf("\n    }\n", report));
        Check.that(reportBody.contains("new Thread(") && reportBody.indexOf("AtomicText.write(")
                > reportBody.indexOf("new Thread("), "report written off the UI thread");
        Check.that(gate.contains("out.append(\"perf_monitor=\").append(PerfMonitor.mode(prefs.getInt(LauncherSettings.KEY_PERF_MODE,\n                PerfMonitor.OFF)))"),
                "launcher.conf: OFF unless chosen");
        Check.that(dialog.contains("activity.applyPerfMonitor(true);"), "in-game: live");
        int copy = gate.indexOf("private void copyPerfReport()");
        String copyBody = gate.substring(copy, gate.indexOf("\n    }\n", copy));
        Check.that(copyBody.indexOf("libraryWork.execute(") < copyBody.indexOf("AtomicText.read("), "copy: off the UI thread");
        Check.finish("PerfMonitor");
    }
}
