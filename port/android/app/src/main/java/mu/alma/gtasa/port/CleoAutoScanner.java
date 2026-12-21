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
 * three rows (v1.1.0 (56) P03: no cap).
 *
 * v1.0.1: a script that decrypts itself is read decrypted (unwrap: CLEO's XOR 0xFF stub, as DBALL Z's DBALLZ.cs has,
 * and FYP's CLEO Cryptor, as its .GOKU files have), in memory only; a negated test_cheat (8ADC, "if not test_cheat")
 * is a cheat too; and a pack's scripts of any extension in its cleo folders (DBALL Z's 184 .GOKU, started by its .cs
 * with 0A92) make one AUTO group for the pack, at most eight rows (v1.1.0 (56) P03: no cap). CLEO/ and the packs' .cs files are
 * read as before.
 *
 * v1.1.0 (56) P03 (CLEO Smart Auto Controls): with the operand table (CleoInputAnalyzer) a script is read along the
 * code that can run, not by a pattern: 8AB0 (0AB0 negated) is a key's release, never its switch; keys in "and" with
 * other conditions are CONTEXTUAL; every other key or button the script reads stays as CONTROLS instead of being
 * dropped; what cannot be told is UNRESOLVED. The v55 caps (3 rows a script, 2 single keys, 8 rows a pack, 64
 * findings) are gone: only CleoInputAnalyzer.MAX_FINDINGS bounds a script. When the walk cannot reach the end (an
 * unknown command, data in the code), the pattern scan above is the fallback and the script says so (partial).
 * Analyses are cached by (path, size, mtime, the tables' version). A shortcut is GLOBAL: every script testing that
 * key sees it (a key cannot be sent to one script's thread alone); conflicts between scripts are listed instead.
 */
final class CleoAutoScanner {

    /** Scripts that never get rows: the Madara jump has its own switch; the others only set memory or blood. */
    static final Set<String> SKIPPED = new HashSet<String>(Arrays.asList(
            "salto.cs", "memory512.cs", "darah panjang.cs"));

    /** The largest script read (a .cs larger than this is not one the scanner can make sense of). */
    static final int MAX_SCRIPT_BYTES = 2 * 1024 * 1024;

    /**
     * v1.0.0 (v41): more single keys than this is a script reading its controls, not its switch. v1.1.0 (56) P03:
     * they are kept, as CONTROLS rows (no longer dropped).
     */
    static final int MAX_SINGLE_KEYS = 2;

    /** v1.0.1: a pack's sub-scripts at most (DBALL Z has 184), and the bytes read of them all. */
    static final int MAX_PACK_SCRIPTS = 400;
    static final long MAX_PACK_BYTES = 64L * 1024 * 1024;

    /** Findings kept of each kind while scanning: a guard against a huge script (v1.1.0 (56) P03: was 64). */
    private static final int MAX_FOUND = CleoInputAnalyzer.MAX_FINDINGS;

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
     * v1.0.0 (v41): which of a script's findings are its switches: the cheats if any, else the combos, else one or two
     * single keys, in the code's order. v1.1.0 (56) P03: all of them (the cap of 3 is gone); the pattern scan's
     * fallback only, CleoInputAnalyzer classifies the walked code itself.
     */
    static List<String> choose(Collection<String> cheats, Collection<String> combos, Collection<String> singles) {
        if (!cheats.isEmpty())
            return new ArrayList<String>(cheats);
        if (!combos.isEmpty())
            return new ArrayList<String>(combos);
        if (!singles.isEmpty() && singles.size() <= MAX_SINGLE_KEYS)
            return new ArrayList<String>(singles);
        return new ArrayList<String>();
    }

    private static final int OP_IF = 0x00D6, OP_KEY = 0x0AB0, OP_PAD = 0x00E1, OP_CHEAT = 0x0ADC;

    /** One script's findings, in the order they are in the code, without repeats. */
    static final class Script {
        final String file;   // the file name, as it is on disk
        final List<ModControls.Shortcut> rows = new ArrayList<ModControls.Shortcut>();
        String name;         // v1.0.1: the heading's title when not the file's (a pack's group)
        // v1.1.0 (56) P03: the class of each row (ACTIVATION, COMBINATION, CHEAT), the script's other keys
        // (CONTEXTUAL, CONTROLS) with theirs, what could not be read, conflicts with other scripts
        final List<CleoInputAnalyzer.Kind> rowKinds = new ArrayList<CleoInputAnalyzer.Kind>();
        final List<ModControls.Shortcut> extra = new ArrayList<ModControls.Shortcut>();
        final List<CleoInputAnalyzer.Kind> extraKinds = new ArrayList<CleoInputAnalyzer.Kind>();
        final List<String> unresolved = new ArrayList<String>();
        final List<String> conflicts = new ArrayList<String>();
        boolean partial;     // the walk did not reach the end: the pattern scan's answer
        String reason = "";

        int actionCount() {
            int count = 0;
            for (ModControls.Shortcut row : rows)
                if (row.detectedAction)
                    count++;
            for (ModControls.Shortcut row : extra)
                if (row.candidate) count++;
            return count;
        }

        boolean empty() {
            return rows.isEmpty() && extra.isEmpty() && unresolved.isEmpty();
        }

        void add(CleoInputAnalyzer.Kind kind, ModControls.Shortcut row) {
            if (kind == CleoInputAnalyzer.Kind.CONTROLS || kind == CleoInputAnalyzer.Kind.CONTEXTUAL) {
                extra.add(row);
                extraKinds.add(kind);
            } else {
                rows.add(row);
                rowKinds.add(kind);
            }
        }

        Script(String file) {
            this.file = file;
        }

        String title() {
            if (name != null)
                return name;
            int dot = file.lastIndexOf('.');
            return dot > 0 ? file.substring(0, dot) : file;
        }
    }

    // ---- v1.0.1: self-decrypting scripts ----------------------------------------------------------------------

    /** A 4-byte or smaller integer operand (types 0x01, 0x04, 0x05, and 0x06, which CLEO reads raw as an int). */
    private static int[] rawIntAt(byte[] d, int at, int end) {
        if (at < end && (d[at] & 0xFF) == 0x06 && at + 5 <= end)
            return new int[]{readInt(d, at + 1), 5};
        return intAt(d, at, end);
    }

    /**
     * The script as it runs once its own decryption stub has run, or data itself when it has none. CLEO's XOR 0xFF
     * (DBALL Z's DBALLZ.cs): "0000 0001 0 0002 @stub" at the start, the stub "0AC6 0@ = @from; 0006 1@ = length" and a
     * loop writing 255 - b from the label on to the code's start. FYP's CLEO Cryptor (its .GOKU): "0007 0@ = @stub;
     * 0050 gosub 0@" at the start, a 16-byte key just before the stub ("0A9F ..."), the code from the gosub's return
     * to the key XORed with it. Up to three layers; anything else is left as it is.
     */
    static byte[] unwrap(byte[] data) {
        byte[] out = data;
        for (int layer = 0; layer < 3; layer++) {
            byte[] next = unwrapXorFF(out);
            if (next == null)
                next = unwrapFyp(out);
            if (next == null)
                break;
            out = next;
        }
        return out;
    }

    private static final byte[] XOR_HEAD = {0x00, 0x00, 0x01, 0x00, 0x04, 0x00, 0x02, 0x00};

    static byte[] unwrapXorFF(byte[] d) {
        int end = d.length;
        if (!matches(d, 0, XOR_HEAD))
            return null;
        int[] target = rawIntAt(d, 8, end);
        if (target == null)
            return null;
        int stub = Math.abs(target[0]);
        // 0AC6 0@ = label (a negative int32: a .cs label)
        if (stub <= 8 || stub + 10 > end || opcodeAt(d, stub, end) != 0x0AC6 || (d[stub + 2] & 0xFF) != 0x01)
            return null;
        int from = Math.abs(readInt(d, stub + 3));
        // 0006 1@ = length
        int at = stub + 7;
        if ((d[at] & 0xFF) != 0x03 || at + 3 > end)
            return null;
        at += 3;
        if (opcodeAt(d, at, end) != 0x0006 || (d[at + 2] & 0xFF) != 0x03)
            return null;
        int[] length = rawIntAt(d, at + 5, end);
        if (length == null || length[0] <= 0 || from <= 0 || (long) from + length[0] > stub)
            return null;
        byte[] out = d.clone();
        for (int i = 0; i < length[0]; i++)
            out[i] = (byte) (0xFF - (d[from + i] & 0xFF));
        return out;
    }

    static byte[] unwrapFyp(byte[] d) {
        int end = d.length;
        // 0007 0@ = @stub (int32 operand); 0050 gosub 0@
        if (opcodeAt(d, 0, end) != 0x0007 || end < 15 || (d[2] & 0xFF) != 0x03 || (d[5] & 0xFF) != 0x01)
            return null;
        int stub = Math.abs(readInt(d, 6));
        if (opcodeAt(d, 10, end) != 0x0050 || (d[12] & 0xFF) != 0x03)
            return null;
        int from = 15;  // the gosub's return
        if (stub < from + 16 || stub + 2 > end || opcodeAt(d, stub, end) != 0x0A9F)
            return null;
        int keyAt = stub - 16;
        byte[] out = d.clone();
        for (int i = from; i < keyAt; i++)
            out[i] = (byte) (d[i] ^ d[keyAt + (i - from) % 16]);
        return out;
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
        // v1.0.1: a negated one too: "if not test_cheat" is how DBALL Z's DBALLZ.cs waits for DBALL (8ADC)
        int op = opcodeAt(d, at, end);
        if ((op != OP_CHEAT && op != (OP_CHEAT | 0x8000)) || at + 3 > end)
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

    /** What one script's code tests (the pattern scan: v55's reading, the fallback). */
    static Script scan(String file, byte[] data) {
        return scan(file, data, null);
    }

    /** v1.1.0 (56) P03: what one script's code tests, walked with analyzer when there is one. */
    static Script scan(String file, byte[] data, CleoInputAnalyzer analyzer) {
        byte[] code = unwrap(data);
        CleoInputAnalyzer.Result result = analyzer != null ? analyzer.analyse(code) : null;
        return fromResult(file, file.toLowerCase(Locale.ROOT), null, code, result);
    }

    static final String ANALOG_NOTE = "stik analog (dibaca skrip; kendali analog, bukan shortcut)";

    private static Script fromResult(String file, String source, String title, byte[] code,
                                     CleoInputAnalyzer.Result result) {
        Script script = new Script(file);
        script.name = title;
        String label = script.title();
        if (result != null && result.complete) {
            for (CleoInputAnalyzer.Finding f : result.findings) {
                if (f.kind == CleoInputAnalyzer.Kind.UNRESOLVED) {
                    script.unresolved.add(f.value);
                    continue;
                }
                if (f.value.equals("analog")) {
                    // the sticks are read (0494, 00E1 0..3): the analogue control, never a shortcut
                    script.unresolved.add(ANALOG_NOTE);
                    continue;
                }
                ModControls.Shortcut row = ModControls.shortcut(label, f.value);
                if (row == null)
                    continue;
                row.source = source;
                row.detectedAction = !f.negatedOnly && (f.kind == CleoInputAnalyzer.Kind.CHEAT
                        || (f.kind == CleoInputAnalyzer.Kind.COMBINATION && row.codes.length >= 2)
                        || (f.kind == CleoInputAnalyzer.Kind.ACTIVATION && row.codes.length == 1
                        && !noiseKey(row.codes[0])));
                row.candidate = !f.negatedOnly && row.type == ModControls.KEYS
                        && row.codes.length == 1 && !noiseKey(row.codes[0])
                        && (f.kind == CleoInputAnalyzer.Kind.CONTROLS || f.kind == CleoInputAnalyzer.Kind.CONTEXTUAL);
                if (f.negatedOnly)
                    row.hint = row.hint + " (lepas)";
                script.add(f.kind, row);
            }
            return script;
        }
        // the fallback: v55's pattern scan, every finding kept
        script.partial = result != null;
        script.reason = result != null ? result.reason + " @0x" + Integer.toHexString(Math.max(0, result.reasonOffset))
                .toUpperCase(Locale.ROOT) : "";
        Set<String> cheats = new LinkedHashSet<String>(), combos = new LinkedHashSet<String>(),
                singles = new LinkedHashSet<String>();
        find(code, cheats, combos, singles);
        List<String> chosen = choose(cheats, combos, singles);
        List<String> all = new ArrayList<String>(cheats);
        all.addAll(combos);
        all.addAll(singles);
        for (String value : all) {
            ModControls.Shortcut row = ModControls.shortcut(label, value);
            if (row == null)
                continue;
            row.source = source;
            CleoInputAnalyzer.Kind kind = !chosen.contains(value) ? CleoInputAnalyzer.Kind.CONTROLS
                    : value.startsWith("cheat:") ? CleoInputAnalyzer.Kind.CHEAT
                    : cheats.isEmpty() && combos.contains(value) ? CleoInputAnalyzer.Kind.COMBINATION
                    : CleoInputAnalyzer.Kind.ACTIVATION;
            script.add(kind, row);
        }
        return script;
    }

    /** v1.0.1: the cheats, combos and single keys of one script's code, added to the sets. */
    static void find(byte[] data, Set<String> cheats, Set<String> combos, Set<String> singles) {
        int end = codeEnd(data);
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
    }

    /**
     * v1.0.1: a pack's sub-scripts as one group (title the pack): its cheats, then its combos, then its single keys
     * (those that aren't a mod's movement or camera keys, and only up to MAX_SINGLE_KEYS + 2 of them), at most
     * eight rows until v56 (no cap now). source of each row: "pack:" and the pack's lower-case name.
     */
    static Script scanPack(String pack, List<byte[]> scripts) {
        return scanPack(pack, scripts, null);
    }

    /**
     * v1.1.0 (56) P03: with analyzer, each sub-script walked and the pack's findings merged (one value once, in its
     * strongest class, at most CleoInputAnalyzer.MAX_FINDINGS); a sub-script the walk cannot finish adds its pattern
     * scan. No cap of 8 rows.
     */
    static Script scanPack(String pack, List<byte[]> scripts, CleoInputAnalyzer analyzer) {
        if (analyzer == null)
            return scanPackPattern(pack, scripts);
        String source = "pack:" + pack.toLowerCase(Locale.ROOT);
        Script merged = new Script(pack + "/cleo");
        merged.name = pack;
        Map<String, CleoInputAnalyzer.Kind> kinds = new LinkedHashMap<String, CleoInputAnalyzer.Kind>();
        Map<String, ModControls.Shortcut> rows = new LinkedHashMap<String, ModControls.Shortcut>();
        for (byte[] data : scripts) {
            byte[] code = unwrap(data);
            Script one = fromResult(pack + "/cleo", source, pack, code, analyzer.analyse(code));
            if (one.partial) {
                merged.partial = true;
                if (merged.reason.isEmpty())
                    merged.reason = one.reason;
            }
            for (int i = 0; i < one.rows.size() + one.extra.size(); i++) {
                boolean main = i < one.rows.size();
                ModControls.Shortcut row = main ? one.rows.get(i) : one.extra.get(i - one.rows.size());
                CleoInputAnalyzer.Kind kind = main ? one.rowKinds.get(i) : one.extraKinds.get(i - one.rows.size());
                String key = row.type + ":" + Arrays.toString(sortedCodes(row)) + ":" + row.word;
                CleoInputAnalyzer.Kind had = kinds.get(key);
                if (had == null && kinds.size() >= CleoInputAnalyzer.MAX_FINDINGS)
                    continue;
                if (had == null || (row.detectedAction && !rows.get(key).detectedAction)
                        || (row.candidate && !rows.get(key).candidate && !rows.get(key).detectedAction)
                        || (row.detectedAction == rows.get(key).detectedAction && row.candidate == rows.get(key).candidate
                            && kind.ordinal() < had.ordinal())) {
                    kinds.put(key, kind);
                    rows.put(key, row);
                }
            }
            for (String u : one.unresolved)
                if (!merged.unresolved.contains(u) && merged.unresolved.size() < CleoInputAnalyzer.MAX_FINDINGS)
                    merged.unresolved.add(u);
        }
        // Match both the jump script and the move script by content. A renamed
        // directory is harmless, a different pack named Saitama is not a match.
        boolean entry = false, moves = false;
        for (byte[] data : scripts) {
            if (data.length == 24611)
                entry |= fingerprint(data, "0029384c9d87997afaf4cc496dbde8870c396f3ca486f161c655cc6fe4ddf943");
            if (data.length == 531051)
                moves |= fingerprint(data, "87a1fee547517bddc15f53fcb74b9e50a65e97752e22d153300031edf9f03fa9");
        }
        if (entry && moves) {
            // C alone is a component of the documented Space+C double jump.
            rows.remove(shortcutKey(ModControls.shortcut("", "C")));
            for (String[] pair : SAITAMA) {
                ModControls.Shortcut row = ModControls.shortcut(pair[1],pair[0]);
                if (row == null) continue;
                row.source = source;
                row.detectedAction = row.documented = true;
                merged.add(row.type == ModControls.CHEAT ? CleoInputAnalyzer.Kind.CHEAT
                        : row.codes.length > 1 ? CleoInputAnalyzer.Kind.COMBINATION
                        : CleoInputAnalyzer.Kind.ACTIVATION,row);
                rows.remove(shortcutKey(row));
            }
        }
        for (Map.Entry<String, ModControls.Shortcut> e : rows.entrySet())
            merged.add(kinds.get(e.getKey()), e.getValue());
        return merged;
    }

    private static boolean fingerprint(byte[] data, String hex) {
        try {
            byte[] hash = java.security.MessageDigest.getInstance("SHA-256").digest(data);
            for (int i=0;i<hash.length;i++)
                if ((hash[i]&255) != Integer.parseInt(hex.substring(i*2,i*2+2),16)) return false;
            return true;
        } catch (java.security.NoSuchAlgorithmException ignored) {
            return false;
        }
    }

    // TommyV5, Readme (instruction).txt, Controls. No script contents are bundled.
    private static final String[][] SAITAMA = {
        {"cheat:STM","Menu Saitama"},{"SHIFT","Pilih"},{"F","Batal / hentikan jurus"},
        {"cheat:STD","Kembali normal"},
        {"1","Consecutive Punches"},{"2","Serious Side Steps"},{"3","Serious Table Flip"},
        {"4","Serious Sneeze"},{"5","Serious Punch"},{"6","Kombo udara"},{"U","Kombo udara · mobil"},
        {"7","Kombo darat"},{"I","Kombo darat · mobil"},{"8","Bargain Day Punch"},
        {"9","Death Punch"},{"0","Omni Directional Punch"},{"CTRL","Serang"},{"LMB","Serang · mouse"},
        {"RMB","Kamera jurus"},{"Z+1","Teleport maju"},{"Z+2","Teleport mundur"},
        {"Z+3","Teleport ke tanah"},{"Z+Q","Teleport kiri"},{"Z+E","Teleport kanan"},
        {"SPACE","Lompat"},{"SPACE+C","Lompat ganda"},{"X","Lompat bermuatan"},{"G","Turun cepat"},
        {"COMMA","Aktifkan super sprint"},{"SHIFT+W","Lari cepat"},{"PERIOD","Sprint normal"},
        {"P","Push-up"},{"0xBA","Ekspresi 1"},{"0xDE","Ekspresi 2"},
        {"cheat:STA","Menu sekutu"},{"cheat:STE","Menu musuh"},{"SHIFT+CTRL+F","Bubarkan sekutu"}
    };

    /** the pattern scan of a pack (v1.0.1), every finding kept */
    private static Script scanPackPattern(String pack, List<byte[]> scripts) {
        Set<String> cheats = new LinkedHashSet<String>(), combos = new LinkedHashSet<String>(),
                singles = new LinkedHashSet<String>();
        for (byte[] data : scripts)
            find(unwrap(data), cheats, combos, singles);
        for (java.util.Iterator<String> it = singles.iterator(); it.hasNext(); ) {
            String one = it.next();
            if (one.equals("Q") || one.equals("E") || one.equals("C") || one.equals("TAB"))
                it.remove();
        }
        List<String> chosen = new ArrayList<String>(cheats);
        chosen.addAll(combos);
        boolean singlesAreSwitches = singles.size() <= MAX_SINGLE_KEYS + 2;
        Script script = new Script(pack + "/cleo");
        script.name = pack;
        String source = "pack:" + pack.toLowerCase(Locale.ROOT);
        List<String> all = new ArrayList<String>(chosen);
        all.addAll(singles);
        for (String value : all) {
            ModControls.Shortcut row = ModControls.shortcut(pack, value);
            if (row == null)
                continue;
            row.source = source;
            CleoInputAnalyzer.Kind kind = value.startsWith("cheat:") ? CleoInputAnalyzer.Kind.CHEAT
                    : combos.contains(value) ? CleoInputAnalyzer.Kind.COMBINATION
                    : singlesAreSwitches ? CleoInputAnalyzer.Kind.ACTIVATION : CleoInputAnalyzer.Kind.CONTROLS;
            script.add(kind, row);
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

    /** v1.0.1: what a pack's cleo folder holds that is no script (sounds, pictures, text, models, settings). */
    private static final Set<String> NOT_SCRIPTS = new HashSet<String>(Arrays.asList(
            "mp3", "wav", "ogg", "txt", "ini", "fxt", "gxt", "png", "jpg", "jpeg", "bmp", "tga", "dds", "dff", "txd",
            "col", "ifp", "dat", "cfg", "log", "md", "ttf", "otf", "lua", "asi", "dll", "cleo", "zip", "rar", "7z",
            "json", "xml", "htm", "html", "pdf", "url", "lnk", "exe", "cs", "cs3", "cs4", "csa", "csi", "cm", "fxs"));

    /**
     * v1.0.1: the scripts of each enabled pack's cleo folders, at any depth below them, that the CLEO loader does not
     * start by itself (no .cs*): what the pack's .cs start with 0A92 (DBALL Z's .GOKU). By pack (its folder's name
     * under modloader, the outer one of a nested copy), in name order; capped at MAX_PACK_SCRIPTS and MAX_PACK_BYTES.
     */
    static Map<String, List<File>> packScripts(File gameDir, Collection<String> offPacks) {
        Map<String, List<File>> out = new LinkedHashMap<String, List<File>>();
        if (gameDir == null)
            return out;
        File[] packs = new File(gameDir, "modloader").listFiles();
        if (packs == null)
            return out;
        Arrays.sort(packs);
        Set<String> off = new HashSet<String>();
        if (offPacks != null) {
            for (String pack : offPacks)
                off.add(pack.toLowerCase(Locale.ROOT));
        }
        long[] budget = {MAX_PACK_BYTES, MAX_PACK_SCRIPTS};
        for (File pack : packs) {
            if (!pack.isDirectory() || pack.getName().startsWith(".")
                    || off.contains(pack.getName().toLowerCase(Locale.ROOT)))
                continue;
            List<File> found = new ArrayList<File>();
            findCleoFolders(pack, 0, found, budget);
            if (!found.isEmpty())
                out.put(pack.getName(), found);
        }
        return out;
    }

    private static void findCleoFolders(File dir, int depth, List<File> out, long[] budget) {
        File[] files = dir.listFiles();
        if (files == null || depth > 6)
            return;
        Arrays.sort(files);
        for (File f : files) {
            if (!f.isDirectory() || f.getName().startsWith("."))
                continue;
            if (f.getName().equalsIgnoreCase("cleo"))
                addSubScripts(f, 0, out, budget);
            else
                findCleoFolders(f, depth + 1, out, budget);
        }
    }

    private static void addSubScripts(File dir, int depth, List<File> out, long[] budget) {
        File[] files = dir.listFiles();
        if (files == null || depth > 8)
            return;
        Arrays.sort(files);
        for (File f : files) {
            if (f.isDirectory()) {
                if (!f.getName().startsWith(".") && !f.getName().equalsIgnoreCase("cleo_text"))
                    addSubScripts(f, depth + 1, out, budget);
                continue;
            }
            String name = f.getName().toLowerCase(Locale.ROOT);
            int dot = name.lastIndexOf('.');
            String ext = dot >= 0 ? name.substring(dot + 1) : "";
            long size = f.length();
            if (NOT_SCRIPTS.contains(ext) || size < 16 || size > MAX_SCRIPT_BYTES || budget[1] <= 0
                    || budget[0] < size)
                continue;
            budget[0] -= size;
            budget[1]--;
            out.add(f);
        }
    }

    /** v1.0.1: a file's first command is one a script can start with (an opcode, negated or not, below 0x1000). */
    static boolean looksLikeScript(byte[] data) {
        return data != null && data.length >= 4 && (((data[0] & 0xFF) | (data[1] & 0x7F) << 8) < 0x1000);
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
        return scanFolder(gameDir, offPacks, config, null);
    }

    /** v1.1.0 (56) P03: analyses by (path, size, mtime, the tables' version), bounded */
    static final int CACHE_ENTRIES = 512;
    private static final Map<String, Script> CACHE = java.util.Collections.synchronizedMap(
            new LinkedHashMap<String, Script>(64, 0.75f, true) {
                @Override
                protected boolean removeEldestEntry(Map.Entry<String, Script> eldest) {
                    return size() > CACHE_ENTRIES;
                }
            });

    static int cacheSize() {
        return CACHE.size();
    }

    static void clearCache() {
        CACHE.clear();
    }

    private static String cacheKey(File file, CleoInputAnalyzer analyzer) {
        return (analyzer == null ? "pattern" : analyzer.version()) + "\u0000" + file.getAbsolutePath() + "\u0000"
                + file.length() + "\u0000" + file.lastModified();
    }

    /** a copy, so the caller's removals never reach the cache */
    private static Script copy(Script s) {
        Script c = new Script(s.file);
        c.name = s.name;
        c.partial = s.partial;
        c.reason = s.reason;
        c.rows.addAll(s.rows);
        c.rowKinds.addAll(s.rowKinds);
        c.extra.addAll(s.extra);
        c.extraKinds.addAll(s.extraKinds);
        c.unresolved.addAll(s.unresolved);
        return c;
    }

    static Script scanFile(File file, CleoInputAnalyzer analyzer) {
        String key = cacheKey(file, analyzer);
        Script cached = CACHE.get(key);
        if (cached != null)
            return copy(cached);
        byte[] data = read(file);
        if (data == null)
            return null;
        Script script = scan(file.getName(), data, analyzer);
        CACHE.put(key, copy(script));
        return script;
    }

    /**
     * v1.1.0 (56) P03: the AUTO tab with analyzer (null: the pattern scan alone). Then the conflicts: a key or combo
     * that switches two scripts (both see it: a shortcut is global), or switches one and is another's control.
     */
    static List<Script> scanFolder(File gameDir, Collection<String> offPacks, ModControls.Config config,
                                   CleoInputAnalyzer analyzer) {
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
            Script script = scanFile(entry.getValue(), analyzer);
            if (script == null)
                continue;
            dropTaken(script, taken);
            if (!script.empty())
                out.add(script);
        }
        // v1.0.1: the packs' sub-scripts, one group a pack
        for (Map.Entry<String, List<File>> entry : packScripts(gameDir, offPacks).entrySet()) {
            String pack = entry.getKey();
            if (coveredPacks.contains(pack.toLowerCase(Locale.ROOT))
                    || covered.contains("pack:" + pack.toLowerCase(Locale.ROOT)))
                continue;
            List<byte[]> codes = new ArrayList<byte[]>();
            for (File file : entry.getValue()) {
                byte[] data = read(file);
                if (looksLikeScript(data))
                    codes.add(data);
            }
            Script script = scanPack(pack, codes, analyzer);
            dropTaken(script, taken);
            if (!script.empty())
                out.add(script);
        }
        conflicts(out);
        return out;
    }

    /** an ini row covers the same shortcut: the AUTO tab does not repeat it (its switches only; v55's rule) */
    private static void dropTaken(Script script, Set<String> taken) {
        for (int i = script.rows.size() - 1; i >= 0; i--) {
            ModControls.Shortcut row = script.rows.get(i);
            if (!row.documented && taken.contains(row.type + ":" + Arrays.toString(sortedCodes(row)) + ":" + row.word)) {
                script.rows.remove(i);
                script.rowKinds.remove(i);
            }
        }
    }

    /** v1.1.0 (56) P03: "K: juga aktivasi di X" / "K: kontrol di X (kondisi berbeda)" on each script's switches */
    static void conflicts(List<Script> scripts) {
        Map<String, List<String>> switches = new LinkedHashMap<String, List<String>>();
        Map<String, List<String>> controls = new LinkedHashMap<String, List<String>>();
        for (Script s : scripts) {
            for (ModControls.Shortcut row : s.rows)
                switches.computeIfAbsent(shortcutKey(row), k -> new ArrayList<String>()).add(s.title());
            for (ModControls.Shortcut row : s.extra)
                controls.computeIfAbsent(shortcutKey(row), k -> new ArrayList<String>()).add(s.title());
        }
        for (Script s : scripts) {
            s.conflicts.clear();
            for (ModControls.Shortcut row : s.rows) {
                String key = shortcutKey(row);
                List<String> others = new ArrayList<String>(new LinkedHashSet<String>(switches.get(key)));
                others.remove(s.title());
                if (!others.isEmpty())
                    s.conflicts.add(row.hint + ": juga aktivasi di " + String.join(", ", others));
                List<String> uses = controls.get(key);
                if (uses != null) {
                    List<String> ctl = new ArrayList<String>(new LinkedHashSet<String>(uses));
                    ctl.remove(s.title());
                    if (!ctl.isEmpty())
                        s.conflicts.add(row.hint + ": kontrol di " + String.join(", ", ctl) + " (kondisi berbeda)");
                }
            }
        }
    }

    /** v1.1.0 (56) P03 (the AUTO tab's [+]): what the floating-shortcut dialog takes for a row: "CTRL+K", "Z", a cheat's word; null for pad rows */
    static String shortcutKeys(ModControls.Shortcut shortcut) {
        if (shortcut.type == ModControls.CHEAT)
            return shortcut.word;
        if (shortcut.type != ModControls.KEYS || shortcut.codes.length == 0)
            return null;
        StringBuilder b = new StringBuilder();
        for (int vk : shortcut.codes) {
            String name = ModControls.keyName(vk);
            if (FloatingShortcut.keyCode(name) == -1)
                return null;
            if (b.length() > 0)
                b.append('+');
            b.append(name);
        }
        return b.toString();
    }

    private static String shortcutKey(ModControls.Shortcut row) {
        return row.type + ":" + Arrays.toString(sortedCodes(row)) + ":" + row.word;
    }

    /**
     * The modloader pack a script is in (the folder under "modloader"), or null for CLEO/. v1.0.1: the outer one of a
     * pack that holds a modloader folder of its own (modloader/DBALL Z/modloader/DBALL Z/), the name modloader.ini and
     * the off packs use.
     */
    static String packOf(File script) {
        String pack = null;
        for (File dir = script.getParentFile(); dir != null; dir = dir.getParentFile()) {
            File parent = dir.getParentFile();
            if (parent != null && parent.getName().equalsIgnoreCase("modloader"))
                pack = dir.getName();
        }
        return pack;
    }

    /** The lower-case names of the scripts the game loads (for the auto-hide of the ini's rows), or null. */
    static Set<String> present(File gameDir, Collection<String> offPacks) {
        if (gameDir == null || !gameDir.isDirectory())
            return null;
        Set<String> out = new HashSet<String>(scripts(gameDir, offPacks).keySet());
        // v1.0.1: the packs' sub-scripts by name, and each such pack as "pack:<name>" (its AUTO group's source)
        for (Map.Entry<String, List<File>> entry : packScripts(gameDir, offPacks).entrySet()) {
            out.add("pack:" + entry.getKey().toLowerCase(Locale.ROOT));
            for (File file : entry.getValue())
                out.add(file.getName().toLowerCase(Locale.ROOT));
        }
        return out;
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
