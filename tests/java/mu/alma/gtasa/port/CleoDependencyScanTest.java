// PRODUCTION: CleoDependencyScanner.java PluginScanner.java PluginPolicyFile.java RuntimeStatus.java CompatibilityReport.java MiniJson.java AtomicText.java GameFolder.java ModControls.java
package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.List;

/**
 * P05b (REG-126, REG-132, REG-133): the launcher's CLEO dependency scanner. The walker answers every shared case
 * exactly as cleo_script_walker.h does; verdicts come from the build's registry asset; analyses are cached per
 * installation, profile, registry and file; the Plugin Manager's report carries them and never calls them runtime.
 */
public class CleoDependencyScanTest {
    static File scratch;
    static final String ASSETS = "port/android/app/src/main/assets/";
    static final String GAME = "C:/Program Files (x86)/GTAind Naufal/GTA Extreme Indonesia v7.1/";

    static String read(String path) throws IOException {
        return new String(Files.readAllBytes(Paths.get(path)), StandardCharsets.UTF_8);
    }

    static byte[] hex(String text) {
        String t = text.replace(" ", "");
        byte[] out = new byte[t.length() / 2];
        for (int i = 0; i < out.length; i++)
            out[i] = (byte) Integer.parseInt(t.substring(2 * i, 2 * i + 2), 16);
        return out;
    }

    static void write(File f, byte[] data) throws IOException {
        f.getParentFile().mkdirs();
        try (FileOutputStream out = new FileOutputStream(f)) {
            out.write(data);
        }
    }

    static void deleteTree(File f) {
        File[] kids = f.listFiles();
        if (kids != null)
            for (File k : kids)
                deleteTree(k);
        f.delete();
    }

    public static void main(String[] args) throws Exception {
        scratch = Files.createTempDirectory("gtaind_p05b_").toFile();
        try {
            run();
        } finally {
            deleteTree(scratch);
        }
        Check.finish("CleoDependencyScan");
    }

    static void run() throws Exception {
        CleoDependencyScanner s = CleoDependencyScanner.parse(read(ASSETS + "cleo_opcode_table.tsv"),
                read(ASSETS + "cleo_ext_registry.tsv"));

        Check.begin("the shared walker cases: the same answer as cleo_script_walker.h", "REG-126");
        List<String> lines = Files.readAllLines(Paths.get("tests/fixtures/cleo_walker_cases.txt"),
                StandardCharsets.UTF_8);
        String name = "", bytes = "";
        int cases = 0;
        for (String line : lines) {
            if (line.startsWith("case "))
                name = line.substring(5);
            else if (line.startsWith("hex"))
                bytes = line.length() > 4 ? line.substring(4) : "";
            else if (line.startsWith("expect ")) {
                String got = s.walk(hex(bytes)).describe();
                Check.eq(got, line.substring(7), "case " + name);
                cases++;
            }
        }
        Check.that(cases >= 23, "fixture cases read: " + cases);

        Check.begin("the assets: every command of the table, the registry's 433 extension rows", "REG-132");
        int defs = 0;
        for (List<CleoDependencyScanner.OpDef> l : s.defs.values())
            defs += l.size();
        Check.eq(defs, 3738, "table rows");
        int plus = 0, newOps = 0, builtin = 0;
        for (List<CleoDependencyScanner.Entry> l : s.registry.values())
            for (CleoDependencyScanner.Entry e : l) {
                if (e.ext.equals("CLEO+") && !e.status.equals("BUILTIN"))
                    plus++;
                else if (e.ext.equals("NewOpcodes"))
                    newOps++;
                if (e.status.equals("BUILTIN"))
                    builtin++;
            }
        Check.eq(plus, 318, "CLEO+ rows");
        Check.eq(newOps, 115, "NewOpcodes rows");
        Check.that(builtin > 100, "cleo.cpp's own commands: " + builtin);
        Check.eq(s.registry.get(0x0A9D).get(0).status, "BUILTIN", "0A9D READ_FILE is cleo.cpp's");
        Check.eq(s.registry.get(0x0AD4).get(0).status, "UNSUPPORTED", "0AD4 only refuses in cleo.cpp");
        Check.that(s.extensionLine("CLEO+", "CLEO+").startsWith("CLEO+: 63 dari 318 perintah (native 38, "
                + "translated 9, emulated 16"), s.extensionLine("CLEO+", "CLEO+"));
        Check.that(s.extensionLine("NewOpcodes", "N").startsWith("N: 7 dari 115 perintah (native 4, translated 3, "
                + "emulated 0"), s.extensionLine("NewOpcodes", "N"));

        Check.begin("verdicts: vanilla + CLEO, an extension it runs, one it does not, an unknown, incomplete",
                "REG-132");
        CleoDependencyScanner.Report plain = s.analyse(hex("01 00 04 00 9D 0A 02 8C 9A 05 90 01 02 5C C4 93 0A"));
        Check.eq(plain.verdict, CleoDependencyScanner.Verdict.POTENTIALLY_COMPATIBLE, "vanilla + 0A9D");
        Check.eq(plain.vanilla, 1, "vanilla");
        Check.eq(plain.cleo, 2, "CLEO (0A9D, 0A93)");
        CleoDependencyScanner.Report partial = s.analyse(hex("4D 0E 04 32 59 0D 03 00 00 93 0A"));
        Check.eq(partial.verdict, CleoDependencyScanner.Verdict.NATIVE_PARTIAL, "RANDOM_PERCENT + weather");
        Check.eq(partial.cleoPlus, 1, "CLEO+ only (0E4D)");
        Check.eq(partial.shared, 1, "shared (0D59), not counted twice");
        Check.eq(partial.newOpcodes, 0, "NewOpcodes only");
        CleoDependencyScanner.Report missing = s.analyse(hex("03 0E 06 00 00 80 3F 03 00 00 93 0A"));
        Check.eq(missing.verdict, CleoDependencyScanner.Verdict.UNSUPPORTED_COMMAND_DETECTED, "PERLIN_NOISE");
        Check.that(missing.missing.size() == 1 && missing.missing.get(0).startsWith("0E03 PERLIN_NOISE (CLEO+): "
                + "not_implemented"), String.valueOf(missing.missing));
        CleoDependencyScanner.Report amb = s.analyse(hex("2E 0D 04 00 04 00 04 00 93 0A"));
        Check.eq(amb.verdict, CleoDependencyScanner.Verdict.UNSUPPORTED_COMMAND_DETECTED, "0D2E ambiguous");
        Check.eq(amb.ambiguous, 1, "ambiguous counted");
        CleoDependencyScanner.Report samp = s.analyse(hex("F9 0A 0E 01 41 00 93 0A"));
        Check.eq(samp.verdict, CleoDependencyScanner.Verdict.UNSUPPORTED_COMMAND_DETECTED, "SAMPFUNCS command");
        Check.that(samp.missing.get(0).contains("SAMPFUNCS"), String.valueOf(samp.missing));
        CleoDependencyScanner.Report half = s.analyse(hex("01 00 04 00 FF 7F"));
        Check.eq(half.verdict, CleoDependencyScanner.Verdict.ANALYSIS_INCOMPLETE, "unknown command");
        Check.that(half.line().contains("unknown_opcode @0x4"), half.line());
        Check.that(!half.line().contains("COMPATIBLE"), "an incomplete analysis is never compatible");

        Check.begin("the cache: same file once; a changed file, another profile or installation analysed again",
                "REG-133");
        File a = new File(scratch, "game/CLEO/a.cs");
        write(a, hex("4D 0E 04 32 93 0A"));
        CleoDependencyScanner.Report r1 = s.analyse(a, "inst-1", "");
        CleoDependencyScanner.Report r2 = s.analyse(a, "inst-1", "");
        Check.that(r1 == r2, "cached");
        Check.eq(s.cacheSize(), 1, "one entry");
        s.analyse(a, "inst-1", "balap");
        s.analyse(a, "inst-2", "");
        Check.eq(s.cacheSize(), 3, "profile and installation in the key");
        write(a, hex("03 0E 06 00 00 80 3F 03 00 00 93 0A"));
        CleoDependencyScanner.Report r3 = s.analyse(a, "inst-1", "");
        Check.eq(r3.verdict, CleoDependencyScanner.Verdict.UNSUPPORTED_COMMAND_DETECTED, "the edited file");
        CleoDependencyScanner other = CleoDependencyScanner.parse(read(ASSETS + "cleo_opcode_table.tsv"),
                read(ASSETS + "cleo_ext_registry.tsv") + "\n");
        Check.that(!other.version.equals(s.version), "another registry, another version (no reuse)");

        Check.begin("the Plugin Manager's report: a script's static status, DISABLED by policy, never runtime",
                "REG-133");
        File game = new File(scratch, "game");
        write(new File(game, "CLEO/b.cs"), hex("01 00 04 00 93 0A"));
        write(new File(game, ".gtaind/plugins.conf"), ("gtaind-plugins 1\ndisable cleo/b.cs\n")
                .getBytes(StandardCharsets.UTF_8));
        CompatibilityReport report = CompatibilityReport.build(PluginScanner.scan(game, true, true),
                PluginPolicyFile.read(game), RuntimeStatus.read(game, "s1"), s, "inst-1", "");
        String text = report.text("Test", game, "1.1.0");
        Check.that(text.contains("pindai: UNSUPPORTED COMMAND DETECTED"), text);
        Check.that(text.contains("pindai: DISABLED"), text);
        Check.that(text.contains("Dependensi CLEO (analisis statis, bukan bukti berjalan"), "static, said so");
        Check.that(text.contains("a.cs butuh: 0E03 PERLIN_NOISE"), "the missing command named");
        Check.eq(report.count(CleoDependencyScanner.Verdict.DISABLED), 1, "disabled count");
        Check.that(report.extensionLines().contains("63 dari 318"), report.extensionLines());
        Check.that(!text.contains("RUNNING") && !text.contains("LOADED"), "no runtime claim without a session");
        CompatibilityReport bare = CompatibilityReport.build(PluginScanner.scan(game, true, true),
                PluginPolicyFile.read(game), RuntimeStatus.read(game, "s1"));
        Check.that(bare.extensionLines().contains("tidak terbaca"), "no registry: unknown, not supported");

        Check.begin("GateActivity: the registry's counts in BUILT-IN SYSTEMS, the scan off the UI thread", "REG-133");
        String gate = read(System.getProperty("gtaind.javasrc", "port/android/app/src/main/java")
                + "/mu/alma/gtasa/port/GateActivity.java").replace("\r\n", "\n");
        Check.that(!gate.contains("belum ada dukungan native di build ini"), "no static CLEO+ text left");
        Check.that(gate.contains("+ r.extensionLines(), 12f"), "BUILT-IN SYSTEMS from the registry");
        int exec = gate.indexOf("libraryWork.execute(() -> {", gate.indexOf("private void refreshPluginReport()"));
        int load = gate.indexOf("CleoDependencyScanner.fromStreams(", exec);
        int build = gate.indexOf("cleoScanner, installationId,", exec);
        int post = gate.indexOf("handler.post(", exec);
        Check.that(exec > 0 && exec < load && load < build && build < post, "assets read and scripts walked "
                + "on the background executor, before the UI is told");

        Check.begin("reference scripts (read only): the same walk as the C++ walker, a verdict for every one",
                "REG-126,REG-132");
        File ref = new File(GAME + "CLEO/turn_indicators2.1.cs");
        if (!ref.isFile())
            System.out.println("SKIP turn_indicators2.1.cs: not on this PC");
        else {
            CleoDependencyScanner.Walk w = s.walk(CleoDependencyScanner.readFile(ref));
            Check.eq(w.describe(), "complete uses=0001:1,0002:13,0006:12,0007:4,000A:23,0012:4,0013:5,0017:2,"
                    + "0019:6,0021:2,0025:1,0029:2,0031:2,0039:17,003B:4,0043:2,004D:34,0050:4,0051:2,005A:1,0063:11,"
                    + "0085:5,0093:2,00AA:1,00D6:32,00DD:3,00DF:1,0137:3,0256:1,03C0:1,046C:2,04A7:1,04C8:1,050A:2,"
                    + "0604:2,0656:1,0686:1,068D:2,068E:2,09AE:1,0A8D:19,0A8E:7,0A97:1,0A9F:1,0AA5:10,0AA8:4,0AB0:4,"
                    + "0AC6:3,0AC7:10,0AE2:2", "the C++ walker's answer (test_cleo_script_walker)");
            Check.eq(s.analyse(CleoDependencyScanner.readFile(ref)).verdict,
                    CleoDependencyScanner.Verdict.POTENTIALLY_COMPATIBLE, "the turn signals need no CLEO+");
            File[] all = new File(GAME + "CLEO").listFiles();
            int[] count = new int[CleoDependencyScanner.Verdict.values().length];
            int scripts = 0;
            if (all != null)
                for (File f : all)
                    if (f.getName().toLowerCase(java.util.Locale.ROOT).endsWith(".cs")) {
                        count[s.analyse(CleoDependencyScanner.readFile(f)).verdict.ordinal()]++;
                        scripts++;
                    }
            StringBuilder b = new StringBuilder("  GTA EI CLEO/*.cs: " + scripts);
            for (CleoDependencyScanner.Verdict v : CleoDependencyScanner.Verdict.values())
                b.append(", ").append(v.label).append(' ').append(count[v.ordinal()]);
            System.out.println(b);
            Check.that(scripts > 0, "scripts scanned");
        }
    }
}
