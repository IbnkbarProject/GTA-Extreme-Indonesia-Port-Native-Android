package mu.alma.gtasa.port;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;

/**
 * v1.1.0 (55) P10: the launcher's static look at a MoonLoader script (no Android classes: host-tested). Nothing is run:
 * a tokenizer that knows Lua's comments, strings and long brackets finds the literal requires, the names called, the
 * script_* metadata, and what this build cannot give (FFI, SA-MP, Win32/D3D), against the API table made from
 * moon_api.def (assets/moon_api.tsv, the runtime's own list). The best it says is POTENTIALLY COMPATIBLE: a static
 * look is never proof that a script runs (that is runtime_status.json's, from the last session).
 */
final class LuaScanner {
    static final String API_ASSET = "moon_api.tsv";
    static final int MAX_BYTES = 256 * 1024;  // moonloader.cpp refuses a script of 256 KiB or more

    enum Verdict {
        POTENTIALLY_COMPATIBLE("Potentially Compatible"),
        NEEDS_IMGUI("Butuh Lua ImGui (EKSPERIMENTAL)"),
        UNKNOWN_API("API tidak dikenal"),
        MISSING_MODULE("Modul tidak ditemukan"),
        UNSUPPORTED_DETECTED("Unsupported command detected"),
        ANALYSIS_INCOMPLETE("Analysis incomplete"),
        UNSUPPORTED_FILE("Tidak didukung");

        final String label;

        Verdict(String label) {
            this.label = label;
        }
    }

    static final class Api {
        final String name, group, impl, status, note;

        Api(String name, String group, String impl, String status, String note) {
            this.name = name;
            this.group = group;
            this.impl = impl;
            this.status = status;
            this.note = note;
        }

        boolean unsupported() {
            return "UNSUPPORTED".equals(status);
        }
    }

    static final class Report {
        Verdict verdict = Verdict.POTENTIALLY_COMPATIBLE;
        String name = "", author = "", version = "";
        final Set<String> requires = new LinkedHashSet<String>();
        final Set<String> used = new LinkedHashSet<String>();         // table names the script calls or reads
        final Set<String> partial = new LinkedHashSet<String>();      // of those, PARTIAL
        final Map<String, String> unsupported = new LinkedHashMap<String, String>();  // name -> reason
        final Set<String> unknown = new LinkedHashSet<String>();      // called, defined nowhere, not in the table
        final Set<String> missingModules = new LinkedHashSet<String>();
        final Set<String> events = new LinkedHashSet<String>();       // on* functions it defines (never called)
        boolean ffi, samp, win32, mimgui, imgui;
        String incomplete = "";

        /** one line for the list */
        String summary() {
            StringBuilder b = new StringBuilder(verdict.label);
            if (!incomplete.isEmpty())
                b.append(": ").append(incomplete);
            if (!unsupported.isEmpty())
                b.append(": ").append(join(unsupported.keySet(), 4));
            else if (!missingModules.isEmpty())
                b.append(": ").append(join(missingModules, 4));
            else if (!unknown.isEmpty())
                b.append(": ").append(join(unknown, 4));
            return b.toString();
        }

        /** the details, one finding per line (for the copied report and the detail view) */
        String details() {
            StringBuilder b = new StringBuilder();
            if (!name.isEmpty() || !author.isEmpty() || !version.isEmpty())
                b.append("Skrip: ").append(name.isEmpty() ? "-" : name).append(author.isEmpty() ? "" : " oleh " + author)
                        .append(version.isEmpty() ? "" : " v" + version).append('\n');
            if (!requires.isEmpty())
                b.append("require: ").append(join(requires, 50)).append('\n');
            for (Map.Entry<String, String> e : unsupported.entrySet())
                b.append("Tidak didukung: ").append(e.getKey()).append(" (").append(e.getValue()).append(")\n");
            if (!missingModules.isEmpty())
                b.append("Modul tidak ada di lib lokal atau moonloader/lib: ").append(join(missingModules, 50)).append('\n');
            if (!unknown.isEmpty())
                b.append("API tidak dikenal (akan error saat dipanggil): ").append(join(unknown, 50)).append('\n');
            if (!partial.isEmpty())
                b.append("Sebagian (lihat MOONLOADER_COMPATIBILITY): ").append(join(partial, 50)).append('\n');
            if (!events.isEmpty())
                b.append("Event tidak dipanggil di Android: ").append(join(events, 50)).append('\n');
            if (imgui)
                b.append("Memakai ImGui: hanya subset EKSPERIMENTAL, dan hanya bila sakelar Lua ImGui ON\n");
            if (!incomplete.isEmpty())
                b.append("Analisis tidak lengkap: ").append(incomplete).append('\n');
            b.append("Analisis statis: bukan bukti skrip berjalan.");
            return b.toString();
        }
    }

    // Lua 5.1's base and the libraries moonloader.cpp opens (string, table, math), and what the bootstrap defines
    private static final Set<String> STD = new HashSet<String>(Arrays.asList(
            "assert", "collectgarbage", "error", "getmetatable", "ipairs", "next", "pairs", "pcall", "print",
            "rawequal", "rawget", "rawset", "select", "setmetatable", "tonumber", "tostring", "type", "unpack",
            "xpcall", "gcinfo", "newproxy", "_G", "_VERSION", "string", "table", "math", "self", "arg",
            "PLAYER_HANDLE", "PLAYER_PED", "FCR_NONE", "FCR_BOLD", "FCR_ITALICS", "FCR_BORDER", "FCR_SHADOW",
            "FCR_UNDERLINE", "FCR_STRIKEOUT", "ALIGN_LEFT", "ALIGN_CENTER", "ALIGN_RIGHT", "true", "false", "nil"));
    // removed from every script's state by moonloader.cpp
    private static final Set<String> BLOCKED = new HashSet<String>(Arrays.asList(
            "dofile", "loadfile", "load", "loadstring", "coroutine", "getfenv", "setfenv", "module", "package",
            "debug"));
    // modules the bootstrap gives without a file in lib/
    private static final Set<String> BUILT_IN_MODULES = new HashSet<String>(Arrays.asList(
            "inicfg", "vkeys", "gtaind.ui", "imgui", "memory"));
    private static final Set<String> KEYWORDS = new HashSet<String>(Arrays.asList(
            "and", "break", "do", "else", "elseif", "end", "false", "for", "function", "if", "in", "local", "nil",
            "not", "or", "repeat", "return", "then", "true", "until", "while"));

    final Map<String, Api> api = new LinkedHashMap<String, Api>();

    /** the table (moon_api.tsv): name, group, impl, status, note ("-" for none); '#' lines are comments */
    static LuaScanner parse(String tsv) {
        LuaScanner s = new LuaScanner();
        for (String line : tsv.replace("\r", "").split("\n")) {
            if (line.isEmpty() || line.startsWith("#"))
                continue;
            String[] c = line.split("\t", -1);
            if (c.length != 5)
                throw new IllegalArgumentException("moon_api.tsv: " + line);
            s.api.put(c[0], new Api(c[0], c[1], c[2], c[3], c[4].equals("-") ? "" : c[4]));
        }
        if (s.api.isEmpty())
            throw new IllegalArgumentException("moon_api.tsv is empty");
        return s;
    }

    static LuaScanner fromStream(InputStream in) throws IOException {
        StringBuilder b = new StringBuilder();
        try (BufferedReader r = new BufferedReader(new InputStreamReader(in, StandardCharsets.UTF_8))) {
            String line;
            while ((line = r.readLine()) != null)
                b.append(line).append('\n');
        }
        return parse(b.toString());
    }

    /** a file in moonloader/: refused as the runtime refuses it (size, bytecode), else analysed */
    Report scan(File file, File moonloader) {
        return scan(file, moonloader, moonloader, null, "");
    }

    Report scan(File file, File moonloader, File shared, GameFolder.ModSettings settings, String prefix) {
        Report r = new Report();
        long size = file.length();
        if (size >= MAX_BYTES) {
            r.verdict = Verdict.UNSUPPORTED_FILE;
            r.incomplete = "256 KiB atau lebih";
            return r;
        }
        byte[] data = new byte[(int) size];
        try (FileInputStream in = new FileInputStream(file)) {
            int off = 0;
            while (off < data.length) {
                int n = in.read(data, off, data.length - off);
                if (n < 0)
                    break;
                off += n;
            }
            if (off != data.length)
                data = Arrays.copyOf(data, off);
        } catch (IOException e) {
            r.verdict = Verdict.ANALYSIS_INCOMPLETE;
            r.incomplete = "tidak terbaca";
            return r;
        }
        final File lib = new File(moonloader, "lib");
        File common = new File(shared, "lib");
        return scan(data, module -> {
            if (settings == null) return moduleExists(lib, module);
            if (!validModule(module)) return false;
            String rel = module.replace('.', '/');
            for (String suffix : new String[]{".lua", "/init.lua"}) {
                if (!settings.fileIgnored(prefix + "lib/" + rel + suffix) && new File(lib, rel + suffix).isFile())
                    return true;
            }
            return moduleExists(common, module);
        });
    }

    /** lib/a/b.lua or lib/a/b/init.lua, as the runtime's require looks (a valid dotted name only) */
    static boolean moduleExists(File lib, String module) {
        if (!validModule(module))
            return false;
        String rel = module.replace('.', '/');
        return new File(lib, rel + ".lua").isFile() || new File(lib, rel + "/init.lua").isFile();
    }

    static boolean validModule(String module) {
        if (module.isEmpty() || module.length() > 128 || module.startsWith(".") || module.endsWith(".")
                || module.contains(".."))
            return false;
        for (int i = 0; i < module.length(); i++) {
            char c = module.charAt(i);
            if (!(c == '.' || c == '_' || c == '-' || Character.isLetterOrDigit(c)) || c > 127)
                return false;
        }
        return true;
    }

    interface ModuleCheck {
        boolean exists(String module);
    }

    // ---- the tokenizer ------------------------------------------------------------------------------------------

    static final int NAME = 1, STRING = 2, NUMBER = 3, PUNCT = 4;

    static final class Token {
        final int kind;
        final String text;

        Token(int kind, String text) {
            this.kind = kind;
            this.text = text;
        }
    }

    /** the tokens of a Lua 5.1 source; a string or comment left open throws (the analysis is then incomplete) */
    static List<Token> tokens(String src) {
        List<Token> out = new ArrayList<Token>();
        int i = 0, n = src.length();
        if (src.startsWith("#"))  // a shebang line, as Lua skips it
            while (i < n && src.charAt(i) != '\n')
                i++;
        while (i < n) {
            char c = src.charAt(i);
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == 0x0b) {
                i++;
            } else if (c == '-' && i + 1 < n && src.charAt(i + 1) == '-') {
                i += 2;
                int level = longOpen(src, i);
                if (level >= 0) {
                    i = longClose(src, i + level + 2, level, "comment");
                } else {
                    while (i < n && src.charAt(i) != '\n')
                        i++;
                }
            } else if (c == '[' && longOpen(src, i) >= 0) {
                int level = longOpen(src, i);
                int start = i + level + 2;
                int end = longClose(src, start, level, "string");
                int body = start < n && src.charAt(start) == '\n' ? start + 1 : start;
                out.add(new Token(STRING, src.substring(Math.min(body, end - level - 2), end - level - 2)));
                i = end;
            } else if (c == '"' || c == '\'') {
                StringBuilder b = new StringBuilder();
                i++;
                while (true) {
                    if (i >= n || src.charAt(i) == '\n')
                        throw new IllegalArgumentException("string tidak ditutup");
                    char d = src.charAt(i);
                    if (d == c) {
                        i++;
                        break;
                    }
                    if (d == '\\' && i + 1 < n) {
                        char e = src.charAt(i + 1);
                        b.append(e == 'n' ? '\n' : e == 't' ? '\t' : e);
                        i += 2;
                        continue;
                    }
                    b.append(d);
                    i++;
                }
                out.add(new Token(STRING, b.toString()));
            } else if (Character.isLetter(c) || c == '_') {
                int s = i;
                while (i < n && (Character.isLetterOrDigit(src.charAt(i)) || src.charAt(i) == '_'))
                    i++;
                out.add(new Token(NAME, src.substring(s, i)));
            } else if (Character.isDigit(c) || (c == '.' && i + 1 < n && Character.isDigit(src.charAt(i + 1)))) {
                int s = i;
                while (i < n && (Character.isLetterOrDigit(src.charAt(i)) || src.charAt(i) == '.'
                        || ((src.charAt(i) == '-' || src.charAt(i) == '+') && (src.charAt(i - 1) == 'e'
                        || src.charAt(i - 1) == 'E') && !src.substring(s, i).startsWith("0x"))))
                    i++;
                out.add(new Token(NUMBER, src.substring(s, i)));
            } else {
                String three = i + 3 <= n ? src.substring(i, i + 3) : "";
                String two = i + 2 <= n ? src.substring(i, i + 2) : "";
                String p = three.equals("...") ? three
                        : (two.equals("..") || two.equals("==") || two.equals("~=") || two.equals("<=")
                        || two.equals(">=")) ? two : String.valueOf(c);
                out.add(new Token(PUNCT, p));
                i += p.length();
            }
        }
        return out;
    }

    /** the level of a long bracket opening at i ([[ = 0, [=[ = 1 ...), or -1 */
    private static int longOpen(String s, int i) {
        if (i >= s.length() || s.charAt(i) != '[')
            return -1;
        int j = i + 1;
        while (j < s.length() && s.charAt(j) == '=')
            j++;
        return j < s.length() && s.charAt(j) == '[' ? j - i - 1 : -1;
    }

    /** the index after the closing bracket of the given level */
    private static int longClose(String s, int from, int level, String what) {
        StringBuilder close = new StringBuilder("]");
        for (int k = 0; k < level; k++)
            close.append('=');
        close.append(']');
        int at = s.indexOf(close.toString(), from);
        if (at < 0)
            throw new IllegalArgumentException("long " + what + " tidak ditutup");
        return at + close.length();
    }

    // ---- the analysis -------------------------------------------------------------------------------------------

    Report scan(byte[] data, ModuleCheck modules) {
        Report r = new Report();
        int offset = data.length >= 3 && data[0] == (byte)0xef && data[1] == (byte)0xbb && data[2] == (byte)0xbf ? 3 : 0;
        if (data.length > offset && data[offset] == 0x1b) {
            r.verdict = Verdict.UNSUPPORTED_FILE;
            r.incomplete = "Lua bytecode";
            return r;
        }
        if (data.length >= MAX_BYTES) {
            r.verdict = Verdict.UNSUPPORTED_FILE;
            r.incomplete = "256 KiB atau lebih";
            return r;
        }
        List<Token> t;
        try {
            t = tokens(new String(data, offset, data.length - offset, StandardCharsets.ISO_8859_1));
        } catch (IllegalArgumentException e) {
            r.verdict = Verdict.ANALYSIS_INCOMPLETE;
            r.incomplete = e.getMessage();
            return r;
        }
        // the names the script itself defines (locals, parameters, loop names, globals it assigns, functions)
        Set<String> defined = new HashSet<String>();
        for (int i = 0; i < t.size(); i++) {
            Token k = t.get(i);
            if (k.kind != NAME)
                continue;
            boolean member = i > 0 && t.get(i - 1).kind == PUNCT && (t.get(i - 1).text.equals(".")
                    || t.get(i - 1).text.equals(":"));
            if (k.text.equals("function") && i + 1 < t.size() && t.get(i + 1).kind == NAME) {
                String fn = t.get(i + 1).text;
                boolean dotted = i + 2 < t.size() && t.get(i + 2).kind == PUNCT
                        && (t.get(i + 2).text.equals(".") || t.get(i + 2).text.equals(":"));
                if (!dotted) {
                    defined.add(fn);
                    if (fn.equals("onD3DPresent") && api.containsKey(fn))
                        use(r, api.get(fn));
                    else if (fn.length() > 2 && fn.startsWith("on") && Character.isUpperCase(fn.charAt(2)))
                        r.events.add(fn);
                }
            }
            if (k.text.equals("local") || k.text.equals("for")) {
                for (int j = i + 1; j < t.size(); j++) {
                    Token v = t.get(j);
                    if (v.kind == NAME && !KEYWORDS.contains(v.text))
                        defined.add(v.text);
                    else if (!(v.kind == PUNCT && v.text.equals(",")) && !(v.kind == NAME && v.text.equals("function")))
                        break;
                }
            }
            if (k.text.equals("function")) {  // parameters
                int j = i + 1;
                while (j < t.size() && !(t.get(j).kind == PUNCT && t.get(j).text.equals("(")))
                    j++;
                for (j = j + 1; j < t.size(); j++) {
                    Token v = t.get(j);
                    if (v.kind == PUNCT && v.text.equals(")"))
                        break;
                    if (v.kind == NAME)
                        defined.add(v.text);
                }
            }
            if (!member && !KEYWORDS.contains(k.text) && i + 1 < t.size() && t.get(i + 1).kind == PUNCT
                    && t.get(i + 1).text.equals("="))
                defined.add(k.text);  // a global the script assigns (a, b = ... too: the first name)
        }
        // the calls and reads, as dotted chains
        for (int i = 0; i < t.size(); i++) {
            Token k = t.get(i);
            if (k.kind != NAME || KEYWORDS.contains(k.text))
                continue;
            if (i > 0 && t.get(i - 1).kind == PUNCT && (t.get(i - 1).text.equals(".")
                    || t.get(i - 1).text.equals(":")))
                continue;  // a member, read with its chain
            if (i > 0 && t.get(i - 1).kind == NAME && t.get(i - 1).text.equals("function"))
                continue;  // a definition: function a.b:c() (its members are passed over as members)
            StringBuilder chain = new StringBuilder(k.text);
            int j = i + 1;
            while (j + 1 < t.size() && t.get(j).kind == PUNCT && t.get(j).text.equals(".")
                    && t.get(j + 1).kind == NAME) {
                chain.append('.').append(t.get(j + 1).text);
                j += 2;
            }
            boolean called = j < t.size() && ((t.get(j).kind == PUNCT && (t.get(j).text.equals("(")
                    || t.get(j).text.equals("{") || t.get(j).text.equals(":"))) || t.get(j).kind == STRING);
            String root = k.text;
            if (root.equals("require") && !defined.contains("require")) {
                Token arg = j < t.size() && t.get(j).kind == PUNCT && t.get(j).text.equals("(") && j + 1 < t.size()
                        ? t.get(j + 1) : j < t.size() ? t.get(j) : null;
                if (arg != null && arg.kind == STRING)
                    require(r, arg.text, modules);
                else
                    r.incomplete = r.incomplete.isEmpty() ? "require dengan nama yang bukan literal" : r.incomplete;
                continue;
            }
            if (root.startsWith("script_") && j < t.size()) {
                Token arg = t.get(j).kind == PUNCT && t.get(j).text.equals("(") && j + 1 < t.size() ? t.get(j + 1)
                        : t.get(j);
                if (arg.kind == STRING) {
                    if (root.equals("script_name"))
                        r.name = arg.text;
                    else if (root.equals("script_author") || root.equals("script_authors"))
                        r.author = arg.text;
                    else if (root.equals("script_version"))
                        r.version = arg.text;
                }
            }
            if (defined.contains(root) || STD.contains(root) || root.startsWith("VK_"))
                continue;
            if (root.equals("os") && chain.length() > 2 && !chain.toString().equals("os.clock")
                    && !chain.toString().equals("os.time")) {
                r.unsupported.put(root, "Hanya os.clock() dan os.time() tersedia di Android");
                continue;
            }
            if (BLOCKED.contains(root)) {
                r.unsupported.put(root, "tidak tersedia di sandbox Lua Android");
                continue;
            }
            Api a = api.get(chain.toString());
            if (a == null && chain.indexOf(".") > 0) {
                // the longest prefix the table knows (gtaind.addButton, samp.events, io)
                String c = chain.toString();
                while (a == null && c.lastIndexOf('.') > 0) {
                    c = c.substring(0, c.lastIndexOf('.'));
                    a = api.get(c);
                }
            }
            if (a != null) {
                use(r, a);
                continue;
            }
            if (root.startsWith("samp") || root.startsWith("sampev")) {
                r.samp = true;
                r.unsupported.put(root, "tidak ada SA-MP di Android");
            } else if (called) {
                r.unknown.add(chain.toString());
            }
        }
        decide(r);
        return r;
    }

    private void require(Report r, String module, ModuleCheck modules) {
        r.requires.add(module);
        String m = module.startsWith("lib.") ? module.substring(4) : module;
        if (m.equals("ffi"))
            r.ffi = true;
        if (m.equals("mimgui") || m.startsWith("mimgui."))
            r.mimgui = true;
        if (m.equals("imgui"))
            r.imgui = true;
        if (m.startsWith("samp.") || m.equals("samp") || m.startsWith("sampfuncs"))
            r.samp = true;
        if (m.startsWith("windows") || m.startsWith("winapi"))
            r.win32 = true;
        Api a = api.get(m);
        if (a != null) {
            use(r, a);
            return;
        }
        if (BUILT_IN_MODULES.contains(m))
            return;
        if (m.startsWith("ffi.") || m.startsWith("mimgui.") || m.startsWith("samp.") || m.equals("samp") || m.startsWith("sampfuncs")) {
            r.unsupported.put(module, m.startsWith("ffi.") ? "butuh LuaJIT FFI" : m.startsWith("mimgui.") ? "di luar subset mimgui"
                    : "tidak ada SA-MP di Android");
            return;
        }
        if (m.startsWith("windows") || m.startsWith("winapi")) {
            r.unsupported.put(module, "Win32 tidak ada di Android");
            return;
        }
        if (!validModule(m)) {
            r.unsupported.put(module, "nama modul tidak valid");
            return;
        }
        if (!modules.exists(m))
            r.missingModules.add(module);
    }

    private static void use(Report r, Api a) {
        r.used.add(a.name);
        if (a.unsupported()) {
            r.unsupported.put(a.name, a.note);
            if (a.name.equals("ffi"))
                r.ffi = true;
            else if (a.name.equals("mimgui"))
                r.mimgui = true;
            else if (a.name.startsWith("samp"))
                r.samp = true;
            else if (a.group.equals("memory") || a.group.equals("render") || a.name.startsWith("onWindow")
                    || a.name.startsWith("onD3D"))
                r.win32 = true;
        } else if ("PARTIAL".equals(a.status)) {
            r.partial.add(a.name);
            if (a.name.equals("imgui") || a.name.equals("mimgui"))
                r.imgui = true;
        }
    }

    private static void decide(Report r) {
        if (!r.unsupported.isEmpty())
            r.verdict = Verdict.UNSUPPORTED_DETECTED;
        else if (!r.incomplete.isEmpty())
            r.verdict = Verdict.ANALYSIS_INCOMPLETE;
        else if (!r.missingModules.isEmpty())
            r.verdict = Verdict.MISSING_MODULE;
        else if (!r.unknown.isEmpty())
            r.verdict = Verdict.UNKNOWN_API;
        else if (r.imgui)
            r.verdict = Verdict.NEEDS_IMGUI;
        else
            r.verdict = Verdict.POTENTIALLY_COMPATIBLE;
    }

    static String join(Set<String> names, int max) {
        StringBuilder b = new StringBuilder();
        int n = 0;
        for (String s : names) {
            if (n == max) {
                b.append(", +").append(names.size() - max);
                break;
            }
            b.append(n++ == 0 ? "" : ", ").append(s);
        }
        return b.toString();
    }
}
