// PRODUCTION: RadarShapeSetting.java LauncherSettings.java HudLayoutManager.java RadarScale.java HudBackupStore.java
package mu.alma.gtasa.port;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * v1.1.0 (56) P08: BENTUK MINIMAP in the launcher (RadarShapeSetting).
 * REG-260: per installation; a broken value is OTOMATIS; switching installation follows the active one.
 * REG-261: the one-time migration of v55's global Rectangular radar: idempotent, keeps an explicit off, never gives a
 *          later installation the old global, touches nothing of the HUD layout / shortcuts / backup.
 * REG-262: launcher.conf lines, the game's note (user/radar_shape.txt) and the preview / status of OTOMATIS.
 * REG-263: the wiring: GateActivity (where the switch was), main.c, the HUD editor's preview, the radar's box.
 */
public final class RadarShapeSettingTest {

    private static String javaSrc() {
        return System.getProperty("gtaind.javasrc", "port/android/app/src/main/java");
    }

    private static String read(String path) {
        try {
            return new String(Files.readAllBytes(Paths.get(path)), StandardCharsets.UTF_8).replace("\r", "");
        } catch (IOException e) {
            return "";
        }
    }

    private static String between(String text, String from, String to) {
        int a = text.indexOf(from);
        if (a < 0)
            return "";
        int b = text.indexOf(to, a + from.length());
        return b < 0 ? "" : text.substring(a, b);
    }

    /** A prefs file: the writes applied as SharedPreferences.Editor would. */
    private static void apply(Map<String, Object> prefs, Map<String, Object> writes) {
        prefs.putAll(writes);
    }

    private static void perInstallation() {
        Check.begin("per installation, broken values, switching", "REG-260");
        Map<String, Object> prefs = new HashMap<String, Object>();
        Check.eq(RadarShapeSetting.configured(prefs, "ei"), RadarShapeSetting.AUTO, "nothing saved: OTOMATIS");
        prefs.put(RadarShapeSetting.key("ei"), "square");
        prefs.put(RadarShapeSetting.key("clean"), "ROUND");
        Check.eq(RadarShapeSetting.configured(prefs, "ei"), RadarShapeSetting.SQUARE, "EI: its own");
        Check.eq(RadarShapeSetting.configured(prefs, "clean"), RadarShapeSetting.ROUND, "clean: its own, any case");
        Check.eq(RadarShapeSetting.configured(prefs, "other"), RadarShapeSetting.AUTO, "a third: OTOMATIS");
        prefs.put(RadarShapeSetting.key("broken"), "kotak!!");
        Check.eq(RadarShapeSetting.configured(prefs, "broken"), RadarShapeSetting.AUTO, "a broken value: OTOMATIS");
        prefs.put(RadarShapeSetting.key("wrongtype"), Integer.valueOf(1));
        Check.eq(RadarShapeSetting.configured(prefs, "wrongtype"), RadarShapeSetting.AUTO, "a wrong type: OTOMATIS");
        Check.eq(RadarShapeSetting.configured(null, "ei"), RadarShapeSetting.AUTO, "no prefs");
        Check.eq(RadarShapeSetting.key(""), "radar_shape.default", "no library entry");
        Check.eq(RadarShapeSetting.key(null), "radar_shape.default", "null id");
        Check.that(!RadarShapeSetting.key("a").equals(RadarShapeSetting.key("b")), "keys apart");
        // switching: the active one's, the other untouched
        String active = "ei";
        Check.eq(RadarShapeSetting.configured(prefs, active), RadarShapeSetting.SQUARE, "active EI");
        active = "clean";
        Check.eq(RadarShapeSetting.configured(prefs, active), RadarShapeSetting.ROUND, "switched to clean");
        Check.eq(prefs.get(RadarShapeSetting.key("ei")), "square", "EI's kept");
        Check.eq(RadarShapeSetting.normalize(" Auto "), RadarShapeSetting.AUTO, "trimmed");
        Check.eq(RadarShapeSetting.normalize(null), RadarShapeSetting.AUTO, "null");
        Check.eq(RadarShapeSetting.label("square"), "KOTAK (RECTANGULAR)", "label");
        Check.eq(RadarShapeSetting.label("x"), "OTOMATIS", "label of a broken value");
    }

    private static Map<String, Object> v55Prefs(Boolean radarRect) {
        Map<String, Object> prefs = new HashMap<String, Object>();
        if (radarRect != null)
            prefs.put(LauncherSettings.KEY_RADAR_RECT, radarRect);
        prefs.put("layout.gta_mobile.v2.0", "cross:0.8:0.7:1");
        prefs.put("layout.classic_ps", "l1:0.1:0.2:1");
        prefs.put(LauncherSettings.KEY_PLACE_CHEAT, "0.1,0.2");
        prefs.put(HudBackupStore.KEY_RADAR_SCALE, Integer.valueOf(150));
        return prefs;
    }

    private static void migration() {
        Check.begin("the migration from v55's global switch", "REG-261");
        List<String> ids = Arrays.asList("ei", "clean");
        // an explicit off: each installation known then keeps it, as BULAT
        Map<String, Object> off = v55Prefs(Boolean.FALSE);
        Map<String, Object> before = new HashMap<String, Object>(off);
        Map<String, Object> writes = RadarShapeSetting.migrate(off, ids);
        Check.eq(writes.get(RadarShapeSetting.key("ei")), RadarShapeSetting.ROUND, "off -> ei round");
        Check.eq(writes.get(RadarShapeSetting.key("clean")), RadarShapeSetting.ROUND, "off -> clean round");
        Check.eq(writes.get(RadarShapeSetting.KEY_MIGRATED), Boolean.TRUE, "marked");
        for (String k : writes.keySet())
            Check.that(k.startsWith(RadarShapeSetting.KEY_PREFIX) || k.equals(RadarShapeSetting.KEY_MIGRATED),
                    "writes only its own keys: " + k);
        apply(off, writes);
        for (Map.Entry<String, Object> e : before.entrySet())
            Check.eq(off.get(e.getKey()), e.getValue(), "kept: " + e.getKey());  // layout, shortcuts, radar size
        Check.eq(RadarShapeSetting.migrate(off, ids).size(), 0, "idempotent: nothing the second time");
        Check.eq(RadarShapeSetting.configured(off, "new-later"), RadarShapeSetting.AUTO,
                "an installation added later: OTOMATIS, not the old global");
        // the default (true) or never saved: OTOMATIS everywhere (EI still square by its hud.txd)
        for (Boolean legacy : new Boolean[]{Boolean.TRUE, null}) {
            Map<String, Object> on = v55Prefs(legacy);
            Map<String, Object> w = RadarShapeSetting.migrate(on, ids);
            Check.eq(w.size(), 1, "only the mark (legacy " + legacy + ")");
            apply(on, w);
            Check.eq(RadarShapeSetting.configured(on, "clean"), RadarShapeSetting.AUTO, "clean: OTOMATIS");
            Check.eq(RadarShapeSetting.configured(on, "ei"), RadarShapeSetting.AUTO, "ei: OTOMATIS");
        }
        // an installation that already has its own value keeps it
        Map<String, Object> mixed = v55Prefs(Boolean.FALSE);
        mixed.put(RadarShapeSetting.key("ei"), RadarShapeSetting.SQUARE);
        Map<String, Object> w = RadarShapeSetting.migrate(mixed, ids);
        Check.that(!w.containsKey(RadarShapeSetting.key("ei")), "an explicit per-installation value is not replaced");
        Check.eq(w.get(RadarShapeSetting.key("clean")), RadarShapeSetting.ROUND, "the other still migrated");
        // back to OTOMATIS after the migration: a choice like the others, never undone by it
        apply(mixed, w);
        mixed.put(RadarShapeSetting.key("clean"), RadarShapeSetting.AUTO);
        Check.eq(RadarShapeSetting.migrate(mixed, ids).size(), 0, "the migration never runs again");
        Check.eq(RadarShapeSetting.configured(mixed, "clean"), RadarShapeSetting.AUTO, "back to OTOMATIS stays");
        // no library yet: the folder field's game
        Map<String, Object> none = v55Prefs(Boolean.FALSE);
        Map<String, Object> nw = RadarShapeSetting.migrate(none, new ArrayList<String>(Arrays.asList("")));
        Check.eq(nw.get(RadarShapeSetting.key("")), RadarShapeSetting.ROUND, "default entry");
        Check.that(RadarShapeSetting.migrate(null, ids).containsKey(RadarShapeSetting.KEY_MIGRATED), "null prefs");
        // the backup never carries it (hud_layout.ini's format unchanged)
        Check.that(!HudBackupStore.kept(RadarShapeSetting.key("ei")), "not in hud_layout.ini");
        Check.that(!HudBackupStore.kept(RadarShapeSetting.KEY_MIGRATED), "nor the mark");
    }

    private static void confAndPreview() {
        Check.begin("launcher.conf, the game's note, the preview", "REG-262");
        Check.eq(RadarShapeSetting.confLines("square", "ei"), "radarshape=square\nradarrect=1\ninstall_id=ei\n", "square");
        Check.eq(RadarShapeSetting.confLines("round", "c"), "radarshape=round\nradarrect=0\ninstall_id=c\n", "round");
        Check.eq(RadarShapeSetting.confLines("zz", null), "radarshape=auto\nradarrect=0\ninstall_id=\n", "broken: auto");
        Check.eq(RadarShapeSetting.confLines("auto", "a\nb=c"), "radarshape=auto\nradarrect=0\ninstall_id=a_b_c\n",
                "an id never breaks the file");
        Check.that(RadarShapeSetting.legacyRect("auto") && RadarShapeSetting.legacyRect("square")
                && !RadarShapeSetting.legacyRect("round"), "the old switch for an older launcher");
        Map<String, String> ei = RadarShapeSetting.parseCache(
                "configured=auto\nresolved=square\ndisc=square\nborder=texture\nasi=1\nreason=radardisc hud.txd kotak\n");
        Check.that(ei != null, "the note parses");
        Check.eq(RadarShapeSetting.parseCache("resolved=oval\n"), null, "a broken note: none");
        Check.eq(RadarShapeSetting.parseCache(null), null, "no note");
        Check.eq(RadarShapeSetting.preview("auto", ei, false), "square", "OTOMATIS: the game's answer");
        Check.eq(RadarShapeSetting.preview("round", ei, true), "round", "chosen wins");
        Check.eq(RadarShapeSetting.preview("auto", null, true), "square", "no note: radarrect.asi guess");
        Check.eq(RadarShapeSetting.preview("auto", null, false), "round", "no note, no asi: round");
        Map<String, String> chosen = RadarShapeSetting.parseCache("configured=square\nresolved=square\nreason=dipilih\n");
        Check.eq(RadarShapeSetting.preview("auto", chosen, false), "round",
                "a note made under KOTAK is not OTOMATIS's answer (back to AUTO on a clean game)");
        Check.that(RadarShapeSetting.status("auto", ei, false).startsWith("Terdeteksi: KOTAK (radardisc hud.txd kotak)"),
                "status: detected");
        Check.that(RadarShapeSetting.status("auto", null, false).startsWith("Perkiraan: BULAT"), "status: a guess");
        Check.that(RadarShapeSetting.status("square", null, false).contains("Berlaku saat game dibuka lagi"),
                "status: the restart notice");
        // the native side writes the note with the same keys
        String mods = read("port/linux/platform/gtaind_mods.cpp");
        Check.that(mods.contains("\"configured=%s\\nresolved=%s\\ndisc=%s\\nborder=%s\\nasi=%d\\nreason=%s\\n\""),
                "gtaind_mods.cpp writes configured / resolved / reason");
        Check.that(mods.contains("ResolvePath(\"user/radar_shape.txt\")"), "into user/ (RadarShapeSetting.CACHE_FILE)");
        Check.eq(RadarShapeSetting.CACHE_FILE, "radar_shape.txt", "the file name");
    }

    private static void wiring() {
        Check.begin("wiring", "REG-263");
        String gate = read(javaSrc() + "/mu/alma/gtasa/port/GateActivity.java");
        Check.that(!gate.isEmpty(), "GateActivity read");
        Check.that(!gate.contains("radarRectSwitch"), "the old switch is gone");
        String engine = between(gate, "ui.cardTitle(engine, \"NATIVE ENGINE MODS\"", "addCard(pane, engine);");
        Check.that(engine.contains("engine.addView(ui.caps(\"BENTUK MINIMAP\""), "in the same card as the old switch");
        Check.that(engine.contains("radarShapeChips.add(\"OTOMATIS\"") && engine.contains("radarShapeChips.add(\"BULAT\"")
                && engine.contains("radarShapeChips.add(\"KOTAK\""), "three choices");
        Check.that(gate.contains(".putString(RadarShapeSetting.key(activeInstallationId()), selectedRadarShape())"),
                "saved per installation");
        Check.that(gate.contains(".putBoolean(LauncherSettings.KEY_RADAR_RECT, RadarShapeSetting.legacyRect(selectedRadarShape()))"),
                "the legacy key kept");
        Check.that(gate.contains("out.append(RadarShapeSetting.confLines(selectedRadarShape(), activeInstallationId()));"),
                "launcher.conf");
        Check.that(between(gate, "private void restoreDefaults()", "\n    }\n")
                .contains("radarShapeChips.selectValue(RadarShapeSetting.AUTO);"), "defaults: OTOMATIS");
        Check.that(between(gate, "private void activateInstallation(", "\n    }\n").contains("loadRadarShape();"),
                "switching installation reloads its shape");
        Check.that(gate.contains("migrateRadarShape();\n        GameInstallationRegistry.Installation activeAtStart"),
                "migrated at start, after the library loads");
        Check.that(gate.contains(".append(kbModeChips.value()).append('|').append(radarShapeChips.value());"),
                "a change is unsaved (isDirty)");
        Check.that(gate.contains(".putExtra(\"radar_shape\", RadarShapeSetting.preview("), "the editor's preview");
        String main = read("port/android/app/src/main/cpp/main.c");
        Check.that(main.contains("setenv(\"GTASA_PORT_RADARSHAPE\", value, 1);"), "main.c radarshape");
        Check.that(main.contains("setenv(\"GTASA_PORT_INSTALL_ID\", value, 1);"), "main.c install_id");
        Check.that(main.contains("setenv(\"GTASA_PORT_RADARRECT\", value, 1);"), "main.c radarrect kept");
        String editor = read(javaSrc() + "/mu/alma/gtasa/port/HudEditorActivity.java");
        Check.that(editor.contains("radarShape = RadarShapeSetting.normalize(getIntent().getStringExtra(\"radar_shape\"));"),
                "editor reads the shape");
        Check.that(editor.contains("if (RadarShapeSetting.SQUARE.equals(radarShape))\n"
                + "                canvas.drawRect(box[0],box[1],box[2],box[3],paint);\n            else\n"
                + "                canvas.drawOval(box[0],box[1],box[2],box[3],paint);"), "editor draws the shape it got");
        Check.that(editor.contains("float[] box = radarBox(androidHud, w, h);"), "at the radar's own box");
        // the radar's box: inside its zone, as wide as tall (no oval), on every screen and size
        int[][] screens = {{1280, 720}, {1366, 768}, {1600, 720}, {1920, 1080}, {2160, 1080}, {2340, 1080},
                {2400, 1080}, {2560, 1080}, {2560, 1440}, {2048, 1536}, {1920, 1200}};
        float[] scales = {0.70f, 1.00f, 1.35f, 1.85f};
        int boxes = 0;
        for (int[] s : screens)
            for (float k : scales)
                for (boolean android : new boolean[]{false, true}) {
                    HudLayoutManager.setRadarScale(k);
                    float w = s[0], h = s[1];
                    float[] box = HudLayoutManager.radarBox(android, w, h);
                    float[] zone = HudLayoutManager.radarRect(android, w, h);
                    Check.that(Math.abs((box[2] - box[0]) - (box[3] - box[1])) < 0.01f, "square box " + w + "x" + h);
                    Check.that(box[0] >= zone[0] * w - 0.01f && box[2] <= zone[2] * w + 0.01f
                            && box[1] >= zone[1] * h - 0.01f && box[3] <= zone[3] * h + 0.01f,
                            "inside the reserved zone " + w + "x" + h + " " + k + (android ? " android" : " pc"));
                    boxes++;
                }
        HudLayoutManager.setRadarScale(HudLayoutManager.RADAR_SCALE);
        Check.eq(boxes, 88, "every screen, size and style");
        Check.eq(HudLayoutManager.RADAR_WIDTH_PER_HEIGHT, 1f, "circular, as the engine (PortRadarWidthScale)");
    }

    public static void main(String[] args) {
        perInstallation();
        migration();
        confAndPreview();
        wiring();
        Check.finish("RadarShapeSettingTest");
    }
}
