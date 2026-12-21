// PRODUCTION: LauncherSettings.java
package mu.alma.gtasa.port;

import java.nio.file.Files;
import java.nio.file.Paths;

/**
 * REG-110 AUTO graphics preset (P02): RAM, Android Go, screen pixels and the GPU together; a fresh install only;
 * separate from the experimental adaptive quality, which is off by default.
 */
public final class AutoPresetTest {
    public static void main(String[] args) throws Exception {
        final long MB = 1024L * 1024L;

        Check.begin("GPU classes from GL renderer strings", "REG-110");
        Check.eq(LauncherSettings.gpuClass("OpenGL ES 3.2 v334 O, Qualcomm, Adreno (TM) 640"), LauncherSettings.GPU_MID,
                "Adreno 640 (5033D)");
        Check.eq(LauncherSettings.gpuClass("OpenGL ES 3.2, Qualcomm, Adreno (TM) 610"), LauncherSettings.GPU_WEAK,
                "Adreno 610");
        Check.eq(LauncherSettings.gpuClass("Qualcomm, Adreno (TM) 506"), LauncherSettings.GPU_WEAK, "Adreno 506");
        Check.eq(LauncherSettings.gpuClass("Qualcomm, Adreno (TM) 660"), LauncherSettings.GPU_STRONG, "Adreno 660");
        Check.eq(LauncherSettings.gpuClass("Qualcomm, Adreno (TM) 702"), LauncherSettings.GPU_WEAK, "Adreno 702");
        Check.eq(LauncherSettings.gpuClass("Qualcomm, Adreno (TM) 740"), LauncherSettings.GPU_STRONG, "Adreno 740");
        Check.eq(LauncherSettings.gpuClass("ARM, Mali-G52 MC2"), LauncherSettings.GPU_WEAK, "Mali-G52");
        Check.eq(LauncherSettings.gpuClass("ARM, Mali-G57 MC2"), LauncherSettings.GPU_MID, "Mali-G57");
        Check.eq(LauncherSettings.gpuClass("ARM, Mali-G78 MP20"), LauncherSettings.GPU_STRONG, "Mali-G78");
        Check.eq(LauncherSettings.gpuClass("ARM, Mali-T830"), LauncherSettings.GPU_WEAK, "Mali-T830");
        Check.eq(LauncherSettings.gpuClass("Imagination, PowerVR Rogue GE8320"), LauncherSettings.GPU_WEAK, "GE8320");
        Check.eq(LauncherSettings.gpuClass(null), LauncherSettings.GPU_UNKNOWN, "none");
        Check.eq(LauncherSettings.gpuClass("Something new"), LauncherSettings.GPU_UNKNOWN, "unknown");

        Check.begin("the renderer of the last session in a port.log tail", "REG-110");
        String log = "diagnostics: gta_sa arm64 (64-bit), SDL 2.30.9 (Android), renderer OpenGL: OpenGL ES 3.2, "
                + "Qualcomm, Adreno (TM) 610; Vulkan no loader\n...\n"
                + "diagnostics: gta_sa arm64 (64-bit), SDL 2.30.9 (Android), renderer OpenGL: OpenGL ES 3.2 v334 O, "
                + "Qualcomm, Adreno (TM) 640; Vulkan no loader (dlopen failed), not used\n";
        Check.eq(LauncherSettings.lastRenderer(log), "OpenGL ES 3.2 v334 O, Qualcomm, Adreno (TM) 640", "last");
        Check.eq(LauncherSettings.lastRenderer("nothing here"), null, "absent");
        Check.eq(LauncherSettings.lastRenderer(null), null, "null");
        // the real logs, read-only, when present
        java.io.File real = new java.io.File("C:/Users/Administrator/Downloads/port_5033D_v54.log");
        if (real.isFile()) {
            String text = new String(Files.readAllBytes(real.toPath()), java.nio.charset.StandardCharsets.ISO_8859_1);
            Check.eq(LauncherSettings.gpuClass(LauncherSettings.lastRenderer(text)), LauncherSettings.GPU_MID,
                    "5033D log: Adreno 640");
        }

        Check.begin("AUTO picks: RAM alone never decides TINGGI; Go and weak GPUs get KENTANG", "REG-110");
        String a640 = "Qualcomm, Adreno (TM) 640", a610 = "Qualcomm, Adreno (TM) 610", a740 = "Qualcomm, Adreno (TM) 740";
        Check.eq(LauncherSettings.autoPreset(3794 * MB, true, 1600, 720, a740).preset, LauncherSettings.GFX_POTATO,
                "Android Go");
        Check.eq(LauncherSettings.autoPreset(2900 * MB, false, 1600, 720, a640).preset, LauncherSettings.GFX_POTATO,
                "3 GB");
        Check.eq(LauncherSettings.autoPreset(7800 * MB, false, 2400, 1080, a610).preset, LauncherSettings.GFX_POTATO,
                "weak GPU with much RAM");
        Check.eq(LauncherSettings.autoPreset(3754 * MB, false, 1608, 720, null).preset, LauncherSettings.GFX_POTATO,
                "4 GB, GPU unknown (V2507 before a session)");
        Check.eq(LauncherSettings.autoPreset(6040 * MB, false, 2340, 1080, a640).preset, LauncherSettings.GFX_BALANCED,
                "5033D: Adreno 640, 5.9 GB");
        Check.eq(LauncherSettings.autoPreset(11500 * MB, false, 2400, 1080, null).preset,
                LauncherSettings.GFX_BALANCED, "much RAM, GPU unknown: never TINGGI");
        Check.eq(LauncherSettings.autoPreset(11500 * MB, false, 2400, 1080, a740).preset, LauncherSettings.GFX_HIGH,
                "strong GPU, 12 GB, 2400x1080");
        Check.eq(LauncherSettings.autoPreset(11500 * MB, false, 3200, 1440, a740).preset,
                LauncherSettings.GFX_BALANCED, "strong GPU on a 1440p screen: pixels count");
        Check.eq(LauncherSettings.autoPreset(5000 * MB, false, 2400, 1080, a740).preset, LauncherSettings.GFX_BALANCED,
                "strong GPU, under 5.4 GiB");
        Check.that(!LauncherSettings.autoPreset(6040 * MB, false, 2340, 1080, a640).reason.isEmpty(), "a reason");

        Check.begin("AUTO is the three presets' names (the game's perf_tuning.cpp knows them)", "REG-110");
        for (long ram : new long[]{0, 2000 * MB, 4000 * MB, 6000 * MB, 12000 * MB})
            for (String gpu : new String[]{null, a610, a640, a740})
                for (boolean go : new boolean[]{false, true}) {
                    String p = LauncherSettings.autoPreset(ram, go, 2400, 1080, gpu).preset;
                    Check.that(p.equals(LauncherSettings.GFX_POTATO) || p.equals(LauncherSettings.GFX_BALANCED)
                            || p.equals(LauncherSettings.GFX_HIGH), "named preset " + p);
                }

        Check.begin("launcher wiring: AUTO only for a fresh install, adaptive off and separate", "REG-110,REG-108");
        String gate = new String(Files.readAllBytes(Paths.get(System.getProperty("gtaind.javasrc",
                "port/android/app/src/main/java"), "mu/alma/gtasa/port/GateActivity.java")), "UTF-8")
                .replace("\r\n", "\n");
        Check.that(gate.contains("boolean freshGraphics = !prefs.contains(LauncherSettings.KEY_GFX_PRESET);"),
                "fresh = no preset saved");
        Check.that(gate.contains("gfxAuto = prefs.getBoolean(LauncherSettings.KEY_GFX_AUTO, freshGraphics);"),
                "AUTO defaults to fresh only");
        Check.that(gate.contains("adaptiveSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_ADAPTIVE, false));"),
                "adaptive off by default");
        Check.that(gate.contains("adaptiveSwitch = ui.toggle(false);"), "adaptive switch starts off");
        Check.that(gate.contains("out.append(\"adaptive_quality=\")"), "adaptive in launcher.conf");
        Check.that(gate.contains("out.append(\"gfx_preset=\").append(presetOfCurrent())"),
                "launcher.conf keeps a named preset, never \"auto\"");
        Check.that(!gate.contains("gfxAuto = true;"), "AUTO is never forced on outside a fresh install or the chip");

        Check.finish("AutoPresetTest");
    }
}
