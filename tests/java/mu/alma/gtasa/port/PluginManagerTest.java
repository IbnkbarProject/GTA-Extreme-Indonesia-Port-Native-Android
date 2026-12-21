// PRODUCTION: MiniJson.java AtomicText.java PluginPolicyFile.java PluginScanner.java RuntimeStatus.java CompatibilityReport.java LaunchConfiguration.java GameInstallationRegistry.java GameFolder.java ModControls.java
package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.security.MessageDigest;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * REG-121..125 Plugin Manager (P05): the launcher's policy file decides as the loaders do (the shared fixture), the
 * scanner finds what the loaders find and runs nothing, runtime status counts only for the launched session, the
 * report never calls a static finding a runtime one, and PLAY shows unapproved plugins first.
 */
public final class PluginManagerTest {
    static File scratch;

    static String sha(String text) throws Exception {
        return PluginScanner.hex(MessageDigest.getInstance("SHA-256").digest(text.getBytes(StandardCharsets.UTF_8)));
    }

    static File put(File root, String path, byte[] bytes) throws IOException {
        File f = new File(root, path);
        f.getParentFile().mkdirs();
        try (FileOutputStream out = new FileOutputStream(f)) {
            out.write(bytes);
        }
        return f;
    }

    static File put(File root, String path, String text) throws IOException {
        return put(root, path, text.getBytes(StandardCharsets.UTF_8));
    }

    static byte[] elf(boolean wide, int machine) {
        byte[] h = new byte[64];
        h[0] = 127;
        h[1] = 'E';
        h[2] = 'L';
        h[3] = 'F';
        h[4] = (byte) (wide ? 2 : 1);
        h[5] = 1;
        h[18] = (byte) machine;
        h[19] = (byte) (machine >> 8);
        return h;
    }

    static byte[] pe(int machine) {
        byte[] h = new byte[0x60];
        h[0] = 'M';
        h[1] = 'Z';
        h[0x3C] = 0x40;
        h[0x40] = 'P';
        h[0x41] = 'E';
        h[0x44] = (byte) machine;
        h[0x45] = (byte) (machine >> 8);
        return h;
    }

    static String src(String path) throws IOException {
        return new String(Files.readAllBytes(Paths.get(path)), StandardCharsets.UTF_8).replace("\r\n", "\n");
    }

    static PluginScanner.Item find(List<PluginScanner.Item> items, String rel) {
        for (PluginScanner.Item it : items)
            if (it.rel.equals(rel))
                return it;
        return null;
    }

    public static void main(String[] args) throws Exception {
        scratch = Files.createTempDirectory("gtaind_p05_").toFile();
        try {
            run();
        } finally {
            deleteTree(scratch);
        }
        Check.finish("PluginManager");
    }

    static void run() throws Exception {
        // ---- the shared fixture -------------------------------------------------------------------------------------
        Check.begin("shared fixture: the launcher decides as plugin_policy.h does", "REG-121,REG-122");
        List<String> lines = Files.readAllLines(Paths.get("tests/fixtures/plugin_policy_cases.txt"),
                StandardCharsets.UTF_8);
        StringBuilder policyText = new StringBuilder();
        int i = lines.indexOf("@policy") + 1;
        for (; i < lines.size() && !lines.get(i).equals("@cases"); i++)
            policyText.append(lines.get(i)).append('\n');
        PluginPolicyFile p = PluginPolicyFile.parse(policyText.toString());
        Check.that(p.present && p.valid, "valid");
        Check.eq(p.approved.size(), 4, "approved paths");
        Check.eq(p.disabled.size(), 2, "disabled paths");
        Check.eq(p.ignoredLines, 3, "ignored lines");
        int cases = 0;
        for (i++; i < lines.size(); i++) {
            String line = lines.get(i);
            if (line.isEmpty())
                continue;
            int a = line.indexOf('|'), b = line.lastIndexOf('|');
            String path = line.substring(0, a), bytes = line.substring(a + 1, b), want = line.substring(b + 1);
            PluginPolicyFile.Decision d = p.decide(path, bytes.equals("-") ? null : sha(bytes));
            Check.eq(d.wire, want, "case " + path + " / " + bytes);
            cases++;
        }
        Check.eq(cases, 13, "every case read");
        Check.eq(sha("abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256 abc");

        Check.begin("policy file: absent, broken, Safe Mode, round trip", "REG-122");
        Check.eq(PluginPolicyFile.parse(null).decide("CLEO/x.cs", null), PluginPolicyFile.Decision.LOAD,
                "no file: v1.0.4");
        Check.eq(PluginPolicyFile.parse("approve x y\n").decide("CLEO/x.cs", sha("abc")),
                PluginPolicyFile.Decision.INVALID_POLICY, "no header: fail closed");
        Check.eq(PluginPolicyFile.parse("").decide("a", "b"), PluginPolicyFile.Decision.INVALID_POLICY,
                "empty file: fail closed");
        Check.that(!PluginPolicyFile.parse("\uFEFFgtaind-plugins 1\n").valid, "BOM: not the header");
        PluginPolicyFile crlf = PluginPolicyFile.parse("gtaind-plugins 1\r\ndisable CLEO/x.cs\r\n");
        Check.eq(crlf.decide("cleo\\X.CS", "00"), PluginPolicyFile.Decision.DISABLED, "CRLF file");
        crlf.safeMode = true;
        Check.eq(crlf.decide("CLEO/other.cs", null), PluginPolicyFile.Decision.SAFE_MODE, "Safe Mode");
        PluginPolicyFile w = PluginPolicyFile.parse(PluginPolicyFile.HEADER + "\n");
        w.approve("CLEO\\Neon.cs", sha("abc"));
        w.approve("CLEO/neon.cs", sha("v2"));
        w.setDisabled("moonloader/a.lua", true);
        w.setDisabled("moonloader/b.lua", true);
        w.setDisabled("moonloader/b.lua", false);
        w.approve("../x.so", sha("abc"));
        w.approve("CLEO/bad.cs", "nothex");
        PluginPolicyFile back = PluginPolicyFile.parse(w.toText());
        Check.that(back.valid, "written file valid");
        Check.eq(back.decide("cleo/neon.cs", sha("v2")), PluginPolicyFile.Decision.LOAD, "new approval");
        Check.eq(back.decide("cleo/neon.cs", sha("abc")), PluginPolicyFile.Decision.CHANGED,
                "a new approval replaces the old hash");
        Check.eq(back.decide("moonloader/a.lua", sha("x")), PluginPolicyFile.Decision.DISABLED, "disabled kept");
        Check.eq(back.decide("moonloader/b.lua", sha("x")), PluginPolicyFile.Decision.PENDING, "enabled again");
        Check.eq(back.approved.size(), 1, "outside path and bad hash never written");
        Check.eq(PluginPolicyFile.normalize("./CLEO\\\\Sub//X.CS"), "cleo/sub/x.cs", "normalize as C++");
        Check.eq(PluginPolicyFile.normalize("CLEO/../x.cs"), "", "'..' refused as C++");
        Check.eq(PluginPolicyFile.normalize("CLEO/\u00C9t\u00E9.cs"), "cleo/\u00C9t\u00E9.cs",
                "only A-Z lowered, as C++");
        Check.that(w.write(new File(scratch, "game-w")), "written");
        Check.eq(PluginPolicyFile.read(new File(scratch, "game-w")).toText(), w.toText(), "read back");
        Check.that(!PluginPolicyFile.read(new File(scratch, "game-none")).present, "no file read as absent");

        // ---- the scanner --------------------------------------------------------------------------------------------
        Check.begin("scanner: what the loaders find, nothing run", "REG-124");
        File g = new File(scratch, "game");
        put(g, "models/gta3.img", "x");
        put(g, "a.so", elf(true, 183));
        put(g, "x86.so", elf(true, 62));
        put(g, "arm32.asi", elf(false, 40));
        put(g, "win.asi", pe(0x14c));
        byte[] far = new byte[0x200];
        far[0] = 'M';
        far[1] = 'Z';
        far[0x3C] = (byte) 0xF0;
        far[0xF0] = 'P';
        far[0xF1] = 'E';
        far[0xF4] = 0x64;
        far[0xF5] = (byte) 0x86;
        put(g, "far.asi", far);
        put(g, "readme.txt", "not a plugin");
        put(g, "bass.dll", pe(0x14c));
        put(g, "plugins/helper.dll", pe(0x14c));
        put(g, "scripts/sub/p.so", elf(true, 183));
        put(g, "scripts/sub/deeper/q.so", elf(true, 183));
        put(g, "plugins/b.asi", elf(true, 183));
        put(g, "plugins/broken.so", "text");
        put(g, "CLEO/neon_by_DK22.cs", "abc");
        put(g, "CLEO/sub/x.cs", "x1");
        put(g, "CLEO/cleo_text/neon_by_DK22.txt", "t");
        put(g, "CLEO/cleo_text/turn_indicators2.1.txt", "t");
        put(g, "CLEO/CLEO+.cleo", pe(0x8664));
        put(g, "CLEO/.staging/s.cs", "s");
        put(g, "CLEO/notes.cm", "m");
        put(g, "modloader/PackOn/cleo/x.cs", "x2");
        put(g, "modloader/PackOn/test.asi", elf(true, 183));
        put(g, "modloader/PackOn/plugins/test.so", elf(true, 183));
        put(g, "modloader/PackOn/win.asi", pe(0x14c));
        put(g, "modloader/PackOn/gta3.img/no.asi", elf(true, 183));
        put(g, "modloader/PackOff/no.asi", elf(true, 183));
        put(g, "modloader/PackOn/cleo/y.csi", "y");
        put(g, "modloader/PackOff/cleo/off.cs", "o");
        put(g, "modloader/.hidden/cleo/h.cs", "h");
        put(g, "modloader/modloader.ini", "[Profiles.Default.IgnoreMods]\nPackOff\n[Profiles.Default.IgnoreFiles]\nignored.lua\n");
        put(g, "modloader/PackOn/MoonLoader/a.lua", "print('local')");
        put(g, "modloader/PackOn/MoonLoader/lib/x.lua", "return 1");
        put(g, "modloader/PackOn/MoonLoader/ignored.lua", "x");
        put(g, "modloader/PackOn/helpers/x.lua", "x");
        put(g, "modloader/PackOn/b.lua", "print('direct')");
        put(g, "modloader/PackOff/moonloader/off.lua", "x");
        put(g, "moonloader/a.lua", "print('a')");
        put(g, "moonloader/b.lua", new byte[]{0x1b, 'L', 'u', 'a'});
        put(g, "moonloader/bom.lua", new byte[]{(byte)0xef,(byte)0xbb,(byte)0xbf,0x1b,'L','u','a'});
        put(g, "moonloader/big.lua", new byte[PluginScanner.LUA_MAX]);
        put(g, "moonloader/lib/c.lua", "x");
        List<PluginScanner.Item> items = PluginScanner.scan(g, true, true);
        Map<String, PluginScanner.Compat> got = new HashMap<String, PluginScanner.Compat>();
        for (PluginScanner.Item it : items)
            got.put(it.rel, it.compat);
        Check.eq(got.get("a.so"), PluginScanner.Compat.NATIVE, "arm64 ELF");
        Check.eq(got.get("moonloader/bom.lua"), PluginScanner.Compat.LUA_BYTECODE, "bytecode behind BOM");
        Check.eq(got.get("modloader/packon/test.asi"), PluginScanner.Compat.NATIVE, "pack ASI");
        Check.eq(got.get("modloader/packon/plugins/test.so"), PluginScanner.Compat.NATIVE, "pack subdirectory");
        Check.eq(got.get("modloader/packon/win.asi"), PluginScanner.Compat.WINDOWS_PE, "pack PE");
        Check.that(!got.containsKey("modloader/packoff/no.asi") &&
                !got.containsKey("modloader/packon/gta3.img/no.asi"), "disabled packs and images skipped");
        Check.eq(got.get("x86.so"), PluginScanner.Compat.WRONG_ABI, "x86-64 ELF");
        Check.eq(got.get("arm32.asi"), PluginScanner.Compat.WRONG_ABI, "32-bit ELF on arm64");
        Check.eq(got.get("win.asi"), PluginScanner.Compat.WINDOWS_PE, "Windows .asi");
        Check.eq(find(items, "win.asi").detail, "Windows PE i386", "PE machine");
        Check.eq(find(items, "far.asi").detail, "Windows PE x64", "PE header past the first 64 bytes");
        Check.that(!got.containsKey("readme.txt"), "not a plugin");
        Check.that(!got.containsKey("bass.dll"), "the game's own DLL is not a plugin");
        Check.eq(got.get("plugins/helper.dll"), PluginScanner.Compat.WINDOWS_PE, "a DLL in plugins/ is shown");
        Check.eq(got.get("scripts/sub/p.so"), PluginScanner.Compat.NATIVE, "one level down");
        Check.that(!got.containsKey("scripts/sub/deeper/q.so"), "not two levels down (as CollectFolder)");
        Check.eq(got.get("plugins/b.asi"), PluginScanner.Compat.NATIVE, "plugins/");
        Check.eq(got.get("plugins/broken.so"), PluginScanner.Compat.INVALID, "not ELF");
        Check.eq(got.get("cleo/neon_by_dk22.cs"), PluginScanner.Compat.SCRIPT, "CLEO script");
        Check.eq(got.get("cleo/sub/x.cs"), PluginScanner.Compat.SCRIPT, "CLEO sub folder");
        Check.eq(got.get("cleo/cleo+.cleo"), PluginScanner.Compat.WINDOWS_PE, "CLEO+.cleo shown, PE");
        Check.eq(find(items, "cleo/cleo+.cleo").kind, PluginScanner.Kind.WINDOWS, "Windows kind");
        Check.that(!got.containsKey("cleo/.staging/s.cs"), ".staging skipped");
        Check.that(!got.containsKey("cleo/notes.cm"), ".cm is not started by the scan");
        Check.eq(got.get("modloader/packon/cleo/x.cs"), PluginScanner.Compat.SCRIPT, "enabled pack");
        Check.eq(got.get("modloader/packon/cleo/y.csi"), PluginScanner.Compat.SCRIPT, ".csi listed");
        Check.that(!got.containsKey("modloader/packoff/cleo/off.cs"), "disabled pack skipped (modloader.ini)");
        Check.that(!got.containsKey("modloader/.hidden/cleo/h.cs"), "dot pack skipped");
        Check.eq(got.get("cleo/cleo_text/turn_indicators2.1.txt"), PluginScanner.Compat.HALF_INSTALLED,
                "text without its script");
        Check.that(!got.containsKey("cleo/cleo_text/neon_by_dk22.txt"), "text with its script: fine");
        Check.eq(got.get("modloader/packon/moonloader/a.lua"), PluginScanner.Compat.SCRIPT, "pack Lua");
        Check.eq(got.get("modloader/packon/b.lua"), PluginScanner.Compat.SCRIPT, "pack root");
        for (String hidden : new String[]{"packon/moonloader/lib/x.lua", "packon/helpers/x.lua",
                "packoff/moonloader/off.lua", "packon/moonloader/ignored.lua"})
            Check.that(!got.containsKey("modloader/" + hidden), "skip " + hidden);
        Check.eq(got.get("moonloader/a.lua"), PluginScanner.Compat.SCRIPT, "Lua source");
        Check.eq(got.get("moonloader/b.lua"), PluginScanner.Compat.LUA_BYTECODE, "Lua bytecode");
        Check.eq(got.get("moonloader/big.lua"), PluginScanner.Compat.TOO_LARGE, "Lua 256 KiB");
        Check.that(!got.containsKey("moonloader/lib/c.lua"), "moonloader/lib not started");
        PluginScanner.Item dup = find(items, "cleo/sub/x.cs");
        PluginScanner.Item first = find(items, "modloader/packon/cleo/x.cs");
        Check.that(first.duplicateOf.isEmpty() && dup.duplicateOf.equals(first.shown),
                "the second x.cs is a duplicate of the first (both run)");
        Check.that(find(items, "a.so").runnable() && !find(items, "win.asi").runnable()
                && !find(items, "moonloader/b.lua").runnable(), "runnable = what a loader would start");
        List<PluginScanner.Item> on32 = PluginScanner.scan(g, false, true);
        Check.eq(find(on32, "arm32.asi").compat, PluginScanner.Compat.NATIVE, "32-bit ELF on armeabi-v7a");
        Check.eq(find(on32, "a.so").compat, PluginScanner.Compat.WRONG_ABI, "64-bit ELF on armeabi-v7a");
        Check.that(new File(g, "win.asi").isFile() && new File(g, "CLEO/CLEO+.cleo").isFile(),
                "nothing deleted by a scan");

        Check.begin("PLAY: first policy keeps v1.0.4 mods, later files wait for approval", "REG-125");
        PluginPolicyFile firstPolicy = PluginScanner.firstPolicy(items);
        int runnable = 0;
        for (PluginScanner.Item it : items)
            if (it.runnable())
                runnable++;
        Check.eq(firstPolicy.approved.size(), runnable - 4, "legacy files only");
        Check.eq(PluginScanner.needingApproval(items, firstPolicy).size(), 4, "new pack plugins need permission");
        for (PluginScanner.Item packPlugin : PluginScanner.needingApproval(items, firstPolicy)) {
            Check.that(packPlugin.rel.startsWith("modloader/packon/"), "unapproved native pack");
            firstPolicy.approve(packPlugin.rel, PluginScanner.sha256(packPlugin.file));
        }
        Check.that(!firstPolicy.approved.containsKey("win.asi") && !firstPolicy.approved.containsKey("moonloader/b.lua"),
                "nothing unrunnable approved");
        Check.that(PluginScanner.needingApproval(items, firstPolicy).isEmpty(), "nothing to ask right after");
        Check.that(firstPolicy.write(g), "written");
        put(g, "CLEO/new_mod.cs", "new");
        Thread.sleep(5);
        put(g, "CLEO/neon_by_DK22.cs", "neon v2 changed");
        List<PluginScanner.Item> later = PluginScanner.scan(g, true, true);
        List<PluginScanner.Item> ask = PluginScanner.needingApproval(later, PluginPolicyFile.read(g));
        Check.eq(ask.size(), 2, "the new script and the changed one");
        Check.that(find(ask, "cleo/new_mod.cs") != null && find(ask, "cleo/neon_by_dk22.cs") != null, "which");
        PluginPolicyFile now = PluginPolicyFile.read(g);
        now.setDisabled("cleo/new_mod.cs", true);
        Check.eq(PluginScanner.needingApproval(later, now).size(), 1, "a disabled file is not asked about");

        // ---- runtime status ---------------------------------------------------------------------------------------
        Check.begin("runtime status: only the launched session counts", "REG-123");
        String json = "{\n  \"schemaVersion\": 1,\n  \"sessionId\": \"s-1\",\n  \"installationId\": \"i-1\",\n"
                + "  \"versionCode\": 55,\n  \"buildId\": \"ab\",\n  \"safeMode\": false,\n  \"stage\": \"lua\",\n"
                + "  \"writtenAt\": 5,\n  \"dropped\": 0,\n  \"entries\": [\n"
                + "    {\"kind\": \"asi\", \"path\": \"a.so\", \"state\": \"loaded\", \"reason\": \"\"},\n"
                + "    {\"kind\": \"cleo\", \"path\": \"cleo/neon_by_dk22.cs\", \"state\": \"runtime_error\", "
                + "\"reason\": \"opcode 0D52 not implemented\"}\n  ]\n}\n";
        RuntimeStatus cur = RuntimeStatus.parse(json, "s-1");
        Check.eq(cur.freshness, RuntimeStatus.Freshness.CURRENT, "same session");
        Check.eq(cur.stateOf("asi", "A.SO"), "Loaded", "state by normalized path");
        Check.eq(cur.stateOf("cleo", "CLEO/neon_by_DK22.cs"), "Runtime Error (opcode 0D52 not implemented)",
                "reason shown");
        Check.eq(cur.stateOf("lua", "moonloader/a.lua"), "", "nothing reported: nothing claimed");
        RuntimeStatus old = RuntimeStatus.parse(json, "s-2");
        Check.eq(old.freshness, RuntimeStatus.Freshness.PREVIOUS_SESSION, "another session");
        Check.eq(old.stateOf("asi", "a.so"), "sesi sebelumnya: Loaded", "labelled as an earlier session");
        Check.eq(RuntimeStatus.parse(json, "").freshness, RuntimeStatus.Freshness.PREVIOUS_SESSION,
                "unknown launch: never current");
        Check.eq(RuntimeStatus.parse(json.replace("\"s-1\"", "\"\""), "").freshness,
                RuntimeStatus.Freshness.PREVIOUS_SESSION, "empty session ids never match");
        Check.eq(RuntimeStatus.parse("{broken", "s-1").freshness, RuntimeStatus.Freshness.NONE, "broken file");
        Check.eq(RuntimeStatus.parse(null, "s-1").stateOf("asi", "a.so"), "", "no file");
        Check.eq(RuntimeStatus.parse(json.replace("\"schemaVersion\": 1", "\"schemaVersion\": 2"), "s-1").freshness,
                RuntimeStatus.Freshness.NONE, "unknown schema");

        // ---- report ----------------------------------------------------------------------------------------------------
        Check.begin("report: static and runtime kept apart", "REG-124,REG-123");
        CompatibilityReport r = CompatibilityReport.build(later, PluginPolicyFile.read(g), cur);
        Check.eq(r.count(PluginPolicyFile.Decision.PENDING), 1, "one new");
        Check.eq(r.count(PluginPolicyFile.Decision.CHANGED), 1, "one changed");
        Check.eq(r.count(PluginScanner.Compat.WINDOWS_PE), 5, "four standalone Windows PE and one in a pack");
        Check.eq(r.duplicates(), 1, "one duplicate name");
        String text = r.text("GTA EI", g, "1.1.0 (55)");
        Check.that(text.contains("bukan bukti berjalan"), "says static is not runtime");
        Check.that(text.contains("runtime: Loaded") && text.contains("izin: Menunggu izin"), "both shown, apart");
        Check.that(text.contains("keduanya jalan"), "duplicate explained");
        Check.that(text.contains("Windows PE: tidak bisa dijalankan"), "Windows PE explained");
        Check.that(r.statusLine().contains("sesi terakhir"), "current session line");
        Check.that(CompatibilityReport.build(later, PluginPolicyFile.read(g), old).statusLine()
                .contains("sesi sebelumnya"), "earlier session line");
        Check.that(CompatibilityReport.build(later, PluginPolicyFile.parse(null), RuntimeStatus.none()).policyLine()
                .contains("seperti v1.0.4"), "no policy explained");
        for (CompatibilityReport.Row row : r.rows)
            if (!row.item.runnable())
                Check.that(row.decision == null, "no policy decision shown for " + row.item.rel);

        // ---- wiring ----------------------------------------------------------------------------------------------------
        Check.begin("wiring: PLAY, MODS, launcher.conf, main.c", "REG-125,REG-123");
        String gate = src(System.getProperty("gtaind.javasrc", "port/android/app/src/main/java")
                + "/mu/alma/gtasa/port/GateActivity.java");
        int sg = gate.indexOf("    private void startGame() {");
        String start = gate.substring(sg, gate.indexOf("\n    }\n", sg));
        Check.that(start.contains("checkPluginsThenLaunch(dir, active);") && !start.contains("startActivity("),
                "PLAY checks plugins first; the launch is launchNow's");
        int ck = gate.indexOf("    private void checkPluginsThenLaunch(");
        String check = gate.substring(ck, gate.indexOf("\n    }\n", ck));
        Check.that(check.contains("libraryWork.execute(") && check.indexOf("PluginScanner.scan(")
                > check.indexOf("libraryWork.execute("), "scanned and hashed off the UI thread");
        Check.that(check.contains("if (!policy.present)") && check.contains("PluginScanner.firstPolicy(items)"),
                "first policy approves what is there");
        Check.that(check.contains("else if (waiting.isEmpty())\n                    launchNow(dir, active);"),
                "launch straight away only when nothing waits");
        int lnUses = 0, at = 0;
        while ((at = gate.indexOf("launchNow(dir, active)", at)) >= 0) {
            lnUses++;
            at++;
        }
        Check.eq(lnUses, 5, "launchNow: no wait, approve, without, rewrite, without plugins");
        Check.that(gate.contains("out.append(\"safe_mode=1\\n\")"), "Safe Mode reaches launcher.conf");
        Check.that(gate.contains("openPluginManager()") && gate.contains("\"PLUGIN & KOMPATIBILITAS\""),
                "MODS opens the Plugin Manager");
        Check.that(gate.contains("\"SALIN LAPORAN KOMPATIBILITAS\""), "copy report button");
        // P05b: the CLEO+ / NewOpcodes line is computed from the build's registry, never a fixed claim
        Check.that(!gate.contains("CLEO+ / NewOpcodes: belum ada dukungan native") && gate.contains("+ r.extensionLines()")
                && !gate.contains("CLEO+ (kompatibel)\"") , "CLEO+ / NewOpcodes status only from the registry");
        String mainC = src("port/android/app/src/main/cpp/main.c");
        for (String[] kv : new String[][]{{"session_id", "GTASA_PORT_SESSION"},
                {"installation_id", "GTASA_PORT_INSTALLATION"}, {"safe_mode", "GTASA_PORT_SAFE_MODE"}}) {
            Check.that(mainC.contains("!strcmp(key, \"" + kv[0] + "\")") && mainC.contains("setenv(\"" + kv[1] + "\"")
                    && mainC.contains("unsetenv(\"" + kv[1] + "\")"), kv[0] + " mapped and reset");
        }
        Check.that(mainC.contains("setenv(\"GTASA_PORT_BUILD_ID\"") && mainC.contains("setenv(\"GTASA_PORT_VERSION_CODE\""),
                "build id and version for the status file");
    }

    static void deleteTree(File f) {
        File[] kids = f.listFiles();
        if (kids != null)
            for (File k : kids)
                deleteTree(k);
        //noinspection ResultOfMethodCallIgnored
        f.delete();
    }
}
