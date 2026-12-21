// PRODUCTION: FloatingShortcut.java KeyboardModes.java ShortcutPlacement.java HudBackupStore.java LauncherSettings.java
package mu.alma.gtasa.port;

import java.io.File;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.TreeMap;

/**
 * P03 (REG-111..REG-114): RINGKAS removed (two layouts), the one-field shortcut dialog (parseAuto), no cap on
 * floating shortcuts (every count saved, restored and backed up whole), smart placement, no silent truncation.
 */
public final class ShortcutsKeyboardTest {
    static final String SRC = System.getProperty("gtaind.javasrc", "port/android/app/src/main/java")
            + "/mu/alma/gtasa/port/";

    static String source(String name) throws Exception {
        return new String(Files.readAllBytes(Paths.get(SRC + name)), "UTF-8").replace("\r\n", "\n");
    }

    static List<FloatingShortcut> many(int n) {
        List<FloatingShortcut> out = new ArrayList<FloatingShortcut>();
        for (int i = 0; i < n; i++) {
            int kind = i % 3;
            int[] keys = kind == FloatingShortcut.SEQUENCE ? new int[]{'S', 'T', 'M'}
                    : kind == FloatingShortcut.COMBO ? new int[]{0x10, 'A' + (i % 26)} : new int[]{'A' + (i % 26)};
            out.add(new FloatingShortcut(kind, keys, "S" + i, (i % 10) / 10f, (i / 10 % 10) / 10f));
        }
        return out;
    }

    static boolean sameList(List<FloatingShortcut> a, List<FloatingShortcut> b) {
        if (a.size() != b.size())
            return false;
        for (int i = 0; i < a.size(); i++)
            if (!a.get(i).serialize().equals(b.get(i).serialize()))
                return false;
        return true;
    }

    public static void main(String[] args) throws Exception {
        // ---- keyboard modes -------------------------------------------------------------------------------------
        Check.begin("1-4 normalize: compact, qwerty, ext, null/empty/invalid", "REG-111");
        Check.eq(KeyboardModes.normalize("compact"), "qwerty", "compact -> qwerty");
        Check.eq(KeyboardModes.normalize("qwerty"), "qwerty", "qwerty");
        Check.eq(KeyboardModes.normalize("ext"), "ext", "ext");
        Check.eq(KeyboardModes.normalize(null), "qwerty", "null");
        Check.eq(KeyboardModes.normalize(""), "qwerty", "empty");
        Check.eq(KeyboardModes.normalize("RINGKAS"), "qwerty", "invalid");
        Check.eq(KeyboardModes.normalize(KeyboardModes.normalize("compact")), "qwerty", "idempotent");
        Check.that(KeyboardModes.needsRewrite("compact"), "compact is written back");
        Check.that(KeyboardModes.needsRewrite("garbage"), "garbage is written back");
        Check.that(!KeyboardModes.needsRewrite("qwerty") && !KeyboardModes.needsRewrite("ext"), "normal ones are not");
        Check.that(!KeyboardModes.needsRewrite(null), "nothing saved: nothing written");

        Check.begin("5-6 two layouts only, no RINGKAS label in the launcher or the game", "REG-111");
        String gate = source("GateActivity.java"), inGame = source("InGameSettingsDialog.java"),
                toolbar = source("ModToolbar.java"), game = source("GameActivity.java"),
                touch = source("TouchControlsView.java"), overlay = source("FloatingShortcutOverlay.java");
        for (String[] f : new String[][]{{"GateActivity", gate}, {"InGameSettingsDialog", inGame},
                {"ModToolbar", toolbar}, {"GameActivity", game}, {"TouchControlsView", touch}}) {
            Check.that(!f[1].contains("\"RINGKAS\""), f[0] + ": no RINGKAS label");
            Check.that(!f[1].contains("KB_COMPACT"), f[0] + ": no KB_COMPACT");
        }
        Check.that(gate.contains("kbModeChips.add(\"QWERTY\"") && gate.contains("kbModeChips.add(\"NUM/FN\""),
                "launcher: QWERTY and NUM/FN");
        Check.that(inGame.contains("new String[]{\"QWERTY\", \"NUM/FN\"}"), "in game: QWERTY and NUM/FN");
        Check.that(gate.contains("KeyboardModes.needsRewrite(savedKbMode)"), "the launcher writes a RINGKAS back once");
        Check.that(toolbar.contains("private String kbMode = KB_QWERTY;"), "35 the panel starts on QWERTY");
        Check.that(!toolbar.contains("buildDyom("), "RINGKAS's layout is gone");
        Check.that(toolbar.contains("Button qwerty = new Button(\"QWERTY\", KB_MODE);")
                && toolbar.contains("Button ext = new Button(\"NUM/FN\", KB_MODE);"), "two header tabs");

        Check.begin("7-8 Y/N for DYOM's menu, sticky, TAHAN, PIN, reset and close kept", "REG-111,REG-033");
        Check.that(toolbar.contains("Button key = c == 'Y' ? padKey(\"Y\", ModControls.DPAD_RIGHT, 'Y')"),
                "QWERTY's Y answers DYOM through the D-pad");
        Check.that(toolbar.contains(": c == 'N' ? padKey(\"N\", ModControls.DPAD_LEFT, 'N')"), "and N");
        Check.that(toolbar.contains("return dyomTyping && mode == DYOM && !typingBadge.isEmpty();"),
                "KETIK DYOM badge on both layouts");
        for (String b : new String[]{"sticky(\"TAB\"", "new Button(\"TAHAN\", HOLD)", "new Button(\"+ PIN\", PIN)",
                "new Button(\"\\u21BA\", RESET)", "new Button(\"\\u00D7\", CLOSE)", "new Button(\"KB\", KEYBOARD)"})
            Check.that(toolbar.contains(b), "kept: " + b);

        // ---- parseAuto ------------------------------------------------------------------------------------------
        Check.begin("24-30 one field: the kind from the text", "REG-112");
        Object[][] cases = {
                {"STM", FloatingShortcut.SEQUENCE, 3}, {"NEONON", FloatingShortcut.SEQUENCE, 6},
                {"hesoyam", FloatingShortcut.SEQUENCE, 7}, {"Z", FloatingShortcut.SINGLE, 1},
                {"5", FloatingShortcut.SINGLE, 1}, {"NUM5", FloatingShortcut.SINGLE, 1},
                {"NUM+", FloatingShortcut.SINGLE, 1}, {"F4", FloatingShortcut.SINGLE, 1},
                {"shift", FloatingShortcut.SINGLE, 1}, {"SHIFT+F", FloatingShortcut.COMBO, 2},
                {"S+T+M", FloatingShortcut.COMBO, 3}, {"Z + 1", FloatingShortcut.COMBO, 2},
                {"CTRL+P", FloatingShortcut.COMBO, 2}, {"Y+N", FloatingShortcut.COMBO, 2},
                {"F4 F5", FloatingShortcut.SEQUENCE, 2}, {"S T M", FloatingShortcut.SEQUENCE, 3}};
        for (Object[] c : cases) {
            FloatingShortcut.Result r = FloatingShortcut.parseAuto((String) c[0], "", 0.6f, 0.4f);
            Check.that(r.shortcut != null, c[0] + " parses (" + r.error + ")");
            if (r.shortcut != null) {
                Check.eq(r.shortcut.type, c[1], c[0] + " kind");
                Check.eq(r.shortcut.keys.length, c[2], c[0] + " keys");
            }
        }
        FloatingShortcut neon = FloatingShortcut.parseAuto("NEONON", "", 0f, 0f).shortcut;
        Check.that(java.util.Arrays.equals(neon.keys, new int[]{'N', 'E', 'O', 'N', 'O', 'N'}),
                "NEONON: every letter once, the repeated N and O included");
        Check.eq(FloatingShortcut.parseAuto("STM", "Kebal", 0f, 0f).shortcut.label, "Kebal", "a label is kept");
        Check.that(FloatingShortcut.parseAuto("", "", 0f, 0f).shortcut == null, "empty: an error");
        Check.that(FloatingShortcut.parseAuto("SHIFT+FOO", "", 0f, 0f).shortcut == null, "unknown key: an error");
        Check.that(FloatingShortcut.parseAuto("Z+Z", "", 0f, 0f).shortcut == null, "a combo key twice: an error");
        Check.that(FloatingShortcut.parseAuto("A+B+C+D+E+F+G+H+I", "", 0f, 0f).shortcut == null, "combo past 8");
        Check.that(FloatingShortcut.parseAuto("ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFG", "", 0f, 0f).shortcut == null,
                "sequence past 32");

        // ---- no cap ---------------------------------------------------------------------------------------------
        Check.begin("9-14 16, 17, 32, 64, 100 and 256 shortcuts round trip whole", "REG-113");
        for (int n : new int[]{16, 17, 32, 64, 100, 256}) {
            List<FloatingShortcut> list = many(n);
            String text = FloatingShortcut.encodeList(list);
            List<FloatingShortcut> back = FloatingShortcut.decodeList(text);
            Check.eq(back.size(), n, n + " decoded");
            Check.that(sameList(list, back), n + " identical");
            Check.eq(FloatingShortcut.brokenLines(text), 0, n + " none broken");
        }

        Check.begin("15 the backup file keeps more than 16 (write, read, restore)", "REG-113,REG-049");
        File dir = Files.createTempDirectory("gtaind_p03").toFile();
        try {
            File file = new File(dir, "hud_layout.ini");
            List<FloatingShortcut> list = many(100);
            Map<String, String> values = new TreeMap<String, String>();
            values.put(HudBackupStore.KEY_FLOATING, FloatingShortcut.encodeList(list));
            Check.that(HudBackupStore.write(file, values), "written");
            List<FloatingShortcut> back = FloatingShortcut.decodeList(HudBackupStore.read(file)
                    .get(HudBackupStore.KEY_FLOATING));
            Check.that(sameList(list, back), "100 back from the file");

            Check.begin("32 past the size limit: nothing written, the old backup whole", "REG-113");
            Map<String, String> huge = new TreeMap<String, String>();
            StringBuilder big = new StringBuilder();
            while (big.length() < (1 << 20) + 10)
                big.append("0|0.5000|0.5000|XXXXXXXXXX|83,84,77\n");
            huge.put(HudBackupStore.KEY_FLOATING, big.toString());
            long before = file.length();
            Check.that(!HudBackupStore.write(file, huge), "refused");
            Check.eq(file.length(), before, "old file unchanged");
            Check.that(!new File(dir, "hud_layout.ini.tmp").exists(), "no temporary left");
            Check.that(sameList(list, FloatingShortcut.decodeList(HudBackupStore.read(file)
                    .get(HudBackupStore.KEY_FLOATING))), "old shortcuts still read");
            for (File f : dir.listFiles())
                Check.that(f.delete(), "cleanup " + f.getName());
        } finally {
            Check.that(dir.delete(), "temp folder removed");
        }

        Check.begin("16-18 delete at the start, middle and end, then add again", "REG-113");
        List<FloatingShortcut> list = many(20);
        list.remove(0);
        list.remove(9);
        list.remove(list.size() - 1);
        list.add(FloatingShortcut.parseAuto("NEONON", "", 0.6f, 0.4f).shortcut);
        list.add(FloatingShortcut.parseAuto("CTRL+P", "", 0.6f, 0.4f).shortcut);
        List<FloatingShortcut> back = FloatingShortcut.decodeList(FloatingShortcut.encodeList(list));
        Check.eq(back.size(), 19, "19 after 3 removed and 2 added");
        Check.that(sameList(list, back), "order kept");

        Check.begin("22-23 broken lines skipped and counted; v54 data keeps its saved kinds", "REG-113,REG-070");
        String v54 = "0|0.6000|0.4000|STM|83,84,77\n1|0.6600|0.4000|Z+1|90,49\n2|0.7200|0.4000|X|88\n"
                + "garbage\n9|0.1|0.1|bad|65\n0|0.5|0.5||\n";
        List<FloatingShortcut> old = FloatingShortcut.decodeList(v54);
        Check.eq(old.size(), 3, "three good ones");
        Check.eq(FloatingShortcut.brokenLines(v54), 3, "three broken ones reported");
        Check.eq(old.get(0).type, FloatingShortcut.SEQUENCE, "STM stays a sequence");
        Check.eq(old.get(1).type, FloatingShortcut.COMBO, "Z+1 stays a combo");
        Check.eq(old.get(2).type, FloatingShortcut.SINGLE, "X stays single");
        String saved = "0|0.6000|0.4000|S+T+M|83,84,77";  // a sequence saved with a '+' label: not re-read as a combo
        Check.eq(FloatingShortcut.decodeList(saved).get(0).type, FloatingShortcut.SEQUENCE, "saved kind wins");

        // ---- placement ------------------------------------------------------------------------------------------
        Check.begin("19-20, 33 placement: free spot first, least overlap when full, inside the safe area", "REG-114");
        for (int[] s : new int[][]{{1920, 1080}, {2400, 1080}, {1600, 720}, {1280, 720}}) {
            float w = s[0], h = s[1], bw = h * 0.078f * 2.2f, bh = h * 0.078f, inset = w * 0.0417f;
            List<float[]> taken = new ArrayList<float[]>();
            List<float[]> obstacles = new ArrayList<float[]>();
            obstacles.add(new float[]{0,0,w*.30f,h*.29f});
            for(int pin=0;pin<4;pin++) {
                float[] c=ShortcutPlacement.rail(obstacles,bw,bh,w,h,inset,0);
                float[] box={c[0]-bw/2,c[1]-bh/2,c[0]+bw/2,c[1]+bh/2};
                Check.that(ShortcutPlacement.overlap(obstacles,box[0],box[1],box[2],box[3])==0,
                        "new shortcut avoids radar and other pins");
                obstacles.add(box);
            }
            float[] first = ShortcutPlacement.place(taken, bw, bh, w, h, inset, 0f);
            Check.that(Math.abs(first[0] - w * 0.6f) < 1f && Math.abs(first[1] - h * 0.4f) < 1f,
                    s[0] + "x" + s[1] + ": the first at 60%/40%");
            int overlapping = 0;
            for (int i = 0; i < 300; i++) {
                float[] c = ShortcutPlacement.place(taken, bw, bh, w, h, inset, 0f);
                float[] r = {c[0] - bw / 2, c[1] - bh / 2, c[0] + bw / 2, c[1] + bh / 2};
                Check.that(r[0] >= inset - 0.5f && r[2] <= w + 0.5f && r[1] >= -0.5f && r[3] <= h + 0.5f,
                        "inside the safe area (" + i + ")");
                if (ShortcutPlacement.overlap(taken, r[0], r[1], r[2], r[3]) > 0f)
                    overlapping++;
                float[] before = taken.isEmpty() ? null : taken.get(0).clone();
                taken.add(r);
                if (before != null)
                    Check.that(java.util.Arrays.equals(before, taken.get(0)), "the others never move");
            }
            // the grid's cells, anchored at the start point as ShortcutPlacement's is
            float minX = inset + bw / 2, maxX = w - bw / 2, minY = bh / 2, maxY = h - bh / 2;
            float sx = w * 0.6f, sy = h * 0.4f, stepX = bw * 1.08f, stepY = bh * 1.15f;
            int cells = ((int) Math.floor((sx - minX) / stepX) + (int) Math.floor((maxX - sx) / stepX) + 1)
                    * ((int) Math.floor((sy - minY) / stepY) + (int) Math.floor((maxY - sy) / stepY) + 1);
            Check.that(overlapping == Math.max(0, 300 - cells), s[0] + "x" + s[1]
                    + ": no overlap while a free spot is left (" + overlapping + " of 300, " + cells + " cells)");
            float[] crowded = ShortcutPlacement.place(taken, bw, bh, w, h, inset, 0f);
            Check.that(crowded != null, "never refused when full");
        }

        // ---- sources: no cap, no silent cut, release on cancel ----------------------------------------------------
        Check.begin("21, 31 no cap anywhere; ACTION_CANCEL and pause release the shortcuts", "REG-113,REG-046");
        for (String[] f : new String[][]{{"FloatingShortcut", source("FloatingShortcut.java")},
                {"FloatingShortcutOverlay", overlay}, {"TouchControlsView", touch}, {"GameActivity", game}}) {
            Check.that(!f[1].contains("MAX_SHORTCUTS"), f[0] + ": no MAX_SHORTCUTS");
            Check.that(!f[1].contains("floatingFull"), f[0] + ": no floatingFull");
            Check.that(!f[1].contains("Maksimal 16") && !f[1].contains("shortcut melayang\");\n            return;"),
                    f[0] + ": no 'Maksimal' refusal");
        }
        Check.that(overlay.contains("        shortcuts.addAll(list);  // v1.1.0 (55): every one (no cap)"),
                "the overlay loads every one");
        Check.that(!overlay.contains("boolean full()"), "no full() left");
        Check.that(touch.contains("case MotionEvent.ACTION_CANCEL:\n            case MotionEvent.ACTION_OUTSIDE:\n"
                + "                releaseAll();"), "ACTION_CANCEL releases everything");
        Check.that(touch.contains("floating.releaseAll();"), "releaseAll reaches the shortcuts");
        Check.that(game.contains("FloatingShortcut.parseAuto(keys.getText().toString()"), "the dialog uses parseAuto");
        Check.that(game.contains("box.input(\"Contoh: STM, Z, LMB, RMB+X, SHIFT+F\""), "the one field's hint");
        for (String token : new String[]{"STM", "Z", "LMB", "RMB+X", "SHIFT+F", "NEONON"})
            Check.that(FloatingShortcut.parseAuto(token, "", 0.5f, 0.5f).shortcut != null, "hint works " + token);
        Check.that(!game.contains("\"Kode / Urutan\"") && !game.contains("\"Combo Bersamaan\""), "no kind chips");

        Check.begin("MUSIC & LOG removed; KIRIM LOG stays in ABOUT, the user's music untouched", "REG-115");
        Check.that(!gate.contains("\"MUSIC & LOG\""), "no MUSIC & LOG card");
        Check.that(!gate.contains("addMusic(") && !gate.contains("REQUEST_ADD_MUSIC") && !gate.contains("copyMusic("),
                "its helpers are gone");
        Check.that(gate.contains("report.setOnClickListener(v -> sendLog());"), "ABOUT still sends the log");
        Check.that(gate.contains("this::copyLog"), "COPY LOG stays the send's fallback");
        Check.that(!gate.contains("User Tracks\").delete") && !gate.contains("musicFolder().delete"),
                "nothing deletes User Tracks");

        Check.finish("ShortcutsKeyboardTest");
    }
}
