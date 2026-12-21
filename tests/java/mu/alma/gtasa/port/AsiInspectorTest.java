// PRODUCTION: AsiInspector.java
package mu.alma.gtasa.port;

import java.io.File;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.Arrays;
import java.util.Locale;
import java.util.Random;

/**
 * v1.1.0 (55) P11: the ASI Compatibility Inspector (REG-195..REG-197): Windows PE (machine, import DLLs, entry
 * names, the built-in equivalent of a known GTA EI .asi, never anything that runs), ELF (ABI, DT_NEEDED, the
 * libraries Android lacks, the entry points that decide what asi_loader.cpp calls), malformed files never
 * throwing, and the launcher's wiring (read, never loaded; the PoC switch off by default).
 */
public class AsiInspectorTest {
    static final String GAME = "C:/Program Files (x86)/GTAind Naufal/GTA Extreme Indonesia v7.1/";

    /** the Java sources the suite runs against (mutate.py hands its copy in gtaind.javasrc) */
    static final String SRC = System.getProperty("gtaind.javasrc", "port/android/app/src/main/java");

    static String read(String path) throws Exception {
        return new String(Files.readAllBytes(Paths.get(path)), StandardCharsets.UTF_8).replace("\r\n", "\n");
    }

    // ---- little-endian writers ----

    static void p16(byte[] b, int at, int v) {
        b[at] = (byte) v;
        b[at + 1] = (byte) (v >> 8);
    }

    static void p32(byte[] b, int at, long v) {
        for (int i = 0; i < 4; i++)
            b[at + i] = (byte) (v >> (8 * i));
    }

    static void p64(byte[] b, int at, long v) {
        for (int i = 0; i < 8; i++)
            b[at + i] = (byte) (v >> (8 * i));
    }

    static void str(byte[] b, int at, String s) {
        byte[] t = s.getBytes(StandardCharsets.US_ASCII);
        System.arraycopy(t, 0, b, at, t.length);
        b[at + t.length] = 0;
    }

    /** a PE32 (or PE32+) DLL: one section at RVA 0x1000, two imports, an export table with the given names */
    static byte[] pe(int machine, boolean plus, String... exportNames) {
        byte[] b = new byte[0x600];
        b[0] = 'M';
        b[1] = 'Z';
        p32(b, 0x3C, 0x40);
        b[0x40] = 'P';
        b[0x41] = 'E';
        int coff = 0x44, opt = coff + 20, optSize = plus ? 0xF0 : 0xE0;
        p16(b, coff, machine);
        p16(b, coff + 2, 1);
        p16(b, coff + 16, optSize);
        p16(b, opt, plus ? 0x20B : 0x10B);
        int dirs = opt + (plus ? 112 : 96);
        p32(b, dirs, exportNames.length > 0 ? 0x1080 : 0);
        p32(b, dirs + 4, 40);
        p32(b, dirs + 8, 0x1000);
        p32(b, dirs + 12, 60);
        int sec = opt + optSize;
        str(b, sec, ".rdata");
        p32(b, sec + 8, 0x400);
        p32(b, sec + 12, 0x1000);
        p32(b, sec + 16, 0x400);
        p32(b, sec + 20, 0x200);
        int raw = 0x200;  // RVA 0x1000
        p32(b, raw, 0x1200);           // OriginalFirstThunk
        p32(b, raw + 12, 0x1100);      // Name
        p32(b, raw + 20, 0x1200);
        p32(b, raw + 20 + 12, 0x1110);
        str(b, raw + 0x100, "KERNEL32.dll");
        str(b, raw + 0x110, "USER32.dll");
        if (exportNames.length > 0) {
            p32(b, raw + 0x80 + 24, exportNames.length);
            p32(b, raw + 0x80 + 32, 0x1180);
            for (int i = 0; i < exportNames.length; i++) {
                p32(b, raw + 0x180 + 4 * i, 0x1300 + 0x20 * i);
                str(b, raw + 0x300 + 0x20 * i, exportNames[i]);
            }
        }
        return b;
    }

    static final class Sym {
        final String name;
        final int bind, shndx;

        Sym(String name, int bind, int shndx) {
            this.name = name;
            this.bind = bind;
            this.shndx = shndx;
        }
    }

    static Sym def(String name) {
        return new Sym(name, 1, 7);
    }

    /** an ELF shared library: PT_LOAD over the file, PT_DYNAMIC with DT_NEEDED, .dynstr and .dynsym sections */
    static byte[] elf(boolean wide, int machine, int type, String[] needed, Sym... syms) {
        byte[] b = new byte[0x800];
        b[0] = 0x7F;
        b[1] = 'E';
        b[2] = 'L';
        b[3] = 'F';
        b[4] = (byte) (wide ? 2 : 1);
        b[5] = 1;
        b[6] = 1;
        p16(b, 16, type);
        p16(b, 18, machine);
        int strtab = 0x100, dyn = 0x200, dynsym = 0x300, sh = 0x500;
        // .dynstr
        StringBuilder names = new StringBuilder("\0");
        int[] neededOff = new int[needed.length];
        for (int i = 0; i < needed.length; i++) {
            neededOff[i] = names.length();
            names.append(needed[i]).append('\0');
        }
        int[] symOff = new int[syms.length];
        for (int i = 0; i < syms.length; i++) {
            symOff[i] = names.length();
            names.append(syms[i].name).append('\0');
        }
        byte[] n = names.toString().getBytes(StandardCharsets.US_ASCII);
        System.arraycopy(n, 0, b, strtab, n.length);
        // dynamic
        int ent = wide ? 16 : 8, at = dyn;
        long[][] tags = new long[needed.length + 3][];
        for (int i = 0; i < needed.length; i++)
            tags[i] = new long[]{1, neededOff[i]};
        tags[needed.length] = new long[]{5, strtab};
        tags[needed.length + 1] = new long[]{10, n.length};
        tags[needed.length + 2] = new long[]{0, 0};
        for (long[] t : tags) {
            if (wide) {
                p64(b, at, t[0]);
                p64(b, at + 8, t[1]);
            } else {
                p32(b, at, t[0]);
                p32(b, at + 4, t[1]);
            }
            at += ent;
        }
        int dynSize = at - dyn;
        // dynsym: the null symbol, then ours
        int symEnt = wide ? 24 : 16;
        for (int i = 0; i < syms.length; i++) {
            int s = dynsym + symEnt * (i + 1);
            p32(b, s, symOff[i]);
            b[s + (wide ? 4 : 12)] = (byte) (syms[i].bind << 4 | 2);
            p16(b, s + (wide ? 6 : 14), syms[i].shndx);
        }
        int symSize = symEnt * (syms.length + 1);
        // program headers right after the ELF header
        int phoff = wide ? 64 : 52, phent = wide ? 56 : 32;
        int shent = wide ? 64 : 40;
        if (wide) {
            p64(b, 32, phoff);
            p64(b, 40, sh);
            p16(b, 54, phent);
            p16(b, 56, 2);
            p16(b, 58, shent);
            p16(b, 60, 3);
        } else {
            p32(b, 28, phoff);
            p32(b, 32, sh);
            p16(b, 42, phent);
            p16(b, 44, 2);
            p16(b, 46, shent);
            p16(b, 48, 3);
        }
        long[][] ph = {{1, 0, 0, b.length}, {2, dyn, dyn, dynSize}};
        for (int i = 0; i < 2; i++) {
            int p = phoff + phent * i;
            p32(b, p, ph[i][0]);
            if (wide) {
                p64(b, p + 8, ph[i][1]);
                p64(b, p + 16, ph[i][2]);
                p64(b, p + 32, ph[i][3]);
            } else {
                p32(b, p + 4, ph[i][1]);
                p32(b, p + 8, ph[i][2]);
                p32(b, p + 16, ph[i][3]);
            }
        }
        // sections: null, .dynstr (1), .dynsym (2, linked to 1)
        long[][] secs = {{3, strtab, n.length, 0, 0}, {11, dynsym, symSize, 1, symEnt}};
        for (int i = 0; i < 2; i++) {
            int s = sh + shent * (i + 1);
            p32(b, s + 4, secs[i][0]);
            if (wide) {
                p64(b, s + 24, secs[i][1]);
                p64(b, s + 32, secs[i][2]);
                p32(b, s + 40, secs[i][3]);
                p64(b, s + 56, secs[i][4]);
            } else {
                p32(b, s + 16, secs[i][1]);
                p32(b, s + 20, secs[i][2]);
                p32(b, s + 24, secs[i][3]);
                p32(b, s + 36, secs[i][4]);
            }
        }
        return b;
    }

    static final String[] LIBC = {"libc.so", "libm.so"};

    public static void main(String[] args) throws Exception {
        Check.begin("Windows PE: machine, import DLLs, entry names, the built-in equivalent; never native", "REG-195");
        AsiInspector.Report w = AsiInspector.inspect("CLEO.asi", pe(0x14C, false, "InitializeASI", "Other"), true);
        Check.eq(w.verdict, AsiInspector.Verdict.WINDOWS_PE, "an MZ file is Windows PE");
        Check.eq(w.format, "PE32 i386", "the machine");
        Check.eq(w.needs, Arrays.asList("KERNEL32.dll", "USER32.dll"), "the import descriptors, to the zero one");
        Check.eq(w.exports, Arrays.asList("InitializeASI"), "only the entry names are kept");
        Check.that(w.builtIn.startsWith("CLEO bawaan"), "cleo.asi's equivalent, case ignored");
        Check.that(w.summary().contains("Padanan: CLEO bawaan"), "the summary names it");
        Check.that(w.details().contains("Import DLL: KERNEL32.dll, USER32.dll"), "the details list the DLLs");
        Check.that(w.details().endsWith("Analisis statis: bukan bukti plugin berjalan."), "never a runtime claim");
        Check.that(!w.truncated, "a whole file");
        AsiInspector.Report x64 = AsiInspector.inspect("plugin.asi", pe(0x8664, true), false);
        Check.eq(x64.format, "PE32+ x64", "PE32+");
        Check.eq(x64.verdict, AsiInspector.Verdict.WINDOWS_PE, "x64 is Windows PE too");
        Check.eq(x64.builtIn, "", "an unknown name has no equivalent");
        Check.that(x64.exports.isEmpty(), "no export table");
        AsiInspector.Report arm = AsiInspector.inspect("plugin.asi", pe(0xAA64, true), true);
        Check.eq(arm.verdict, AsiInspector.Verdict.WINDOWS_PE, "a Windows arm64 DLL is still not an Android library");
        AsiInspector.Report mz = AsiInspector.inspect("x.asi", new byte[]{'M', 'Z'}, true);
        Check.that(mz.verdict == AsiInspector.Verdict.WINDOWS_PE && mz.truncated, "MZ alone: PE, cut short");
        byte[] badRva = pe(0x14C, false, "InitializeASI");
        p32(badRva, 0x200 + 12, 0x7FFFFFF0L);  // an import name outside every section
        p32(badRva, 0x58 + 96 + 8, 0x1000);
        AsiInspector.Report bad = AsiInspector.inspect("x.asi", badRva, true);
        Check.eq(bad.needs, Arrays.asList("USER32.dll"), "a name outside the file is skipped");
        for (String k : AsiInspector.KNOWN.keySet())
            Check.that(k.equals(k.toLowerCase(Locale.ROOT)) && k.endsWith(".asi"), "database key " + k);

        // the reference game's own .asi files, read only
        File game = new File(GAME);
        File[] files = game.listFiles();
        if (files == null)
            System.out.println("SKIP GTA EI reference folder: not on this PC");
        else {
            int seen = 0;
            Arrays.sort(files);
            for (File f : files) {
                if (!f.isFile() || !f.getName().toLowerCase(Locale.ROOT).endsWith(".asi"))
                    continue;
                seen++;
                AsiInspector.Report r = AsiInspector.inspect(f, true);
                Check.eq(r.verdict, AsiInspector.Verdict.WINDOWS_PE, f.getName() + " is Windows PE");
                Check.eq(r.format, "PE32 i386", f.getName() + " is 32-bit x86");
                Check.that(!r.needs.isEmpty(), f.getName() + " imports DLLs");
                boolean kernel = false;
                for (String dll : r.needs)
                    kernel |= dll.equalsIgnoreCase("KERNEL32.dll");
                Check.that(kernel, f.getName() + " imports KERNEL32.dll");
                String lower = f.getName().toLowerCase(Locale.ROOT);
                Check.eq(r.builtIn.isEmpty(), !AsiInspector.KNOWN.containsKey(lower),
                        f.getName() + ": an equivalent only when the database has one");
            }
            Check.that(seen >= 9, "the GTA EI folder's .asi files (got " + seen + ")");
            File wshps = new File(GAME + "wshps.asi");
            if (wshps.isFile())
                Check.eq(AsiInspector.inspect(wshps, true).builtIn, "", "wshps.asi: nothing verified, nothing claimed");
            File cleo = new File(GAME + "CLEO.asi");
            if (cleo.isFile())
                Check.that(!AsiInspector.inspect(cleo, true).builtIn.isEmpty(), "CLEO.asi: the built-in CLEO");
        }

        Check.begin("ELF: the ABI, DT_NEEDED and what Android lacks, the entry points that decide the call", "REG-196");
        byte[] apiLib = elf(true, 183, 3, new String[]{"libc.so", "libfoo.so"}, def("GtaIndPluginInit"),
                def("helper"), def("InitializeASI"), def("GtaIndPluginGetApiVersion"));
        AsiInspector.Report a = AsiInspector.inspect("plugin.so", apiLib, true);
        Check.eq(a.verdict, AsiInspector.Verdict.NATIVE_API, "both API exports");
        Check.eq(a.format, "ELF64 arm64", "the format");
        Check.eq(a.exports, Arrays.asList("InitializeASI", "GtaIndPluginGetApiVersion", "GtaIndPluginInit"),
                "the entry points, in a fixed order");
        Check.eq(a.needs, Arrays.asList("libc.so", "libfoo.so"), "DT_NEEDED");
        Check.eq(a.missing, Arrays.asList("libfoo.so"), "a library neither Android nor the APK has");
        Check.that(a.summary().contains("Library tidak tersedia: libfoo.so"), "the summary warns");
        AsiInspector.Report legacy = AsiInspector.inspect("old.so", elf(true, 183, 3, LIBC, def("InitializeASI")), true);
        Check.eq(legacy.verdict, AsiInspector.Verdict.NATIVE_ASI, "InitializeASI only: a v1.0.x plugin");
        Check.that(legacy.missing.isEmpty(), "libc and libm are there");
        AsiInspector.Report half = AsiInspector.inspect("half.so", elf(true, 183, 3, LIBC, def("GtaIndPluginInit")),
                true);
        Check.eq(half.verdict, AsiInspector.Verdict.NATIVE_NO_ENTRY, "GtaIndPluginInit alone is no entry (PlanAsiLoad)");
        AsiInspector.Report undef = AsiInspector.inspect("u.so", elf(true, 183, 3, LIBC,
                new Sym("InitializeASI", 1, 0)), true);
        Check.eq(undef.verdict, AsiInspector.Verdict.NATIVE_NO_ENTRY, "an undefined symbol is an import, not an export");
        AsiInspector.Report local = AsiInspector.inspect("l.so", elf(true, 183, 3, LIBC,
                new Sym("InitializeASI", 0, 7)), true);
        Check.eq(local.verdict, AsiInspector.Verdict.NATIVE_NO_ENTRY, "a local symbol is not exported");
        AsiInspector.Report weak = AsiInspector.inspect("w.so", elf(true, 183, 3, LIBC,
                new Sym("InitializeASI", 2, 7)), true);
        Check.eq(weak.verdict, AsiInspector.Verdict.NATIVE_ASI, "a weak definition is exported");
        byte[] v7 = elf(false, 40, 3, LIBC, def("InitializeASI"));
        Check.eq(AsiInspector.inspect("v7.so", v7, true).verdict, AsiInspector.Verdict.WRONG_ABI,
                "armv7 for an arm64 game");
        AsiInspector.Report v7ok = AsiInspector.inspect("v7.so", v7, false);
        Check.eq(v7ok.verdict, AsiInspector.Verdict.NATIVE_ASI, "armv7 for an armv7 game");
        Check.eq(v7ok.format, "ELF32 arm", "ELF32");
        Check.eq(v7ok.needs, Arrays.asList(LIBC), "ELF32 DT_NEEDED");
        Check.eq(AsiInspector.inspect("a.so", apiLib, false).verdict, AsiInspector.Verdict.WRONG_ABI,
                "arm64 for an armv7 game");
        Check.eq(AsiInspector.inspect("x.so", elf(true, 62, 3, LIBC, def("InitializeASI")), true).verdict,
                AsiInspector.Verdict.WRONG_ABI, "x86_64");
        AsiInspector.Report exec = AsiInspector.inspect("e.so", elf(true, 183, 2, LIBC, def("InitializeASI")), true);
        Check.that(exec.verdict == AsiInspector.Verdict.WRONG_ABI && exec.format.contains("bukan shared library"),
                "an executable is not a plugin");
        byte[] big = elf(true, 183, 3, LIBC, def("InitializeASI"));
        big[5] = 2;
        Check.eq(AsiInspector.inspect("b.so", big, true).verdict, AsiInspector.Verdict.INVALID, "big-endian");
        Check.eq(AsiInspector.inspect("t.so", "plain text".getBytes(StandardCharsets.US_ASCII), true).verdict,
                AsiInspector.Verdict.INVALID, "not a library");
        Check.eq(AsiInspector.inspect("e.so", new byte[0], true).verdict, AsiInspector.Verdict.INVALID, "empty");
        byte[] cut = Arrays.copyOf(apiLib, 0x220);
        AsiInspector.Report c = AsiInspector.inspect("c.so", cut, true);
        Check.that(c.truncated, "a file that ends inside its tables says so");

        // malformed input never throws (seeded: the same bytes every run)
        Random rnd = new Random(55);
        byte[][] seeds = {apiLib, v7, pe(0x14C, false, "InitializeASI"), pe(0x8664, true, "InitializeASI")};
        int thrown = 0;
        for (int i = 0; i < 4000; i++) {
            byte[] s = seeds[i % seeds.length].clone();
            int edits = 1 + rnd.nextInt(16);
            for (int e = 0; e < edits; e++)
                s[rnd.nextInt(s.length)] = (byte) rnd.nextInt(256);
            if (rnd.nextInt(4) == 0)
                s = Arrays.copyOf(s, rnd.nextInt(s.length));
            try {
                AsiInspector.Report r = AsiInspector.inspect("f.so", s, rnd.nextBoolean());
                r.summary();
                r.details();
            } catch (RuntimeException ex) {
                thrown++;
            }
        }
        Check.eq(thrown, 0, "4000 damaged files, no exception");

        Check.begin("the launcher: headers read on the background executor, never loaded; the PoC switch off", "REG-197");
        String gate = read(SRC + "/mu/alma/gtasa/port/GateActivity.java");
        int work = gate.indexOf("private void refreshPluginReport()");
        int post = gate.indexOf("handler.post(", work);
        int scan = gate.indexOf("asi.put(row.item.rel, AsiInspector.inspect(row.item.file, abi64));", work);
        Check.that(work >= 0 && scan > gate.indexOf("libraryWork.execute(", work) && scan < post,
                "inspected on libraryWork, before the UI is told");
        Check.that(gate.contains("row.item.kind == PluginScanner.Kind.ASI || row.item.kind == PluginScanner.Kind.WINDOWS"),
                "native and Windows plugin files are inspected");
        Check.that(gate.contains("out.append(\"asi_poc=\").append(prefs.getBoolean(LauncherSettings.KEY_ASI_POC, false)"),
                "launcher.conf asi_poc, off unless switched on");
        Check.that(gate.contains("Switch poc = ui.toggle(prefs.getBoolean(LauncherSettings.KEY_ASI_POC, false));"),
                "the switch shows the same default");
        Check.that(!gate.contains("System.loadLibrary(\"gtaind_poc\")"), "the launcher never loads the PoC");
        String settings = read(SRC + "/mu/alma/gtasa/port/LauncherSettings.java");
        Check.that(settings.contains("static final String KEY_ASI_POC = \"asi_poc\";"), "the key");
        String src = read(SRC + "/mu/alma/gtasa/port/AsiInspector.java");
        Check.that(!src.contains("System.load") && !src.contains("Runtime.getRuntime"), "the inspector runs nothing");
        Check.finish("AsiInspectorTest");
    }
}
