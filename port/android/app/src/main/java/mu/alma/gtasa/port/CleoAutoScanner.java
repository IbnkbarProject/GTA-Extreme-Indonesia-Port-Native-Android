package mu.alma.gtasa.port;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collection;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;

/**
 * v1.0.0: finds the keys, pad combos and cheat words a CLEO script (.cs) tests, by reading its compiled code, so a
 * script the player added shows up in the CLEO menu's AUTO tab without a line in controls_cleo.ini. Pure Java (no
 * Android classes): the host tests run it on the v7.1 folder's own scripts.
 *
 * It is a pattern scan, not a disassembler. It looks for the three conditions GTA SA's scripts test input with:
 * <ul>
 * <li>0AB0 KEY_PRESSED vk (an integer: type 0x04 int8, 0x05 int16 or 0x01 int32), vk 0x01..0xFE;</li>
 * <li>00E1 IS_BUTTON_PRESSED pad button (both int8), button 4..19 (0..3 are the sticks, not buttons);</li>
 * <li>0ADC TEST_CHEAT "WORD" (type 0x0E length-prefixed, or 0x09 an 8-byte string).</li>
 * </ul>
 * 00D6 IF with "and" of 2 or 3 conditions (operand 1 or 2) followed straight away by as many 0AB0 (or 00E1) is
 * one combo (TAB+K). Negated conditions (the opcode's top bit) are not a press and are skipped.
 *
 * The scan stops where Sanny Builder's footer starts: the last "__SBFTR" block, or the "VAR\0" table of variable
 * names a decompiled-and-rebuilt script carries after its code.
 *
 * v1.0.0 (v41): only what switches a script on. A script's own controls are left out: a single key of NOISE_KEYS (the
 * mouse buttons, Backspace, Enter, Shift, Ctrl, Alt, Esc, Space, the arrows, W A S D and F), a combo of those keys
 * alone, and any single pad button (a script tests Cross or L1 for what it does once on; only a pad combo such as
 * pad:L1+L2 switches one on). Of the rest, by priority: its cheat words if it has any, else its combos, else its
 * single keys if there are one or two (more is a script that reads keys as controls: no row). At most
 * MAX_ROWS_PER_SCRIPT rows.
 */
final class CleoAutoScanner {

    /** Scripts that never get rows: the Madara jump has its own switch; the others only set memory or blood. */
    static final Set<String> SKIPPED = new HashSet<String>(Arrays.asList(
            "salto.cs", "memory512.cs", "darah panjang.cs"));

    /** The largest script read (a .cs larger than this is not one the scanner can make sense of). */
    static final int MAX_SCRIPT_BYTES = 2 * 1024 * 1024;

    /** v1.0.0 (v41): most rows one script adds: its switches, not every key it reads (was 16). */
    static final int MAX_ROWS_PER_SCRIPT = 3;

    /** v1.0.0 (v41): more single keys than this is a script reading its controls, not a shortcut: no row. */
    static final int MAX_SINGLE_KEYS = 2;

    /** Findings kept of each kind while scanning (a guard against a huge script; the choice needs only a few). */
    private static final int MAX_FOUND = 64;

    /**
     * v1.0.0 (v41): keys a script reads as its own controls, never as its switch: LMB, RMB, MMB, Backspace, Enter,
     * Shift, Ctrl, Alt (and their left / right keys), Esc, Space, the arrows, W, A, S, D and F (enter a vehicle).
     */
    static boolean noiseKey(int vk) {
        switch (vk) {
            case 0x01: case 0x02: case 0x04:              // the mouse's buttons
            case 0x08: case 0x0D:                         // Backspace, Enter
            case 0x10: case 0x11: case 0x12:              // Shift, Ctrl, Alt
            case 0xA0: case 0xA1: case 0xA2: case 0xA3: case 0xA4: case 0xA5:
            case 0x1B: case 0x20:                         // Esc, Space
            case 0x25: case 0x26: case 0x27: case 0x28:   // the arrows
            case 'W': case 'A': case 'S': case 'D': case 'F':
                return true;
            default:
                return false;
        }
    }

    private static boolean allNoise(List<Integer> keys) {
        for (int vk : keys) {
            if (!noiseKey(vk))
                return false;
        }
        return true;
    }

    /**
     * v1.0.0 (v41): which of a script's findings become rows: the cheats if any, else the combos, else one or two
     * single keys; at most MAX_ROWS_PER_SCRIPT of them, in the code's order.
     */
    static List<String> choose(Collection<String> cheats, Collection<String> combos, Collection<String> singles) {
        List<String> from;
        if (!cheats.isEmpty())
            from = new ArrayList<String>(cheats);
        else if (!combos.isEmpty())
            from = new ArrayList<String>(combos);
        else if (!singles.isEmpty() && singles.size() <= MAX_SINGLE_KEYS)
            from = new ArrayList<String>(singles);
        else
            from = new ArrayList<String>();
        return from.size() > MAX_ROWS_PER_SCRIPT ? from.subList(0, MAX_ROWS_PER_SCRIPT) : from;
    }

    private static final int OP_IF = 0x00D6, OP_KEY = 0x0AB0, OP_PAD = 0x00E1, OP_CHEAT = 0x0ADC;

    /** One script's findings, in the order they are in the code, without repeats. */
    static final class Script {
        final String file;   // the file name, as it is on disk
        final List<ModControls.Shortcut> rows = new ArrayList<ModControls.Shortcut>();

        Script(String file) {
            this.file = file;
        }

        String title() {
            int dot = file.lastIndexOf('.');
            return dot > 0 ? file.substring(0, dot) : file;
        }
    }

    private CleoAutoScanner() {
    }

    /** Where the script's code ends: before Sanny Builder's footer or the VAR name table, else its length. */
    static int codeEnd(byte[] data) {
        int end = data.length;
        byte[] sb = "__SBFTR".getBytes();
        if (end >= sb.length + 4 && matches(data, end - sb.length, sb)) {
            int size = readInt(data, end - sb.length - 4);
            int start = end - sb.length - 4 - size;
            end = size >= 0 && start >= 0 ? start : end - sb.length - 4;
        }
        // the VAR table: "VAR\0", a 32-bit count, then NUL-terminated upper-case names
        byte[] var = {'V', 'A', 'R', 0};
        for (int i = 0; i + 9 <= end; i++) {
            if (matches(data, i, var) && nameChar(data[i + 8])) {
                end = i;
                break;
            }
        }
        return end;
    }

    private static boolean nameChar(byte b) {
        return (b >= 'A' && b <= 'Z') || b == '_' || (b >= '0' && b <= '9');
    }

    private static boolean matches(byte[] data, int at, byte[] what) {
        if (at < 0 || at + what.length > data.length)
            return false;
        for (int i = 0; i < what.length; i++) {
            if (data[at + i] != what[i])
                return false;
        }
        return true;
    }

    private static int readInt(byte[] d, int at) {
        return (d[at] & 0xFF) | (d[at + 1] & 0xFF) << 8 | (d[at + 2] & 0xFF) << 16 | (d[at + 3] & 0xFF) << 24;
    }

    private static int opcodeAt(byte[] d, int at, int end) {
        return at + 2 <= end ? (d[at] & 0xFF) | (d[at + 1] & 0xFF) << 8 : -1;
    }

    /** An integer operand at at: {value, its length with the type byte}, or null. */
    private static int[] intAt(byte[] d, int at, int end) {
        if (at >= end)
            return null;
        int type = d[at] & 0xFF;
        if (type == 0x04 && at + 2 <= end)
            return new int[]{d[at + 1], 2};
        if (type == 0x05 && at + 3 <= end)
            return new int[]{(short) ((d[at + 1] & 0xFF) | (d[at + 2] & 0xFF) << 8), 3};
        if (type == 0x01 && at + 5 <= end)
            return new int[]{readInt(d, at + 1), 5};
        return null;
    }

    /** The key an 0AB0 at at tests: {vk, the instruction's length}, or null. */
    private static int[] keyAt(byte[] d, int at, int end) {
        if (opcodeAt(d, at, end) != OP_KEY)
            return null;
        int[] vk = intAt(d, at + 2, end);
        if (vk == null || vk[0] < 0x01 || vk[0] > 0xFE)
            return null;
        return new int[]{vk[0], 2 + vk[1]};
    }

    /** The button an 00E1 at at tests: {button, the instruction's length}, or null. */
    private static int[] padAt(byte[] d, int at, int end) {
        if (opcodeAt(d, at, end) != OP_PAD)
            return null;
        int[] pad = intAt(d, at + 2, end);
        if (pad == null || pad[0] < 0 || pad[0] > 1)
            return null;
        int[] button = intAt(d, at + 2 + pad[1], end);
        if (button == null || button[0] < 4 || button[0] > 19 || ModControls.padName(button[0]) == null)
            return null;
        return new int[]{button[0], 2 + pad[1] + button[1]};
    }

    /** The word an 0ADC at at tests, or null. */
    private static String cheatAt(byte[] d, int at, int end) {
        if (opcodeAt(d, at, end) != OP_CHEAT || at + 3 > end)
            return null;
        int type = d[at + 2] & 0xFF;
        int start, length;
        if (type == 0x0E && at + 4 <= end) {
            length = d[at + 3] & 0xFF;
            start = at + 4;
        } else if (type == 0x09) {
            start = at + 3;
            length = 8;
        } else {
            return null;
        }
        if (length < 1 || length > 29 || start + length > end)
            return null;
        StringBuilder word = new StringBuilder();
        for (int i = start; i < start + length; i++) {
            char c = (char) (d[i] & 0xFF);
            if (c == 0)
                break;
            c = Character.toUpperCase(c);
            if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')))
                return null;
            word.append(c);
        }
        return word.length() > 0 ? word.toString() : null;
    }

    /** What one script's code tests. */
    static Script scan(String file, byte[] data) {
        Script script = new Script(file);
        int end = codeEnd(data);
        // v1.0.0 (v41): each kind apart (choose)
        Set<String> cheats = new LinkedHashSet<String>(), combos = new LinkedHashSet<String>(),
                singles = new LinkedHashSet<String>();
        for (int i = 0; i + 2 <= end; i++) {
            int op = opcodeAt(data, i, end);
            if (op == OP_IF) {
                int[] n = intAt(data, i + 2, end);
                if (n != null && n[1] == 2 && (n[0] == 1 || n[0] == 2)) {
                    int count = n[0] + 1;
                    int at = i + 2 + n[1];
                    List<Integer> keys = new ArrayList<Integer>(), pads = new ArrayList<Integer>();
                    for (int k = 0; k < count; k++) {
                        int[] key = keyAt(data, at, end);
                        int[] pad = key == null ? padAt(data, at, end) : null;
                        if (key != null) {
                            keys.add(key[0]);
                            at += key[1];
                        } else if (pad != null) {
                            pads.add(pad[0]);
                            at += pad[1];
                        } else {
                            break;
                        }
                    }
                    if (keys.size() == count) {
                        if (!allNoise(keys))
                            add(combos, combo(keys, false));
                        i = at - 1;
                        continue;
                    }
                    if (pads.size() == count) {
                        add(combos, combo(pads, true));
                        i = at - 1;
                        continue;
                    }
                }
            }
            int[] key = keyAt(data, i, end);
            if (key != null) {
                if (!noiseKey(key[0]))
                    add(singles, combo(java.util.Collections.singletonList(key[0]), false));
                i += key[1] - 1;
                continue;
            }
            // a single pad button is the script's own control: never a row (v41)
            int[] pad = padAt(data, i, end);
            if (pad != null) {
                i += pad[1] - 1;
                continue;
            }
            String word = cheatAt(data, i, end);
            if (word != null)
                add(cheats, "cheat:" + word);
        }
        String title = script.title();
        for (String value : choose(cheats, combos, singles)) {
            ModControls.Shortcut row = ModControls.shortcut(title, value);
            if (row == null)
                continue;
            row.source = file.toLowerCase(Locale.ROOT);
            script.rows.add(row);
        }
        return script;
    }

    private static void add(Set<String> found, String value) {
        if (value != null && found.size() < MAX_FOUND)
            found.add(value);
    }

    /** "CTRL+C", or "pad:L1+L2": the keys sorted the way the ini writes them, modifiers first. */
    static String combo(List<Integer> codes, boolean pad) {
        StringBuilder out = new StringBuilder(pad ? "pad:" : "");
        List<Integer> sorted = new ArrayList<Integer>(new java.util.LinkedHashSet<Integer>(codes));
        if (!pad) {
            java.util.Collections.sort(sorted, (a, b) -> Integer.compare(rank(a), rank(b)));
        }
        for (int code : sorted) {
            String name = pad ? ModControls.padName(code) : ModControls.keyName(code);
            if (name == null)
                return null;
            if (out.length() > (pad ? 4 : 0))
                out.append('+');
            out.append(name);
        }
        return out.toString();
    }

    private static int rank(int vk) {
        if (vk == 0x11 || vk == 0xA2 || vk == 0xA3)
            return 0;
        if (vk == 0x10 || vk == 0xA0 || vk == 0xA1)
            return 1;
        if (vk == 0x12 || vk == 0xA4 || vk == 0xA5)
            return 2;
        return 3 + vk;
    }

    // ---- the game folder --------------------------------------------------------

    /**
     * The scripts the game loads: CLEO/*.cs and, of each modloader pack not in offPacks, every .cs in a "cleo"
     * folder at any depth. Keys: the lower-case file names; values: the files.
     */
    static Map<String, File> scripts(File gameDir, Collection<String> offPacks) {
        Map<String, File> out = new LinkedHashMap<String, File>();
        if (gameDir == null)
            return out;
        File[] cleo = listDir(new File(gameDir, "CLEO"), new File(gameDir, "cleo"));
        addScripts(out, cleo);
        File modloader = new File(gameDir, "modloader");
        File[] packs = modloader.listFiles();
        if (packs != null) {
            Arrays.sort(packs);
            Set<String> off = new HashSet<String>();
            if (offPacks != null) {
                for (String pack : offPacks)
                    off.add(pack.toLowerCase(Locale.ROOT));
            }
            for (File pack : packs) {
                if (!pack.isDirectory() || pack.getName().startsWith(".")
                        || off.contains(pack.getName().toLowerCase(Locale.ROOT)))
                    continue;
                collectCleo(out, pack, 0);
            }
        }
        return out;
    }

    private static File[] listDir(File a, File b) {
        File[] files = a.listFiles();
        if (files == null)
            files = b.listFiles();
        if (files != null)
            Arrays.sort(files);
        return files;
    }

    private static void collectCleo(Map<String, File> out, File dir, int depth) {
        File[] files = dir.listFiles();
        if (files == null || depth > 4)
            return;
        Arrays.sort(files);
        for (File f : files) {
            if (!f.isDirectory())
                continue;
            if (f.getName().equalsIgnoreCase("cleo"))
                addScripts(out, f.listFiles());
            else
                collectCleo(out, f, depth + 1);
        }
    }

    private static void addScripts(Map<String, File> out, File[] files) {
        if (files == null)
            return;
        Arrays.sort(files);
        for (File f : files) {
            String name = f.getName().toLowerCase(Locale.ROOT);
            if (f.isFile() && name.endsWith(".cs") && !out.containsKey(name))
                out.put(name, f);
        }
    }

    /**
     * The AUTO tab: each script the game loads that controls_cleo.ini does not cover (no row names it as its source,
     * by "file =" or the built-in table) and is not SKIPPED, with the shortcuts it tests that are not on a row of the
     * ini already.
     */
    static List<Script> scanFolder(File gameDir, Collection<String> offPacks, ModControls.Config config) {
        List<Script> out = new ArrayList<Script>();
        Set<String> covered = new HashSet<String>();
        Set<String> coveredPacks = new HashSet<String>();
        Set<String> taken = new HashSet<String>();
        if (config != null) {
            for (ModControls.Group group : config.groups) {
                if (group.pack != null)
                    coveredPacks.add(group.pack.trim().toLowerCase(Locale.ROOT));
                for (ModControls.Shortcut row : group.items) {
                    String sources = ModControls.sourceOf(group, row);
                    if (sources != null) {
                        for (String one : sources.split(","))
                            covered.add(one.trim());
                    }
                    taken.add(row.type + ":" + Arrays.toString(sortedCodes(row)) + ":" + row.word);
                }
            }
        }
        for (Map.Entry<String, File> entry : scripts(gameDir, offPacks).entrySet()) {
            String name = entry.getKey();
            String pack = packOf(entry.getValue());
            if (SKIPPED.contains(name) || covered.contains(name)
                    || (pack != null && coveredPacks.contains(pack.toLowerCase(Locale.ROOT))))
                continue;
            byte[] data = read(entry.getValue());
            if (data == null)
                continue;
            Script script = scan(entry.getValue().getName(), data);
            for (int i = script.rows.size() - 1; i >= 0; i--) {
                ModControls.Shortcut row = script.rows.get(i);
                if (taken.contains(row.type + ":" + Arrays.toString(sortedCodes(row)) + ":" + row.word))
                    script.rows.remove(i);
            }
            if (!script.rows.isEmpty())
                out.add(script);
        }
        return out;
    }

    /** The modloader pack a script is in (the folder under "modloader"), or null for CLEO/. */
    static String packOf(File script) {
        for (File dir = script.getParentFile(); dir != null; dir = dir.getParentFile()) {
            File parent = dir.getParentFile();
            if (parent != null && parent.getName().equalsIgnoreCase("modloader"))
                return dir.getName();
        }
        return null;
    }

    /** The lower-case names of the scripts the game loads (for the auto-hide of the ini's rows), or null. */
    static Set<String> present(File gameDir, Collection<String> offPacks) {
        if (gameDir == null || !gameDir.isDirectory())
            return null;
        return new HashSet<String>(scripts(gameDir, offPacks).keySet());
    }

    private static int[] sortedCodes(ModControls.Shortcut row) {
        int[] codes = row.codes.clone();
        Arrays.sort(codes);
        return codes;
    }

    static byte[] read(File file) {
        if (file.length() <= 0 || file.length() > MAX_SCRIPT_BYTES)
            return null;
        try (InputStream in = new FileInputStream(file)) {
            ByteArrayOutputStream out = new ByteArrayOutputStream((int) file.length());
            byte[] buffer = new byte[16384];
            int n;
            while ((n = in.read(buffer)) > 0)
                out.write(buffer, 0, n);
            return out.toByteArray();
        } catch (IOException e) {
            return null;
        }
    }
}
