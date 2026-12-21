// PRODUCTION: LuaScanner.java
package mu.alma.gtasa.port;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * v1.1.0 (55) P10: the launcher's Lua scanner (REG-180..REG-182): one API table for the runtime, the docs and the
 * scanner; the tokenizer; the verdicts, never above Potentially Compatible.
 */
public class LuaScannerTest {
    static String read(String path) throws Exception {
        return new String(Files.readAllBytes(Paths.get(path)), StandardCharsets.UTF_8).replace("\r\n", "\n");
    }

    static LuaScanner.Report scan(LuaScanner s, String src, String... libs) {
        final Set<String> have = new HashSet<String>(java.util.Arrays.asList(libs));
        return s.scan(src.getBytes(StandardCharsets.ISO_8859_1), have::contains);
    }

    public static void main(String[] args) throws Exception {
        Check.begin("moon_api.def = assets/moon_api.tsv = the docs table: one source, no claim beyond it", "REG-180");
        String def = read("port/linux/platform/moon_api.def");
        String tsv = read("port/android/app/src/main/assets/moon_api.tsv");
        String doc = read("docs/MOONLOADER_COMPATIBILITY.md");
        Pattern line = Pattern.compile("^MOON_API\\(([A-Za-z_][A-Za-z0-9_.]*), ([a-z]+), ([A-Z]+), ([A-Z]+), \"(.*)\"\\)$",
                Pattern.MULTILINE);
        Map<String, String[]> fromDef = new LinkedHashMap<String, String[]>();
        Matcher m = line.matcher(def);
        while (m.find()) {
            Check.that(!fromDef.containsKey(m.group(1)), "once: " + m.group(1));
            fromDef.put(m.group(1), new String[]{m.group(2), m.group(3), m.group(4), m.group(5).replace("\\\"", "\"")});
        }
        Check.that(fromDef.size() > 120, "the def is read: " + fromDef.size());
        LuaScanner s = LuaScanner.parse(tsv);
        Check.eq(s.api.keySet(), fromDef.keySet(), "the asset's names are the def's, in its order");
        int sup = 0, part = 0, uns = 0;
        for (Map.Entry<String, String[]> e : fromDef.entrySet()) {
            LuaScanner.Api a = s.api.get(e.getKey());
            String[] d = e.getValue();
            Check.that(a.group.equals(d[0]) && a.impl.equals(d[1]) && a.status.equals(d[2]) && a.note.equals(d[3]),
                    "asset = def: " + e.getKey());
            Check.that(("NONE".equals(a.impl)) == a.unsupported(), "NONE and UNSUPPORTED go together: " + a.name);
            Check.that("SUPPORTED".equals(a.status) || !a.note.isEmpty(), "a limit says why: " + a.name);
            Check.that(doc.contains("| `" + a.name + "` | " + a.impl + " | " + a.status + " |"), "docs row: " + a.name);
            if ("SUPPORTED".equals(a.status))
                sup++;
            else if ("PARTIAL".equals(a.status))
                part++;
            else
                uns++;
        }
        Check.that(doc.contains(fromDef.size() + " names: " + sup + " SUPPORTED, " + part + " PARTIAL, " + uns
                + " UNSUPPORTED (of " + fromDef.size() + ")."), "docs counts from the def");
        Check.that(s.api.get("imgui").status.equals("PARTIAL") && s.api.get("imgui").note.contains("EXPERIMENTAL"),
                "imgui is experimental");
        Check.that(s.api.get("os").status.equals("PARTIAL"), "clock and time only");
        for (String never : new String[]{"ffi", "samp.events", "callFunction", "getD3DDevice", "io"})
            Check.that(s.api.get(never).unsupported(), never + " unsupported");
        String runtime = read("port/linux/platform/moonloader.cpp");
        Check.that(runtime.contains("#include \"moon_api.def\"") && runtime.contains("Register(L,kApi[i])"),
                "the runtime registers every def line");

        Check.begin("tokenizer: comments, strings and long brackets hide names; an open one is incomplete", "REG-181");
        List<LuaScanner.Token> t = LuaScanner.tokens("-- getD3DDevice()\n--[==[ ffi.cdef ]] ]==] x = 'sampSendChat(' "
                + "y = [[ require 'ffi' ]] z = \"a\\\"b\" w = 0x1F + 1e-3 .. 'q'");
        StringBuilder names = new StringBuilder();
        for (LuaScanner.Token k : t)
            if (k.kind == LuaScanner.NAME)
                names.append(k.text).append(' ');
        Check.eq(names.toString(), "x y z w ", "only real names");
        Check.eq(t.get(2).text, "sampSendChat(", "a string's text");
        Check.eq(t.get(5).text, " require 'ffi' ", "a long string's text");
        Check.eq(t.get(8).text, "a\"b", "an escape");
        Check.eq(scan(s, "x = 'open\n").verdict, LuaScanner.Verdict.ANALYSIS_INCOMPLETE, "open string");
        Check.eq(scan(s, "--[[ never closed\nprint(1)").verdict, LuaScanner.Verdict.ANALYSIS_INCOMPLETE, "open comment");
        Check.eq(scan(s, "local s = [=[ x ]] ").verdict, LuaScanner.Verdict.ANALYSIS_INCOMPLETE, "open long string");
        LuaScanner.Report hidden = scan(s, "-- require 'ffi'\nlocal a = \"callFunction(1)\"\nfunction main() wait(0) end");
        Check.eq(hidden.verdict, LuaScanner.Verdict.POTENTIALLY_COMPATIBLE, "commented and quoted names are not used");

        Check.begin("verdicts: unsupported, missing module, unknown API, ImGui, compatible; metadata", "REG-182");
        LuaScanner.Report ok = scan(s, "script_name('Nitro') script_author(\"Budi\") script_version('1.2')\n"
                + "local inicfg = require 'inicfg'\nlocal ui = require('gtaind.ui')\nlocal util = require 'util.math'\n"
                + "local cfg = inicfg.load({}, 'nitro')\n"
                + "function main()\n local b = gtaind.addButton('N', 0.8, 0.5, 0.1, 0.1)\n"
                + " while true do wait(0)\n  if gtaind.wasButtonPressed(b) then givePlayerMoney(PLAYER_HANDLE, 10) end\n"
                + "  local f = renderCreateFont('Arial', 12, FCR_BORDER)\n  ui.begin('x', 1, 2, 3) helper(1)\n"
                + "  if isKeyDown(VK_N) then printStringNow('n', 100) end\n end\nend\n"
                + "function helper(v) return string.format('%d', v) end\n", "util.math");
        Check.eq(ok.verdict, LuaScanner.Verdict.POTENTIALLY_COMPATIBLE, "compatible: " + ok.details());
        Check.eq(ok.name + "|" + ok.author + "|" + ok.version, "Nitro|Budi|1.2", "metadata");
        Check.that(ok.requires.contains("inicfg") && ok.requires.contains("gtaind.ui") && ok.requires.contains("util.math"),
                "requires");
        Check.that(ok.used.contains("gtaind.addButton") && ok.used.contains("givePlayerMoney"), "names used");
        Check.that(ok.partial.contains("renderCreateFont") && ok.partial.contains("isKeyDown"), "partial noted");
        Check.that(ok.unknown.isEmpty(), "no unknown: " + ok.unknown);
        Check.that(ok.details().endsWith("Analisis statis: bukan bukti skrip berjalan."), "never runtime proof");
        for (LuaScanner.Verdict v : LuaScanner.Verdict.values())
            Check.that(!v.label.toLowerCase(java.util.Locale.ROOT).contains("verified")
                    && !v.label.toLowerCase(java.util.Locale.ROOT).contains("running"), "no runtime verdict: " + v);

        LuaScanner.Report ffi = scan(s, "local ffi = require 'ffi'\nffi.cdef[[ int x; ]]\n");
        Check.eq(ffi.verdict, LuaScanner.Verdict.UNSUPPORTED_DETECTED, "ffi");
        Check.that(ffi.ffi && ffi.unsupported.containsKey("ffi"), "ffi reason");
        LuaScanner.Report samp = scan(s, "require 'lib.samp.events'\nfunction main() sampAddChatMessage('x', -1) end");
        Check.that(samp.samp && samp.verdict == LuaScanner.Verdict.UNSUPPORTED_DETECTED, "samp");
        LuaScanner.Report mim = scan(s, "local imgui = require 'mimgui'");
        Check.that(mim.mimgui && mim.imgui && mim.verdict == LuaScanner.Verdict.NEEDS_IMGUI, "mimgui needs switch");
        Check.eq(scan(s, "require 'mimgui' require 'ffi'").verdict, LuaScanner.Verdict.UNSUPPORTED_DETECTED, "FFI still unavailable");
        Check.that(scan(s, "require 'lib.moonloader' require 'vector3d'").missingModules.isEmpty(), "built-in modules");
        LuaScanner.Report win = scan(s, "function main() local d = getD3DDevice() callFunction(0x1234, 0, 0) end");
        Check.that(win.win32 && win.unsupported.containsKey("getD3DDevice") && win.unsupported.containsKey("callFunction"),
                "win32 / d3d");
        LuaScanner.Report io = scan(s, "local f = io.open('x')\nos.execute('y')");
        Check.that(io.unsupported.containsKey("io") && io.unsupported.containsKey("os"), "io / os");
        Check.that(scan(s, "math.randomseed(os.time()); t=os.clock()").unsupported.isEmpty(), "allowed clocks");
        LuaScanner.Report blocked = scan(s, "loadstring('x')() local co = coroutine.create(f)");
        Check.that(blocked.unsupported.containsKey("loadstring") && blocked.unsupported.containsKey("coroutine"),
                "the sandbox's removed functions");
        LuaScanner.Report miss = scan(s, "local m = require 'lib.helper'\nlocal n = require 'other'", "helper");
        Check.eq(miss.verdict, LuaScanner.Verdict.MISSING_MODULE, "missing module");
        Check.that(miss.missingModules.contains("other") && !miss.missingModules.contains("lib.helper"), "which one");
        LuaScanner.Report bad = scan(s, "require '../evil'");
        Check.that(bad.unsupported.containsKey("../evil"), "an invalid module name");
        LuaScanner.Report dyn = scan(s, "local name = 'x' require(name)");
        Check.eq(dyn.verdict, LuaScanner.Verdict.ANALYSIS_INCOMPLETE, "a require it cannot read");
        LuaScanner.Report unk = scan(s, "function main() isCharInArea2d(PLAYER_PED, 0, 0, 1, 1, false) end");
        Check.eq(unk.verdict, LuaScanner.Verdict.UNKNOWN_API, "a name the runtime lacks");
        Check.that(unk.unknown.contains("isCharInArea2d"), unk.unknown.toString());
        LuaScanner.Report gui = scan(s, "local imgui = require 'imgui'\nfunction imgui.OnDrawFrame() imgui.Begin('x') "
                + "imgui.End() end\nfunction main() imgui.Process = true wait(-1) end");
        Check.eq(gui.verdict, LuaScanner.Verdict.NEEDS_IMGUI, "imgui needs the experimental switch");
        LuaScanner.Report ev = scan(s, "function onScriptTerminate(s, q) end\nfunction main() wait(0) end");
        Check.that(ev.events.contains("onScriptTerminate") && ev.verdict == LuaScanner.Verdict.POTENTIALLY_COMPATIBLE,
                "a defined event is a note, not a failure");
        byte[] bc = {0x1b, 'L', 'u', 'a', 0x51};
        Check.eq(s.scan(bc, x -> false).verdict, LuaScanner.Verdict.UNSUPPORTED_FILE, "bytecode");
        Check.eq(s.scan(new byte[LuaScanner.MAX_BYTES], x -> false).verdict, LuaScanner.Verdict.UNSUPPORTED_FILE,
                "256 KiB");
        Check.that(!LuaScanner.validModule("a..b") && !LuaScanner.validModule(".a") && LuaScanner.validModule("a.b_c"),
                "module names as the runtime");

        Check.begin("wiring: the launcher's page reads the asset off the UI thread; ImGui off unless chosen", "REG-182");
        String root = System.getProperty("gtaind.javasrc", "port/android/app/src/main/java") + "/mu/alma/gtasa/port/";
        String gate = read(root + "GateActivity.java");
        String mainc = read("port/android/app/src/main/cpp/main.c");
        int refresh = gate.indexOf("private void refreshPluginReport(boolean doctor)");
        String body = gate.substring(refresh, gate.indexOf("\n    }\n", refresh));
        Check.that(body.contains("libraryWork.execute(") && body.indexOf("libraryWork.execute(") < body.indexOf("LuaScanner.fromStream(")
                && body.indexOf("libraryWork.execute(") < body.indexOf("ls.scan("), "scanned off the UI thread");
        Check.that(gate.contains("out.append(\"lua_imgui=\").append(prefs.getBoolean(LauncherSettings.KEY_LUA_IMGUI, false) ? 1 : 0)"),
                "launcher.conf: off unless chosen");
        Check.that(mainc.contains("!strcmp(key, \"lua_imgui\")") && mainc.contains("setenv(\"GTASA_PORT_LUA_IMGUI\", value, 1)"),
                "main.c passes it on");
        Check.that(runtime.contains("imgui && !strcmp(imgui,\"1\")"), "the runtime needs exactly 1");
        Check.that(gate.contains("lua.setOnClickListener(v -> openLuaManager());"), "MODS > KELOLA MOD opens it");
        Check.finish("LuaScanner");
    }
}
