package mu.alma.gtasa.port;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/**
 * v1.1.0 (55) P09: the Performance Monitor's text. The game measures (perf_monitor.h: a ring of frame times, a
 * snapshot an interval) and GameActivity polls the snapshot at that interval into one overlay TextView: no GL work,
 * no allocation a frame, nothing at all while the mode is OFF. What the game cannot measure is N/A (-1 in the
 * snapshot): no GPU load, VRAM or temperature is shown, made up or guessed. Pure Java: host-tested.
 */
final class PerfMonitor {
    // perf_monitor.h's Field order (PerfMonitorTest reads the header and checks it)
    static final int F_FPS = 0, F_FRAME_MS = 1, F_P95_MS = 2, F_P99_MS = 3, F_WORST_MS = 4, F_RSS_MB = 5,
            F_STREAM_MB = 6, F_STREAM_CAP_MB = 7, F_STREAM_PENDING = 8, F_CLEO_MS = 9, F_LUA_MS = 10, F_PEDS = 11,
            F_PEDS_MAX = 12, F_CARS = 13, F_CARS_MAX = 14, F_OBJECTS = 15, F_OBJECTS_MAX = 16, F_TRIMS = 17,
            F_SEQUENCE = 18, F_COUNT = 19;

    static final int OFF = 0, FPS_ONLY = 1, COMPACT = 2, DETAILED = 3;
    static final String[] MODE_LABELS = {"MATI", "FPS SAJA", "RINGKAS", "DETAIL"};
    static final String[] CORNER_LABELS = {"KIRI ATAS", "KANAN ATAS", "KIRI BAWAH", "KANAN BAWAH"};
    static final int[] INTERVALS_MS = {500, 1000, 2000};
    static final float[] TEXT_SP = {10f, 12f, 14f};
    static final String[] SIZE_LABELS = {"KECIL", "SEDANG", "BESAR"};
    static final int[] OPACITY_PERCENT = {50, 75, 100};
    static final int REPORT_MAX_SAMPLES = 600;
    static final String REPORT_FILE = ".gtaind/perf_report.txt";

    private PerfMonitor() {
    }

    static int mode(int stored) {
        return stored >= OFF && stored <= DETAILED ? stored : OFF;
    }

    static int index(int stored, int count, int fallback) {
        return stored >= 0 && stored < count ? stored : fallback;
    }

    static int interval(int stored) {
        for (int v : INTERVALS_MS)
            if (v == stored)
                return v;
        return 1000;
    }

    /** while the sniper scope is up the overlay shrinks to one line, so it never covers the scope's view */
    static int effectiveMode(int mode, boolean scopeUp) {
        return scopeUp && mode > FPS_ONLY ? FPS_ONLY : mode;
    }

    private static boolean has(float[] s, int f) {
        return s != null && s.length > f && s[f] >= 0;
    }

    private static String num(float[] s, int f, String format) {
        return has(s, f) ? String.format(Locale.ROOT, format, s[f]) : "N/A";
    }

    private static String pair(float[] s, int used, int max) {
        return has(s, used) && has(s, max) ? String.format(Locale.ROOT, "%.0f/%.0f", s[used], s[max]) : "N/A";
    }

    /** The overlay's text for a snapshot (null: none yet, or OFF). */
    static String format(float[] s, int mode) {
        if (mode == OFF || s == null || s.length < F_COUNT || s[F_SEQUENCE] <= 0)
            return null;
        String fps = num(s, F_FPS, "%.0f") + " FPS";
        if (mode == FPS_ONLY)
            return fps;
        String compact = fps + "  " + num(s, F_FRAME_MS, "%.1f") + " ms  P99 " + num(s, F_P99_MS, "%.0f")
                + " ms  RAM " + num(s, F_RSS_MB, "%.0f") + " MB";
        if (mode == COMPACT)
            return compact;
        return compact
                + "\nP95 " + num(s, F_P95_MS, "%.1f") + " ms  terburuk " + num(s, F_WORST_MS, "%.0f") + " ms"
                + "\nStreaming " + pair(s, F_STREAM_MB, F_STREAM_CAP_MB) + " MB  antre " + num(s, F_STREAM_PENDING, "%.0f")
                + "\nCLEO " + num(s, F_CLEO_MS, "%.2f") + " ms  Lua " + num(s, F_LUA_MS, "%.2f") + " ms"
                + "\nPed " + pair(s, F_PEDS, F_PEDS_MAX) + "  Mobil " + pair(s, F_CARS, F_CARS_MAX) + "  Objek "
                + pair(s, F_OBJECTS, F_OBJECTS_MAX)
                + "\nTrim memori " + num(s, F_TRIMS, "%.0f") + "  GPU/VRAM/suhu: N/A";
    }

    /** The samples kept for the report: the newest REPORT_MAX_SAMPLES, a repeated snapshot (same number) once. */
    static final class History {
        private final List<float[]> samples = new ArrayList<float[]>();

        boolean add(float[] s) {
            if (s == null || s.length < F_COUNT || s[F_SEQUENCE] <= 0)
                return false;
            if (!samples.isEmpty() && samples.get(samples.size() - 1)[F_SEQUENCE] == s[F_SEQUENCE])
                return false;
            samples.add(s.clone());
            if (samples.size() > REPORT_MAX_SAMPLES)
                samples.remove(0);
            return true;
        }

        int size() {
            return samples.size();
        }

        List<float[]> samples() {
            return samples;
        }
    }

    private static final String[] NAMES = {"FPS", "Frame (ms)", "P95 (ms)", "P99 (ms)", "Terburuk (ms)", "RSS (MB)",
            "Streaming (MB)", "Streaming cap (MB)", "Antrean streaming", "CLEO (ms/frame)", "Lua (ms/frame)", "Ped",
            null, "Mobil", null, "Objek", null, "Trim memori"};

    /** The exported report: min / mean / max of each measured value over the samples, N/A where none was valid. */
    static String report(History h, String header) {
        StringBuilder out = new StringBuilder();
        out.append("GTA Extreme Indonesia - laporan performa\n").append(header == null ? "" : header).append('\n');
        out.append(String.format(Locale.ROOT, "%d sampel%n", h.size()));
        out.append(String.format(Locale.ROOT, "%-20s %10s %10s %10s%n", "", "min", "rata-rata", "maks"));
        for (int f = 0; f < NAMES.length; f++) {
            if (NAMES[f] == null)
                continue;
            float min = Float.MAX_VALUE, max = -Float.MAX_VALUE;
            double sum = 0;
            int n = 0;
            for (float[] s : h.samples())
                if (s[f] >= 0) {
                    min = Math.min(min, s[f]);
                    max = Math.max(max, s[f]);
                    sum += s[f];
                    n++;
                }
            if (n == 0)
                out.append(String.format(Locale.ROOT, "%-20s %10s %10s %10s%n", NAMES[f], "N/A", "N/A", "N/A"));
            else
                out.append(String.format(Locale.ROOT, "%-20s %10.2f %10.2f %10.2f%n", NAMES[f], min, sum / n, max));
        }
        out.append("GPU, VRAM, suhu: N/A (tidak diukur)\n");
        return out.toString();
    }
}
