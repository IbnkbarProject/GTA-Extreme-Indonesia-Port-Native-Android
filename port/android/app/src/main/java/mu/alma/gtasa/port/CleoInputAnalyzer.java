package mu.alma.gtasa.port;

import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.TreeSet;

/**
 * v1.1.0 (56) P03: CLEO Smart Auto Controls' reading of one script. It walks the code that can run (from offset 0
 * along every jump target, with CleoDependencyScanner's operand table, the same metadata walk as the game's
 * cleo_script_walker.h) and never runs anything. Then, in code order, it reads every input test:
 * <ul>
 * <li>0AB0 KEY_PRESSED and CLEO+ 0E3D IS_KEY_JUST_PRESSED: a Windows virtual key; 8AB0 is 0AB0 negated (the opcode's
 * 0x8000 bit: id = raw &amp; 0x7FFF), a wait for the key to go up, never an activation (v56 correction 2);</li>
 * <li>00E1 IS_BUTTON_PRESSED and CLEO+ 0E3E: a pad button (4..19), a stick (0..3) is a control;</li>
 * <li>0ADC TEST_CHEAT / 8ADC: a cheat word;</li>
 * <li>0494: the analogue sticks; 0A8D from CPad's keyboard states (0xB72CB0 .. 0xB733FF, pc_keyboard_mirror.h's
 * table); 0AA7 / 0AA5 with one constant argument when the script's only procedures are user32's GetAsyncKeyState /
 * GetKeyState;</li>
 * <li>a key in a variable when a straight-line 0004 / 0006 set it to a constant in the same block.</li>
 * </ul>
 * 00D6's operand groups the next conditions: 0 one, 1..7 "and" of n + 1, 21..27 "or" of n - 19.
 * <p>
 * Classes: CHEAT (any 0ADC), COMBINATION ("and" of two or more pressed keys, or of two or more pad buttons),
 * CONTEXTUAL (one pressed key "and" another condition: it works only in that state), ACTIVATION (the script's own
 * single keys, when it has no cheat or combination and at most two such keys that aren't movement or camera keys),
 * CONTROLS (every other key or button it reads, negated tests and sticks included), UNRESOLVED (a key the walk
 * cannot tell, a library this build does not have, a walk that did not reach the end). Nothing is dropped: the v55
 * limits (3 rows a script, 2 single keys, 8 rows a pack, 64 findings) are gone; only the safety bound MAX_FINDINGS
 * stays.
 */
final class CleoInputAnalyzer {

    enum Kind {
        ACTIVATION("Aktivasi"), COMBINATION("Kombinasi"), CHEAT("Kode cheat"), CONTEXTUAL("Kontekstual"),
        CONTROLS("Kontrol skrip"), UNRESOLVED("Tidak terbaca");

        final String label;

        Kind(String label) {
            this.label = label;
        }
    }

    /** A safety bound a script, far above any real one (Cheat Indonesia reads a few dozen keys). */
    static final int MAX_FINDINGS = 256;

    static final class Finding {
        final Kind kind;
        final String value;   // "K", "CTRL+K", "pad:L1+L2", "cheat:WORD"; for UNRESOLVED a description
        final int offset;     // the first test's offset in the code
        final String via;     // "0AB0", "0E3D", "00E1", "0E3E", "0ADC", "0A8D", "user32", "0494"
        final boolean negatedOnly;  // only ever tested negated (8AB0: waits for it to go up)

        Finding(Kind kind, String value, int offset, String via, boolean negatedOnly) {
            this.kind = kind;
            this.value = value;
            this.offset = offset;
            this.via = via;
            this.negatedOnly = negatedOnly;
        }

        @Override
        public String toString() {
            return kind.name() + " " + value + (negatedOnly ? " (lepas)" : "") + " @" + offset + " " + via;
        }
    }

    static final class Result {
        boolean complete;
        String reason = "";
        int reasonOffset = -1;
        int instructions;
        final List<Finding> findings = new ArrayList<Finding>();
        final Set<String> libraries = new LinkedHashSet<String>();   // 0AA2's names, lower case
        final Set<String> procedures = new LinkedHashSet<String>();  // 0AA4's names

        List<Finding> of(Kind kind) {
            List<Finding> out = new ArrayList<Finding>();
            for (Finding f : findings)
                if (f.kind == kind)
                    out.add(f);
            return out;
        }

        String describe() {
            StringBuilder b = new StringBuilder(complete ? "complete" : "incomplete " + reason + "@" + reasonOffset);
            for (Finding f : findings)
                b.append('\n').append(f);
            return b.toString();
        }
    }

    // ---- what a test is ------------------------------------------------------------------------------------------

    static final int OP_IF = 0x00D6, OP_KEY = 0x0AB0, OP_KEY_JUST = 0x0E3D, OP_PAD = 0x00E1, OP_PAD_JUST = 0x0E3E,
            OP_CHEAT = 0x0ADC, OP_STICKS = 0x0494, OP_READ_MEMORY = 0x0A8D, OP_LOAD_LIBRARY = 0x0AA2,
            OP_GET_PROC = 0x0AA4, OP_CALL = 0x0AA5, OP_CALL_RETURN = 0x0AA7, OP_SET_GLOBAL_INT = 0x0004,
            OP_SET_LOCAL_INT = 0x0006;

    private static final int T_INT32 = 0x01, T_GLOBAL = 0x02, T_LOCAL = 0x03, T_INT8 = 0x04, T_INT16 = 0x05;

    /** One condition (or input read) of a group. */
    private static final class Atom {
        static final int KEY = 0, PAD = 1, STICK = 2, CHEAT = 3, OTHER = 4, UNKNOWN = 5;
        final int type;
        final int code;        // the key or the button
        final String word;     // the cheat word, or what is unknown
        final boolean negated;
        final int offset;
        final String via;

        Atom(int type, int code, String word, boolean negated, int offset, String via) {
            this.type = type;
            this.code = code;
            this.word = word;
            this.negated = negated;
            this.offset = offset;
            this.via = via;
        }
    }

    private static final class Group {
        boolean or;
        final List<Atom> atoms = new ArrayList<Atom>();
    }

    private final CleoDependencyScanner tables;

    CleoInputAnalyzer(CleoDependencyScanner tables) {
        this.tables = tables;
    }

    /** the operand table's and the registry's version: a cached analysis made with other tables is not reused */
    String version() {
        return tables.version;
    }

    // ---- the walk ------------------------------------------------------------------------------------------------

    /** data as it runs: already decrypted (CleoAutoScanner.unwrap). */
    Result analyse(byte[] data) {
        Result r = new Result();
        int size = data == null ? 0 : data.length;
        if (size == 0 || size > CleoDependencyScanner.MAX_BYTES) {
            r.reason = size == 0 ? "empty" : "too_large";
            r.reasonOffset = 0;
            return r;
        }
        TreeSet<Integer> starts = new TreeSet<Integer>();
        Set<Integer> labels = new HashSet<Integer>();
        if (!walk(data, starts, labels, r))
            return r;
        r.complete = true;
        read(data, starts, labels, r);
        return r;
    }

    private boolean walk(byte[] code, TreeSet<Integer> starts, Set<Integer> labels, Result r) {
        int size = code.length;
        byte[] mark = new byte[size];
        ArrayList<Integer> todo = new ArrayList<Integer>();
        todo.add(0);
        CleoDependencyScanner.Instruction in = new CleoDependencyScanner.Instruction();
        while (!todo.isEmpty()) {
            int pc = todo.remove(todo.size() - 1);
            while (pc < size) {
                if (mark[pc] == 1)
                    break;
                if (mark[pc] == 2)
                    return fail(r, "jump_into_instruction", pc);
                if (++r.instructions > CleoDependencyScanner.MAX_INSTRUCTIONS)
                    return fail(r, "too_many_instructions", pc);
                if (!tables.decodeOne(code, size, pc, in))
                    return fail(r, in.why, pc);
                for (int i = pc; i < pc + in.length; i++)
                    if (mark[i] != 0)
                        return fail(r, "jump_into_instruction", i);
                mark[pc] = 1;
                for (int i = pc + 1; i < pc + in.length; i++)
                    mark[i] = 2;
                starts.add(pc);
                for (long t : in.targets) {
                    long target = t < 0 ? -t : t;
                    if (target >= size)
                        return fail(r, "jump_outside", pc);
                    if (!CleoDependencyScanner.dataLabel(in.id)) {
                        todo.add((int) target);
                        labels.add((int) target);
                    }
                }
                if (CleoDependencyScanner.endsFlow(in.id))
                    break;
                pc += in.length;
            }
        }
        return true;
    }

    private static boolean fail(Result r, String why, int offset) {
        r.reason = why;
        r.reasonOffset = offset;
        return false;
    }

    // ---- the reading, in code order -------------------------------------------------------------------------------

    private boolean condition(int id) {
        List<CleoDependencyScanner.OpDef> defs = tables.defs.get(id);
        return defs != null && defs.get(0).condition;
    }

    private void read(byte[] code, TreeSet<Integer> starts, Set<Integer> labels, Result r) {
        CleoDependencyScanner.Instruction in = new CleoDependencyScanner.Instruction();
        in.capture = true;
        Map<Integer, Integer> constants = new HashMap<Integer, Integer>();
        List<Group> groups = new ArrayList<Group>();
        List<int[]> calls = new ArrayList<int[]>();  // {offset, the constant argument or -1}
        Group open = null;
        int left = 0;
        int previousEnd = -1;
        for (int pc : starts) {
            tables.decodeOne(code, code.length, pc, in);
            // a jump target, or a gap in the code, starts a new block: no constant and no group carries over
            if (labels.contains(pc) || pc != previousEnd) {
                constants.clear();
                open = null;
                left = 0;
            }
            previousEnd = pc + in.length;
            if (in.id == OP_IF) {
                int n = in.count > 0 && isConstant(in.types[0]) ? in.values[0] : 0;
                open = new Group();
                open.or = n >= 21 && n <= 27;
                left = n >= 1 && n <= 7 ? n + 1 : (open.or ? n - 19 : 1);
                groups.add(open);
                continue;
            }
            boolean isCondition = condition(in.id);
            Atom atom = atomOf(in, pc, constants, r, calls);
            if (isCondition) {
                if (open == null || left <= 0) {
                    open = new Group();
                    groups.add(open);
                    left = 1;
                }
                open.atoms.add(atom != null ? atom : new Atom(Atom.OTHER, 0, null, in.negated, pc, ""));
                if (--left == 0)
                    open = null;
            } else {
                open = null;
                left = 0;
                if (atom != null) {
                    Group alone = new Group();
                    alone.atoms.add(atom);
                    groups.add(alone);
                }
            }
            track(in, constants);
        }
        // user32's key functions, when they are the script's only procedures
        boolean keyProcs = !r.procedures.isEmpty();
        for (String p : r.procedures)
            if (!p.equals("GetAsyncKeyState") && !p.equals("GetKeyState"))
                keyProcs = false;
        if (keyProcs) {
            for (int[] call : calls) {
                Group alone = new Group();
                if (call[1] >= 0x01 && call[1] <= 0xFE)
                    alone.atoms.add(new Atom(Atom.KEY, call[1], null, false, call[0], "user32"));
                else
                    alone.atoms.add(new Atom(Atom.UNKNOWN, 0, "user32: kode tombol dari variabel", false, call[0],
                            "user32"));
                groups.add(alone);
            }
        }
        for (String lib : r.libraries)
            if (!lib.equals("user32.dll") && !lib.equals("user32") && !lib.equals("cleo.asi")
                    && !lib.equals("modloader.asi") && !lib.equals("moonloader.asi")
                    && !lib.equals("kernel32.dll") && !lib.equals("kernel32")) {
                Group alone = new Group();
                alone.atoms.add(new Atom(Atom.UNKNOWN, 0, "library " + lib + " tidak ada di Android (skrip berhenti)",
                        false, 0, "0AA2"));
                groups.add(alone);
            }
        classify(groups, r);
    }

    private static boolean isConstant(int type) {
        return type == T_INT32 || type == T_INT8 || type == T_INT16;
    }

    private static boolean isVariable(int type) {
        return type == T_GLOBAL || type == T_LOCAL;
    }

    private static int varKey(int type, int index) {
        return (type << 16) | (index & 0xFFFF);
    }

    /** an int operand's value: a constant, or a variable a straight-line 0004 / 0006 set; null when not known */
    private static Integer intOf(CleoDependencyScanner.Instruction in, int i, Map<Integer, Integer> constants) {
        if (i >= in.count)
            return null;
        if (isConstant(in.types[i]))
            return in.values[i];
        if (isVariable(in.types[i]))
            return constants.get(varKey(in.types[i], in.values[i]));
        return null;
    }

    private static void track(CleoDependencyScanner.Instruction in, Map<Integer, Integer> constants) {
        if ((in.id == OP_SET_GLOBAL_INT || in.id == OP_SET_LOCAL_INT) && in.count == 2 && isVariable(in.types[0])
                && isConstant(in.types[1])) {
            constants.put(varKey(in.types[0], in.values[0]), in.values[1]);
            return;
        }
        if (in.id == OP_KEY || in.id == OP_KEY_JUST || in.id == OP_PAD || in.id == OP_PAD_JUST)
            return;  // they only read
        // anything else that names a variable may change it
        for (int i = 0; i < in.count; i++)
            if (isVariable(in.types[i]))
                constants.remove(varKey(in.types[i], in.values[i]));
    }

    private Atom atomOf(CleoDependencyScanner.Instruction in, int pc, Map<Integer, Integer> constants, Result r,
                        List<int[]> calls) {
        String via = CleoDependencyScanner.hex4(in.id);
        switch (in.id) {
            case OP_KEY:
            case OP_KEY_JUST: {
                Integer vk = intOf(in, 0, constants);
                if (vk == null)
                    return new Atom(Atom.UNKNOWN, 0, via + ": kode tombol dari variabel", in.negated, pc, via);
                if (vk < 0x01 || vk > 0xFE)
                    return null;
                return new Atom(Atom.KEY, vk, null, in.negated, pc, via);
            }
            case OP_PAD:
            case OP_PAD_JUST: {
                Integer pad = intOf(in, 0, constants), button = intOf(in, 1, constants);
                if (pad == null || button == null)
                    return new Atom(Atom.UNKNOWN, 0, via + ": tombol pad dari variabel", in.negated, pc, via);
                if (pad < 0 || pad > 1)
                    return null;
                if (button >= 0 && button <= 3)
                    return new Atom(Atom.STICK, button, null, in.negated, pc, via);
                if (button < 4 || button > 19 || ModControls.padName(button) == null)
                    return null;
                return new Atom(Atom.PAD, button, null, in.negated, pc, via);
            }
            case OP_CHEAT: {
                String word = in.count > 0 ? cheatWord(in.texts[0]) : null;
                return word == null ? null : new Atom(Atom.CHEAT, 0, word, in.negated, pc, via);
            }
            case OP_STICKS:
                return new Atom(Atom.STICK, 0, null, false, pc, via);
            case OP_READ_MEMORY: {
                Integer address = intOf(in, 0, constants);
                if (address == null)
                    return null;
                int vk = KeyboardMemory.vkAt(address);
                return vk > 0 ? new Atom(Atom.KEY, vk, null, false, pc, via) : null;
            }
            case OP_LOAD_LIBRARY:
                if (in.count > 0 && in.texts[0] != null)
                    r.libraries.add(baseName(in.texts[0]).toLowerCase(Locale.ROOT));
                return null;
            case OP_GET_PROC:
                if (in.count > 0 && in.texts[0] != null)
                    r.procedures.add(in.texts[0]);
                return null;
            case OP_CALL:
            case OP_CALL_RETURN: {
                // address, argument count, pop, the arguments...: one argument, pop 0 (stdcall)
                Integer count = intOf(in, 1, constants), pop = intOf(in, 2, constants);
                if (count != null && count == 1 && pop != null && pop == 0 && in.count >= 4) {
                    Integer vk = intOf(in, 3, constants);
                    calls.add(new int[]{pc, vk == null ? -1 : vk});
                }
                return null;
            }
            default:
                return null;
        }
    }

    private static String baseName(String path) {
        int at = Math.max(path.lastIndexOf('\\'), path.lastIndexOf('/'));
        return at >= 0 ? path.substring(at + 1) : path;
    }

    /** the game keeps 29 typed characters, A-Z and 0-9 (ModControls.shortcut's rule) */
    static String cheatWord(String text) {
        if (text == null)
            return null;
        String word = text.trim().toUpperCase(Locale.ROOT);
        return word.matches("[A-Z0-9]{1,29}") ? word : null;
    }

    // ---- the classes -------------------------------------------------------------------------------------------------

    private static final class Seen {
        Kind kind;
        String value;
        int offset;
        String via;
        boolean positive;
    }

    private static int rankOf(Kind kind) {
        switch (kind) {
            case CHEAT: return 0;
            case COMBINATION: return 1;
            case ACTIVATION: return 2;
            case CONTEXTUAL: return 3;
            case CONTROLS: return 4;
            default: return 5;
        }
    }

    private static void classify(List<Group> groups, Result r) {
        Map<String, Seen> found = new LinkedHashMap<String, Seen>();
        List<Atom> singles = new ArrayList<Atom>();
        Set<Integer> positiveKeys = new HashSet<Integer>();
        boolean cheatOrCombo = false;
        for (Group g : groups) {
            List<Integer> keys = new ArrayList<Integer>(), pads = new ArrayList<Integer>();
            int others = 0, firstKey = -1, firstPad = -1;
            String keyVia = "";
            for (Atom a : g.atoms) {
                switch (a.type) {
                    case Atom.CHEAT:
                        // 8ADC waits for a full typed word (e.g. DBALL). It is not a key-release poll.
                        put(found, Kind.CHEAT, "cheat:" + a.word, a.offset, a.via, true);
                        cheatOrCombo = true;
                        break;
                    case Atom.KEY:
                        if (a.negated) {
                            put(found, Kind.CONTROLS, keyValue(a.code), a.offset, a.via, false);
                        } else {
                            keys.add(a.code);
                            positiveKeys.add(a.code);
                            if (firstKey < 0) {
                                firstKey = a.offset;
                                keyVia = a.via;
                            }
                        }
                        break;
                    case Atom.PAD:
                        if (a.negated)
                            put(found, Kind.CONTROLS, "pad:" + ModControls.padName(a.code), a.offset, a.via, false);
                        else {
                            pads.add(a.code);
                            if (firstPad < 0)
                                firstPad = a.offset;
                        }
                        break;
                    case Atom.STICK:
                        put(found, Kind.CONTROLS, "analog", a.offset, a.via, !a.negated);
                        break;
                    case Atom.UNKNOWN:
                        put(found, Kind.UNRESOLVED, a.word, a.offset, a.via, true);
                        break;
                    default:
                        others++;
                }
            }
            if (!g.or && keys.size() >= 2) {
                String combo = CleoAutoScanner.combo(keys, false);
                if (combo != null) {
                    put(found, Kind.COMBINATION, combo, firstKey, keyVia, true);
                    cheatOrCombo = true;
                }
            } else if (!g.or && keys.size() == 1 && (others > 0 || !pads.isEmpty())) {
                put(found, Kind.CONTEXTUAL, keyValue(keys.get(0)), firstKey, keyVia, true);
            } else {
                for (Atom a : g.atoms)
                    if (a.type == Atom.KEY && !a.negated)
                        singles.add(a);
            }
            if (!g.or && pads.size() >= 2) {
                String combo = CleoAutoScanner.combo(pads, true);
                if (combo != null) {
                    put(found, Kind.COMBINATION, combo, firstPad, "00E1", true);
                    cheatOrCombo = true;
                }
            } else {
                for (Atom a : g.atoms)
                    if (a.type == Atom.PAD && !a.negated)
                        put(found, Kind.CONTROLS, "pad:" + ModControls.padName(a.code), a.offset, a.via, true);
            }
        }
        // the single keys: the script's switch when it has nothing else and only one or two of them
        Set<Integer> switches = new LinkedHashSet<Integer>();
        for (Atom a : singles)
            if (!CleoAutoScanner.noiseKey(a.code))
                switches.add(a.code);
        boolean activation = !cheatOrCombo && !switches.isEmpty() && switches.size() <= 2;
        for (Atom a : singles) {
            boolean on = activation && !CleoAutoScanner.noiseKey(a.code);
            put(found, on ? Kind.ACTIVATION : Kind.CONTROLS, keyValue(a.code), a.offset, a.via, true);
        }
        List<Seen> all = new ArrayList<Seen>(found.values());
        Collections.sort(all, (a, b) -> rankOf(a.kind) != rankOf(b.kind) ? Integer.compare(rankOf(a.kind),
                rankOf(b.kind)) : Integer.compare(a.offset, b.offset));
        for (Seen s : all) {
            if (r.findings.size() >= MAX_FINDINGS)
                break;
            r.findings.add(new Finding(s.kind, s.value, s.offset, s.via, !s.positive));
        }
    }

    private static String keyValue(int vk) {
        return CleoAutoScanner.combo(Collections.singletonList(vk), false);
    }

    /** one value once, in its strongest class (CHEAT .. UNRESOLVED); a positive test outweighs a negated one */
    private static void put(Map<String, Seen> found, Kind kind, String value, int offset, String via,
                            boolean positive) {
        if (value == null)
            return;
        String key = (kind == Kind.UNRESOLVED ? "?" : "") + value;
        Seen s = found.get(key);
        if (s == null) {
            s = new Seen();
            s.kind = kind;
            s.value = value;
            s.offset = offset;
            s.via = via;
            s.positive = positive;
            found.put(key, s);
            return;
        }
        if (rankOf(kind) < rankOf(s.kind)) {
            s.kind = kind;
            s.via = via;
        }
        s.offset = Math.min(s.offset, offset);
        s.positive |= positive;
    }

    // ---- CPad's keyboard states (port/linux/platform/pc_keyboard_mirror.h, the same table) -------------------------

    static final class KeyboardMemory {
        static final int TEMP = 0xB72CB0, OLD = 0xB72F20, NEW = 0xB73190, SIZE = 0x270;
        static final int FUNC_FIELDS = 12, ASCII_BASE = 12, NAMED_BASE = 268, FIELDS = 312;
        /** Pad.h's named fields after kAscii, in order: their virtual keys (0: none) */
        static final int[] NAMED = {0x1B, 0x2D, 0x2E, 0x24, 0x23, 0x21, 0x22, 0x26, 0x28, 0x25, 0x27, 0x91, 0x13,
                0x90, 0x6F, 0x6A, 0x6D, 0x6B, 0, 0x6E, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x60, 0x08,
                0x09, 0x14, 0x0D, 0xA0, 0xA1, 0, 0xA2, 0xA3, 0xA4, 0xA5, 0x5B, 0x5C, 0x5D};

        static int asciiToVk(int c) {
            if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
                return c;
            switch (c) {
                case ' ': return 0x20;
                case ';': return 0xBA;
                case '=': return 0xBB;
                case ',': return 0xBC;
                case '-': return 0xBD;
                case '.': return 0xBE;
                case '/': return 0xBF;
                case '`': return 0xC0;
                case '[': return 0xDB;
                case '\\': return 0xDC;
                case ']': return 0xDD;
                case '\'': return 0xDE;
                default: return 0;
            }
        }

        static int vkAtField(int field) {
            if (field < 0 || field >= FIELDS)
                return 0;
            if (field < FUNC_FIELDS)
                return 0x70 + field;
            if (field < NAMED_BASE)
                return asciiToVk(field - ASCII_BASE);
            return NAMED[field - NAMED_BASE];
        }

        /** the key a read at a PC address of one of the three states is, 0 when none */
        static int vkAt(int address) {
            long a = address & 0xFFFFFFFFL;
            for (int base : new int[]{TEMP, OLD, NEW})
                if (a >= base && a < base + SIZE)
                    return vkAtField((int) (a - base) / 2);
            return 0;
        }

        private KeyboardMemory() {
        }
    }

    static List<String> values(List<Finding> findings) {
        List<String> out = new ArrayList<String>();
        for (Finding f : findings)
            out.add(f.value);
        return out;
    }
}
