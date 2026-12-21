package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.TreeMap;

/**
 * v1.1.0 (55) P05b: the Automatic CLEO Dependency Scanner. The launcher's copy of cleo_script_walker.h (the same
 * metadata walk from offset 0 along the jump targets, the same reasons; tests/fixtures/cleo_walker_cases.txt holds
 * both to one answer), and the verdict of each script against what THIS build runs (the cleo_ext_registry.tsv asset,
 * generated from cleo.cpp and cleo_ext_status.def, so the launcher cannot claim more than the game does).
 * Static: it never runs a script and its verdict is never shown as a runtime result. Pure Java: host-tested; the
 * launcher runs it on its background executor, never on the UI thread.
 */
final class CleoDependencyScanner {
    static final String TABLE_ASSET = "cleo_opcode_table.tsv";
    static final String REGISTRY_ASSET = "cleo_ext_registry.tsv";
    static final int MAX_BYTES = 4 << 20;
    static final int MAX_INSTRUCTIONS = 400000;
    static final int MAX_LIST_OPERANDS = 64;
    static final int CACHE_ENTRIES = 512;

    /** One definition of a command (cleo_opcode_table.tsv). */
    static final class OpDef {
        final int id;
        final String ext;
        final int operands;
        final int argsAt;
        final int labels;
        final boolean condition;
        final String name;

        OpDef(int id, String ext, int operands, int argsAt, int labels, boolean condition, String name) {
            this.id = id;
            this.ext = ext;
            this.operands = operands;
            this.argsAt = argsAt;
            this.labels = labels;
            this.condition = condition;
            this.name = name;
        }
    }

    /** What this build does with one command (cleo_ext_registry.tsv). */
    static final class Entry {
        final int id;
        final String ext;
        final String status;  // BUILTIN, NATIVE, TRANSLATED, EMULATED, UNSUPPORTED, AMBIGUOUS
        final String context;
        final String note;

        Entry(int id, String ext, String status, String context, String note) {
            this.id = id;
            this.ext = ext;
            this.status = status;
            this.context = context;
            this.note = note;
        }

        boolean runs() {
            return status.equals("BUILTIN") || status.equals("NATIVE") || status.equals("TRANSLATED")
                    || status.equals("EMULATED");
        }
    }

    static final class Use {
        final int id;
        int count;
        final int first;

        Use(int id, int first) {
            this.id = id;
            this.first = first;
        }
    }

    static final class Walk {
        boolean complete;
        String reason = "";
        int offset = -1;
        int instructions;
        boolean decrypted;
        final List<Use> uses = new ArrayList<Use>();

        /** The answer in the words of the shared fixture. */
        String describe() {
            if (!complete)
                return "incomplete " + reason + "@" + offset;
            StringBuilder b = new StringBuilder("complete uses=");
            for (int i = 0; i < uses.size(); i++)
                b.append(i == 0 ? "" : ",").append(hex4(uses.get(i).id)).append(':').append(uses.get(i).count);
            if (decrypted)
                b.append(" decrypted");
            return b.toString();
        }
    }

    enum Verdict {
        POTENTIALLY_COMPATIBLE("POTENTIALLY COMPATIBLE"),
        NATIVE_PARTIAL("NATIVE PARTIAL"),
        UNSUPPORTED_COMMAND_DETECTED("UNSUPPORTED COMMAND DETECTED"),
        ANALYSIS_INCOMPLETE("ANALYSIS INCOMPLETE"),
        DISABLED("DISABLED");

        final String label;

        Verdict(String label) {
            this.label = label;
        }
    }

    static final class Report {
        final Walk walk;
        final Verdict verdict;
        int vanilla, cleo, cleoPlus, newOpcodes, shared, unsupported, ambiguous;
        /** "0E03 PERLIN_NOISE (CLEO+): not_implemented" for each command this build does not run. */
        final List<String> missing = new ArrayList<String>();
        /** "0D52 DRAW_TEMPORARY_LIGHT (NewOpcodes): TRANSLATED" for each extension command it runs. */
        final List<String> extensions = new ArrayList<String>();

        Report(Walk walk, Verdict verdict) {
            this.walk = walk;
            this.verdict = verdict;
        }

        String line() {
            if (verdict == Verdict.ANALYSIS_INCOMPLETE)
                return verdict.label + " (" + walk.reason + " @0x" + Integer.toHexString(walk.offset).toUpperCase(
                        Locale.ROOT) + (walk.decrypted ? ", didekripsi" : "") + ")";
            StringBuilder b = new StringBuilder(verdict.label);
            b.append(" \u00b7 vanilla ").append(vanilla).append(" \u00b7 CLEO ").append(cleo);
            if (cleoPlus + newOpcodes + shared > 0)
                b.append(" \u00b7 CLEO+ ").append(cleoPlus).append(" \u00b7 NewOpcodes ").append(newOpcodes)
                        .append(" \u00b7 bersama ").append(shared);
            if (unsupported + ambiguous > 0)
                b.append(" \u00b7 tidak didukung ").append(unsupported + ambiguous).append(": ")
                        .append(join(missing, 3));
            return b.toString();
        }
    }

    final Map<Integer, List<OpDef>> defs = new HashMap<Integer, List<OpDef>>();
    final Map<Integer, List<Entry>> registry = new HashMap<Integer, List<Entry>>();
    /** sha-256 of both assets: a cached verdict made with another registry is never reused. */
    final String version;
    private final Map<String, Report> cache = Collections.synchronizedMap(
            new LinkedHashMap<String, Report>(64, 0.75f, true) {
                @Override
                protected boolean removeEldestEntry(Map.Entry<String, Report> eldest) {
                    return size() > CACHE_ENTRIES;
                }
            });

    private CleoDependencyScanner(String version) {
        this.version = version;
    }

    static CleoDependencyScanner parse(String tableTsv, String registryTsv) {
        CleoDependencyScanner s = new CleoDependencyScanner(sha256Hex(
                (tableTsv + "\u0000" + registryTsv).getBytes(StandardCharsets.UTF_8)));
        for (String line : tableTsv.split("\n")) {
            String[] f = line.replace("\r", "").split("\t", -1);
            if (line.startsWith("#") || f.length != 7)
                continue;
            OpDef d = new OpDef(Integer.parseInt(f[0], 16), f[1], Integer.parseInt(f[2]), Integer.parseInt(f[3]),
                    Integer.parseInt(f[4], 16), f[5].equals("1"), f[6]);
            s.defs.computeIfAbsent(d.id, k -> new ArrayList<OpDef>()).add(d);
        }
        for (String line : registryTsv.split("\n")) {
            String[] f = line.replace("\r", "").split("\t", -1);
            if (line.startsWith("#") || f.length != 5)
                continue;
            Entry e = new Entry(Integer.parseInt(f[0], 16), f[1], f[2], f[3], f[4]);
            s.registry.computeIfAbsent(e.id, k -> new ArrayList<Entry>()).add(e);
        }
        return s;
    }

    /** the two assets of the APK (GateActivity opens them; this class stays free of Android types) */
    static CleoDependencyScanner fromStreams(InputStream table, InputStream registry) throws IOException {
        return parse(readAll(table), readAll(registry));
    }

    // ---- the walker (cleo_script_walker.h) ----------------------------------------------------------------------

    private static final int[] OPERAND_BYTES = {0, 4, 2, 2, 1, 2, 4, 6, 6, 8, 2, 2, 6, 6, -2, 16, 2, 2, 6, 6};

    static final class Instruction {
        int id;
        int length;
        final List<Long> targets = new ArrayList<Long>();
        String why = "";
        // v1.1.0 (56) P03: the operands, when capture is set (CleoInputAnalyzer); the dependency walk leaves it off
        static final int MAX_OPERANDS = 40;
        boolean capture;
        boolean negated;   // the opcode's 0x8000 bit (8AB0 is 0AB0 negated: id = raw & 0x7FFF)
        int count;         // operands captured (a list's items each one, its 0 terminator none)
        final int[] types = new int[MAX_OPERANDS];
        final int[] values = new int[MAX_OPERANDS];  // an int / int8 / int16 operand; a float's bits; a variable's index
        final String[] texts = new String[MAX_OPERANDS];  // a string operand, else null
    }

    private static void capture(byte[] code, int at, int type, int bytes, Instruction out) {
        if (out.count >= Instruction.MAX_OPERANDS)
            return;
        int i = out.count++;
        out.types[i] = type;
        out.texts[i] = null;
        int value = 0;
        if (type == 0x01 || type == 0x06)
            value = i32(code, at + 1);
        else if (type == 0x04)
            value = code[at + 1];
        else if (type == 0x05)
            value = (short) ((code[at + 1] & 0xFF) | ((code[at + 2] & 0xFF) << 8));
        else if (bytes >= 2 && type != 0x09 && type != 0x0E && type != 0x0F)
            value = (code[at + 1] & 0xFF) | ((code[at + 2] & 0xFF) << 8);  // a variable's (or array's) index
        out.values[i] = value;
        int from = -1, length = 0;
        if (type == 0x09 || type == 0x0F) {
            from = at + 1;
            length = bytes;
        } else if (type == 0x0E) {
            from = at + 2;
            length = bytes - 1;
        }
        if (from >= 0) {
            StringBuilder b = new StringBuilder();
            for (int k = 0; k < length && code[from + k] != 0; k++)
                b.append((char) (code[from + k] & 0xFF));
            out.texts[i] = b.toString();
        }
    }

    boolean decodeOne(byte[] code, int size, int pc, Instruction out) {
        out.targets.clear();
        if (pc + 2 > size) {
            out.why = "truncated";
            return false;
        }
        int raw = (code[pc] & 0xFF) | ((code[pc + 1] & 0xFF) << 8);
        out.id = raw & 0x7FFF;
        out.negated = (raw & 0x8000) != 0;
        out.count = 0;
        List<OpDef> list = defs.get(out.id);
        if (list == null) {
            out.why = "unknown_opcode";
            return false;
        }
        OpDef def = list.get(0);
        for (OpDef other : list)
            if (other.operands != def.operands || other.argsAt != def.argsAt || other.labels != def.labels) {
                out.why = "ambiguous_layout";
                return false;
            }
        int at = pc + 2;
        for (int operand = 0; operand < def.operands; operand++) {
            boolean isList = operand == def.argsAt;
            for (int item = 0;; item++) {
                if (at >= size) {
                    out.why = "truncated";
                    return false;
                }
                int type = code[at] & 0xFF;
                if (isList && type == 0) {
                    at++;
                    break;
                }
                if (isList && item >= MAX_LIST_OPERANDS) {
                    out.why = "bad_operand";
                    return false;
                }
                int bytes = type < OPERAND_BYTES.length ? OPERAND_BYTES[type] : -1;
                if (bytes == -2) {
                    if (at + 1 >= size) {
                        out.why = "truncated";
                        return false;
                    }
                    bytes = 1 + (code[at + 1] & 0xFF);
                }
                if (bytes <= 0) {
                    out.why = "bad_operand";
                    return false;
                }
                if ((long) at + 1 + bytes > size) {
                    out.why = "truncated";
                    return false;
                }
                if (!isList && operand < 32 && ((def.labels >>> operand) & 1) != 0) {
                    if (type != 0x01 && type != 0x04 && type != 0x05) {
                        out.why = "computed_jump";
                        return false;
                    }
                    long value;
                    if (type == 0x01)
                        value = (code[at + 1] & 0xFF) | ((code[at + 2] & 0xFF) << 8) | ((code[at + 3] & 0xFF) << 16)
                                | ((code[at + 4] & 0xFF) << 24);
                    else if (type == 0x05)
                        value = (short) ((code[at + 1] & 0xFF) | ((code[at + 2] & 0xFF) << 8));
                    else
                        value = code[at + 1];
                    out.targets.add(value);
                }
                if (out.capture)
                    capture(code, at, type, bytes, out);
                at += 1 + bytes;
                if (!isList)
                    break;
            }
        }
        out.length = at - pc;
        return true;
    }

    static boolean dataLabel(int id) {
        return id == 0x0AC6;  // GET_LABEL_POINTER: the address of data, never code
    }

    static boolean endsFlow(int id) {
        return id == 0x0002 || id == 0x004E || id == 0x0051 || id == 0x0A93 || id == 0x0AB2 || id == 0x2002
                || id == 0x2003;
    }

    Walk walk(byte[] data) {
        Walk r = new Walk();
        int size = data == null ? 0 : data.length;
        if (size == 0) {
            r.reason = "empty";
            r.offset = 0;
            return r;
        }
        if (size > MAX_BYTES) {
            r.reason = "too_large";
            r.offset = 0;
            return r;
        }
        byte[] code = Arrays.copyOf(data, size);
        r.decrypted = tryDecryptFyp(code);
        byte[] mark = new byte[size];
        ArrayList<Integer> todo = new ArrayList<Integer>();
        TreeMap<Integer, Use> uses = new TreeMap<Integer, Use>();
        todo.add(0);
        Instruction in = new Instruction();
        while (!todo.isEmpty()) {
            int pc = todo.remove(todo.size() - 1);
            while (pc < size) {
                if (mark[pc] == 1)
                    break;
                if (mark[pc] == 2) {
                    r.reason = "jump_into_instruction";
                    r.offset = pc;
                    return r;
                }
                if (++r.instructions > MAX_INSTRUCTIONS) {
                    r.reason = "too_many_instructions";
                    r.offset = pc;
                    return r;
                }
                if (!decodeOne(code, size, pc, in)) {
                    r.reason = in.why;
                    r.offset = pc;
                    return r;
                }
                for (int i = pc; i < pc + in.length; i++)
                    if (mark[i] != 0) {
                        r.reason = "jump_into_instruction";
                        r.offset = i;
                        return r;
                    }
                mark[pc] = 1;
                for (int i = pc + 1; i < pc + in.length; i++)
                    mark[i] = 2;
                Use u = uses.get(in.id);
                if (u == null)
                    uses.put(in.id, u = new Use(in.id, pc));
                u.count++;
                for (long t : in.targets) {
                    long target = t < 0 ? -t : t;
                    if (target >= size) {
                        r.reason = "jump_outside";
                        r.offset = pc;
                        return r;
                    }
                    if (!dataLabel(in.id))
                        todo.add((int) target);
                }
                if (endsFlow(in.id))
                    break;
                pc += in.length;
            }
        }
        r.complete = true;
        r.uses.addAll(uses.values());
        return r;
    }

    // ---- FYP decryption (cleo_cryptor.h TryDecryptFyp; cleo.cpp decrypts the same way before running it) ---------

    private static final int FYP_HEADER = 15, FYP_KEY = 16, FYP_STUB = 204;
    private static final int[] HDR_PREFIX = {0x07, 0x00, 0x03, 0x00, 0x00, 0x01};
    private static final int[] HDR_SUFFIX = {0x50, 0x00, 0x03, 0x00, 0x00};
    private static final int[] STUB0 = {0x9F, 0x0A, 0x03, 0x00, 0x00, 0x0A, 0x00, 0x03, 0x00, 0x00, 0x04, 0x10, 0x8D,
            0x0A, 0x03, 0x00, 0x00, 0x04, 0x04, 0x04, 0x00, 0x03, 0x00, 0x00, 0x85, 0x00, 0x03, 0x01, 0x00, 0x03, 0x00,
            0x00, 0x0E, 0x00, 0x03, 0x00, 0x00, 0x01, 0xF1, 0xFF, 0xFF, 0xFF, 0x0E, 0x00, 0x03, 0x01, 0x00, 0x01};
    private static final int[] STUB1 = {0x06, 0x00, 0x03, 0x02, 0x00, 0x04, 0x00, 0x85, 0x00, 0x03, 0x03, 0x00, 0x03,
            0x02, 0x00, 0x16, 0x00, 0x03, 0x03, 0x00, 0x05, 0x10, 0x00, 0x12, 0x00, 0x03, 0x03, 0x00, 0x05, 0x10, 0x00,
            0x85, 0x00, 0x03, 0x04, 0x00, 0x03, 0x02, 0x00, 0x62, 0x00, 0x03, 0x04, 0x00, 0x03, 0x03, 0x00, 0x5A, 0x00,
            0x03, 0x04, 0x00, 0x03, 0x01, 0x00, 0x8D, 0x0A, 0x03, 0x04, 0x00, 0x04, 0x01, 0x04, 0x00, 0x03, 0x04, 0x00,
            0x85, 0x00, 0x03, 0x05, 0x00, 0x03, 0x00, 0x00, 0x5A, 0x00, 0x03, 0x05, 0x00, 0x03, 0x02, 0x00, 0x8D, 0x0A,
            0x03, 0x05, 0x00, 0x04, 0x01, 0x04, 0x00, 0x03, 0x06, 0x00, 0x12, 0x0B, 0x03, 0x06, 0x00, 0x03, 0x04, 0x00,
            0x03, 0x06, 0x00, 0x8C, 0x0A, 0x03, 0x05, 0x00, 0x04, 0x01, 0x03, 0x06, 0x00, 0x04, 0x00, 0x06, 0x00, 0x03,
            0x06, 0x00, 0x01};
    private static final int[] STUB2 = {0x0A, 0x00, 0x03, 0x02, 0x00, 0x04, 0x01, 0x19, 0x00, 0x03, 0x02, 0x00};
    private static final int[] STUB3 = {0x4D, 0x00, 0x03, 0x06, 0x00, 0x51, 0x00};
    private static final int[] JUMP_TO_BODY = {0x02, 0x00, 0x01, 0xF1, 0xFF, 0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0};

    private static boolean same(byte[] b, int at, int[] want) {
        if (at < 0 || at + want.length > b.length)
            return false;
        for (int i = 0; i < want.length; i++)
            if ((b[at + i] & 0xFF) != want[i])
                return false;
        return true;
    }

    private static int i32(byte[] b, int at) {
        return (b[at] & 0xFF) | ((b[at + 1] & 0xFF) << 8) | ((b[at + 2] & 0xFF) << 16) | ((b[at + 3] & 0xFF) << 24);
    }

    static boolean tryDecryptFyp(byte[] buf) {
        int size = buf.length;
        if (size < FYP_HEADER + 1 + FYP_KEY + FYP_STUB || !same(buf, 0, HDR_PREFIX) || !same(buf, 10, HDR_SUFFIX))
            return false;
        int negStub = i32(buf, 6);
        if (negStub >= 0)
            return false;
        long stubOff = -(long) negStub;
        if (stubOff < FYP_HEADER + 1 + FYP_KEY || stubOff > size || size - stubOff < FYP_STUB)
            return false;
        int stub = (int) stubOff;
        int keyOff = stub - FYP_KEY;
        int bodyLen = keyOff - FYP_HEADER;
        if (bodyLen <= 0)
            return false;
        if (!same(buf, stub, STUB0) || i32(buf, stub + 48) != -keyOff || !same(buf, stub + 52, STUB1)
                || i32(buf, stub + 176) != -(stub + 59) || !same(buf, stub + 180, STUB2)
                || (buf[stub + 192] & 0xFF) != 0x01 || i32(buf, stub + 193) != bodyLen - 1
                || !same(buf, stub + 197, STUB3))
            return false;
        byte[] key = Arrays.copyOfRange(buf, keyOff, keyOff + FYP_KEY);
        for (int i = 0; i < bodyLen; i++)
            buf[FYP_HEADER + i] ^= key[i & 15];
        for (int i = 0; i < FYP_HEADER; i++)
            buf[i] = (byte) JUMP_TO_BODY[i];
        return true;
    }

    // ---- the verdict --------------------------------------------------------------------------------------------

    Report analyse(byte[] data) {
        Walk w = walk(data);
        if (!w.complete)
            return new Report(w, Verdict.ANALYSIS_INCOMPLETE);
        int vanilla = 0, cleo = 0, plus = 0, newOps = 0, shared = 0, unsupported = 0, ambiguous = 0;
        List<String> missing = new ArrayList<String>();
        List<String> ext = new ArrayList<String>();
        for (Use u : w.uses) {
            if (u.id < 0x0A8C) {  // the game's own interpreter (script.cpp sends 0A8C and up to cleo.cpp)
                vanilla++;
                continue;
            }
            List<Entry> rows = registry.get(u.id);
            String name = nameOf(u.id);
            if (rows == null) {
                unsupported++;
                missing.add(hex4(u.id) + " " + name + " (" + extsOf(u.id) + "): tidak ada di build ini");
                continue;
            }
            Entry e = rows.get(0);
            if (e.status.equals("AMBIGUOUS")) {
                ambiguous++;
                missing.add(hex4(u.id) + " " + name + " (CLEO+/NewOpcodes): ambigu");
                continue;
            }
            if (!e.runs()) {
                unsupported++;
                missing.add(hex4(u.id) + " " + name + " (" + e.ext + "): " + e.note);
                continue;
            }
            if (e.status.equals("BUILTIN"))
                cleo++;
            else {
                if (rows.size() > 1)
                    shared++;
                else if (e.ext.equals("CLEO+"))
                    plus++;
                else
                    newOps++;
                ext.add(hex4(u.id) + " " + name + " (" + (rows.size() > 1 ? "CLEO+/NewOpcodes" : e.ext) + "): "
                        + e.status);
            }
        }
        Verdict v = unsupported + ambiguous > 0 ? Verdict.UNSUPPORTED_COMMAND_DETECTED
                : (plus + newOps + shared > 0 ? Verdict.NATIVE_PARTIAL : Verdict.POTENTIALLY_COMPATIBLE);
        Report r = new Report(w, v);
        r.vanilla = vanilla;
        r.cleo = cleo;
        r.cleoPlus = plus;
        r.newOpcodes = newOps;
        r.shared = shared;
        r.unsupported = unsupported;
        r.ambiguous = ambiguous;
        r.missing.addAll(missing);
        r.extensions.addAll(ext);
        return r;
    }

    /**
     * A script file, cached by (installation, profile, registry version, path, size, mtime, sha-256): an edited file,
     * another profile or a new build's registry is analysed again.
     */
    Report analyse(File file, String installationId, String profile) {
        String sha = PluginScanner.sha256(file);
        String key = installationId + "\u0000" + profile + "\u0000" + version + "\u0000" + file.getAbsolutePath()
                + "\u0000" + file.length() + "\u0000" + file.lastModified() + "\u0000" + sha;
        Report cached = cache.get(key);
        if (cached != null)
            return cached;
        byte[] data;
        try {
            data = file.length() > MAX_BYTES ? new byte[MAX_BYTES + 1] : readFile(file);
        } catch (IOException e) {
            Walk w = new Walk();
            w.reason = "unreadable";
            w.offset = 0;
            return new Report(w, Verdict.ANALYSIS_INCOMPLETE);
        }
        Report r = analyse(data);
        cache.put(key, r);
        return r;
    }

    int cacheSize() {
        return cache.size();
    }

    // ---- the registry's own counts (Plugin Manager, BUILT-IN SYSTEMS) -------------------------------------------

    /** "CLEO+ (kompatibel): 55 dari 318 perintah (native 32, translated 9, emulated 14)". */
    String extensionLine(String ext, String shown) {
        int total = 0, nat = 0, tr = 0, em = 0;
        for (List<Entry> rows : registry.values())
            for (Entry e : rows)
                if (e.ext.equals(ext)) {
                    total++;
                    if (e.status.equals("NATIVE"))
                        nat++;
                    else if (e.status.equals("TRANSLATED"))
                        tr++;
                    else if (e.status.equals("EMULATED"))
                        em++;
                }
        return shown + ": " + (nat + tr + em) + " dari " + total + " perintah (native " + nat + ", translated " + tr
                + ", emulated " + em + "; sisanya tidak didukung, belum diuji di HP)";
    }

    String nameOf(int id) {
        List<OpDef> list = defs.get(id);
        return list == null ? "?" : list.get(0).name;
    }

    String extsOf(int id) {
        List<OpDef> list = defs.get(id);
        if (list == null)
            return "tidak dikenal";
        StringBuilder b = new StringBuilder();
        for (OpDef d : list)
            b.append(b.length() == 0 ? "" : "/").append(d.ext);
        return b.toString();
    }

    // ---- helpers ------------------------------------------------------------------------------------------------

    static String hex4(int id) {
        return String.format(Locale.ROOT, "%04X", id);
    }

    static String join(List<String> items, int max) {
        StringBuilder b = new StringBuilder();
        for (int i = 0; i < items.size() && i < max; i++)
            b.append(i == 0 ? "" : "; ").append(items.get(i));
        if (items.size() > max)
            b.append("; +").append(items.size() - max);
        return b.toString();
    }

    static byte[] readFile(File file) throws IOException {
        try (InputStream in = new FileInputStream(file)) {
            return readBytes(in, MAX_BYTES + 1);
        }
    }

    static String readAll(InputStream in) throws IOException {
        try (InputStream s = in) {
            return new String(readBytes(s, 8 << 20), StandardCharsets.UTF_8);
        }
    }

    private static byte[] readBytes(InputStream in, int max) throws IOException {
        byte[] buf = new byte[8192];
        java.io.ByteArrayOutputStream out = new java.io.ByteArrayOutputStream();
        int n;
        while ((n = in.read(buf)) > 0 && out.size() <= max)
            out.write(buf, 0, n);
        return out.toByteArray();
    }

    static String sha256Hex(byte[] data) {
        try {
            byte[] d = MessageDigest.getInstance("SHA-256").digest(data);
            StringBuilder b = new StringBuilder();
            for (byte x : d)
                b.append(String.format(Locale.ROOT, "%02x", x & 0xFF));
            return b.toString();
        } catch (java.security.NoSuchAlgorithmException e) {
            throw new IllegalStateException(e);
        }
    }
}
