// PRODUCTION: AsiInspector.java AsiAdapterRegistry.java CacmodsSetting.java
package mu.alma.gtasa.port;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Random;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * v1.1.0 (56) P09/P10.
 * REG-273: Layer B: PE imports per DLL (names and ordinals, PE32 and PE32+), traits, SHA-256; malformed files bounded.
 * REG-274: the launcher's adapter table is the game's asi_adapters.h (ids, labels, support, fingerprint, statuses).
 * REG-275: the Plugin Manager's status and columns, never claiming a runtime result.
 * REG-276: the cacmods settings per installation, launcher.conf, the file match, the in-game menu, the wiring.
 */
public final class AsiAdapterTest {

    private static String read(String path) {
        try {
            return new String(Files.readAllBytes(Paths.get(path)), StandardCharsets.UTF_8).replace("\r", "");
        } catch (IOException e) {
            return "";
        }
    }

    private static String javaSrc() {
        return System.getProperty("gtaind.javasrc", "port/android/app/src/main/java");
    }

    // ---- a synthetic PE: one section holding the import table and extra strings ----------------------------------

    private static void put16(byte[] b, int at, int v) {
        b[at] = (byte) v;
        b[at + 1] = (byte) (v >> 8);
    }

    private static void put32(byte[] b, int at, long v) {
        for (int i = 0; i < 4; i++)
            b[at + i] = (byte) (v >> (8 * i));
    }

    /** imports: dll -> functions ("#n" an ordinal); extra: strings put in the section. */
    static byte[] pe(boolean plus, Map<String, String[]> imports, String extra) {
        final int va = 0x1000, raw = 0x200;
        int width = plus ? 8 : 4;
        byte[] sec = new byte[0x4000];
        int dlls = imports.size();
        int at = (dlls + 1) * 20;  // descriptors, then thunks, then names
        int[] ilt = new int[dlls];
        int i = 0;
        for (Map.Entry<String, String[]> e : imports.entrySet()) {
            ilt[i++] = at;
            at += (e.getValue().length + 1) * width;
        }
        i = 0;
        for (Map.Entry<String, String[]> e : imports.entrySet()) {
            int d = i * 20;
            put32(sec, d, va + ilt[i]);
            int t = ilt[i];
            for (String fn : e.getValue()) {
                if (fn.startsWith("#")) {
                    put32(sec, t, Integer.parseInt(fn.substring(1)));
                    if (plus)
                        put32(sec, t + 4, 0x80000000L);
                    else
                        sec[t + 3] |= (byte) 0x80;
                } else {
                    put32(sec, t, va + at);
                    byte[] n = fn.getBytes(StandardCharsets.US_ASCII);
                    System.arraycopy(n, 0, sec, at + 2, n.length);
                    at += 2 + n.length + 1;
                }
                t += width;
            }
            byte[] name = e.getKey().getBytes(StandardCharsets.US_ASCII);
            put32(sec, d + 12, va + at);
            System.arraycopy(name, 0, sec, at, name.length);
            at += name.length + 1;
            i++;
        }
        if (extra != null) {
            byte[] x = extra.getBytes(StandardCharsets.US_ASCII);
            System.arraycopy(x, 0, sec, at, x.length);
            at += x.length + 1;
        }
        int optSize = plus ? 240 : 224;
        byte[] f = new byte[raw + sec.length];
        f[0] = 'M';
        f[1] = 'Z';
        put32(f, 0x3C, 0x40);
        f[0x40] = 'P';
        f[0x41] = 'E';
        int coff = 0x44;
        put16(f, coff, plus ? 0x8664 : 0x14C);
        put16(f, coff + 2, 1);
        put16(f, coff + 16, optSize);
        int opt = coff + 20;
        put16(f, opt, plus ? 0x20B : 0x10B);
        int dirs = opt + (plus ? 112 : 96);
        put32(f, dirs - 4, 16);
        put32(f, dirs + 8, va);                 // import directory
        put32(f, dirs + 12, (dlls + 1) * 20);
        int s = opt + optSize;
        byte[] n = ".idata".getBytes(StandardCharsets.US_ASCII);
        System.arraycopy(n, 0, f, s, n.length);
        put32(f, s + 8, sec.length);
        put32(f, s + 12, va);
        put32(f, s + 16, sec.length);
        put32(f, s + 20, raw);
        System.arraycopy(sec, 0, f, raw, sec.length);
        return f;
    }

    static String sha(byte[] d) throws Exception {
        byte[] h = MessageDigest.getInstance("SHA-256").digest(d);
        StringBuilder b = new StringBuilder();
        for (byte x : h)
            b.append(String.format(Locale.ROOT, "%02x", x & 0xFF));
        return b.toString();
    }

    private static void layerB() throws Exception {
        Check.begin("Layer B: imports, traits, fingerprint", "REG-273");
        for (boolean plus : new boolean[]{false, true}) {
            Map<String, String[]> imp = new LinkedHashMap<String, String[]>();
            imp.put("d3dx9_43.dll", new String[]{"D3DXCreateTextureFromFileInMemoryEx", "D3DXQuaternionMultiply"});
            imp.put("USER32.dll", new String[]{"GetAsyncKeyState", "GetKeyState", "#5"});
            imp.put("KERNEL32.dll", new String[]{"CreateThread", "VirtualProtect", "CreateFileW"});
            byte[] d = pe(plus, imp, "imgui_impl_dx9\0samp.dll\0");
            AsiInspector.Report r = AsiInspector.inspect("x.asi", d, true);
            String tag = plus ? " (PE32+)" : " (PE32)";
            Check.eq(r.verdict, AsiInspector.Verdict.WINDOWS_PE, "PE" + tag);
            Check.that(r.format.startsWith(plus ? "PE32+ x64" : "PE32 i386"), "format" + tag + ": " + r.format);
            Check.eq(r.needs.size(), 3, "three DLLs" + tag);
            Check.that(r.apis.contains("USER32.dll!GetAsyncKeyState") && r.apis.contains("USER32.dll!#5")
                    && r.apis.contains("d3dx9_43.dll!D3DXQuaternionMultiply"), "names and ordinals" + tag + " " + r.apis);
            Check.eq(r.apis.size(), 8, "every function" + tag);
            for (AsiInspector.Trait t : new AsiInspector.Trait[]{AsiInspector.Trait.D3DX9, AsiInspector.Trait.WIN32_INPUT,
                    AsiInspector.Trait.THREADS, AsiInspector.Trait.MEMORY_PATCH, AsiInspector.Trait.FILES,
                    AsiInspector.Trait.IMGUI, AsiInspector.Trait.SAMP})
                Check.that(r.traits.contains(t), t + tag);
            Check.that(!r.traits.contains(AsiInspector.Trait.DIRECT3D9) && !r.traits.contains(AsiInspector.Trait.PLUGIN_SDK),
                    "nothing claimed that is not there" + tag);
            Check.eq(r.sha256, sha(d), "SHA-256" + tag);
            Check.that(r.details().contains("Dibuat untuk: ") && r.details().contains("SHA-256: " + r.sha256),
                    "details" + tag);
        }
        Map<String, String[]> d3d = new LinkedHashMap<String, String[]>();
        d3d.put("d3d9.dll", new String[]{"Direct3DCreate9"});
        AsiInspector.Report r = AsiInspector.inspect("y.asi", pe(false, d3d, "plugin_sa"), true);
        Check.that(r.traits.contains(AsiInspector.Trait.DIRECT3D9) && r.traits.contains(AsiInspector.Trait.PLUGIN_SDK),
                "d3d9 import, plugin-sdk string");
        // more functions than MAX_APIS: kept to the bound, marked cut
        Map<String, String[]> many = new LinkedHashMap<String, String[]>();
        String[] ords = new String[AsiInspector.MAX_APIS + 300];
        for (int i = 0; i < ords.length; i++)
            ords[i] = "#" + (i + 1);
        many.put("ORD.dll", ords);
        AsiInspector.Report cut = AsiInspector.inspect("many.asi", pe(false, many, null), true);
        Check.eq(cut.apis.size(), AsiInspector.MAX_APIS, "functions bounded");
        Check.that(cut.truncated, "marked cut");
        // an ELF is never given PE traits
        byte[] elf = new byte[64];
        elf[0] = 0x7F;
        elf[1] = 'E';
        elf[2] = 'L';
        elf[3] = 'F';
        Check.that(AsiInspector.inspect("z.so", elf, true).traits.isEmpty(), "ELF: no PE traits");
        // malformed: 4000 broken copies, never an exception, the tables bounded
        Map<String, String[]> big = new LinkedHashMap<String, String[]>();
        big.put("KERNEL32.dll", new String[]{"CreateThread", "Sleep", "GetTickCount"});
        byte[] good = pe(false, big, null);
        Random rnd = new Random(56);
        int ok = 0;
        for (int i = 0; i < 4000; i++) {
            byte[] b = good.clone();
            int flips = 1 + rnd.nextInt(24);
            for (int k = 0; k < flips; k++)
                b[rnd.nextInt(0x400)] = (byte) rnd.nextInt(256);
            if (rnd.nextInt(4) == 0)
                b = java.util.Arrays.copyOf(b, rnd.nextInt(b.length));
            try {
                AsiInspector.Report m = AsiInspector.inspect("m.asi", b, true);
                if (m.apis.size() <= AsiInspector.MAX_APIS && m.needs.size() <= AsiInspector.MAX_NAMES)
                    ok++;
            } catch (RuntimeException e) {
                Check.that(false, "exception on broken copy " + i + ": " + e);
            }
        }
        Check.eq(ok, 4000, "4000 broken files bounded");
        // GTA Extreme Indonesia's own .asi files, read-only where they are (skipped when absent)
        File ei = new File("C:/Program Files (x86)/GTAind Naufal/GTA Extreme Indonesia v7.1");
        File[] asis = ei.listFiles((dir, name) -> name.toLowerCase(Locale.ROOT).endsWith(".asi"));
        if (asis == null || asis.length == 0)
            System.out.println("    SKIP GTA Extreme Indonesia .asi: not on this machine");
        else
            for (File f : asis) {
                AsiInspector.Report e = AsiInspector.inspect(f, true);
                Check.eq(e.verdict, AsiInspector.Verdict.WINDOWS_PE, f.getName() + " PE");
                Check.eq(e.sha256.length(), 64, f.getName() + " fingerprinted");
                Check.that(AsiAdapterRegistry.find(e.sha256) == null, f.getName() + ": no adapter claimed");
            }
        // the real cacmods.asi, if the P10 analysis copy is there (scratch, never in the repo)
        File cac = new File("C:/Users/Administrator/AppData/Local/Temp/gtaind_v56_tests/p10_cacmods_ref/cacmods.asi");
        if (!cac.isFile())
            System.out.println("    SKIP cacmods.asi: the analysis copy is not there");
        else {
            AsiInspector.Report c = AsiInspector.inspect(cac, true);
            Check.eq(c.sha256, AsiAdapterRegistry.CACMODS.sha256, "cacmods fingerprint");
            Check.eq(cac.length(), AsiAdapterRegistry.CACMODS.size, "cacmods size");
            for (AsiInspector.Trait t : new AsiInspector.Trait[]{AsiInspector.Trait.D3DX9, AsiInspector.Trait.WIN32_INPUT,
                    AsiInspector.Trait.IMGUI, AsiInspector.Trait.SAMP, AsiInspector.Trait.THREADS})
                Check.that(c.traits.contains(t), "cacmods " + t);
            Check.that(c.apis.contains("USER32.dll!GetAsyncKeyState"), "cacmods reads keys");
        }
    }

    private static void sync() {
        Check.begin("the same table as asi_adapters.h", "REG-274");
        String h = read("port/linux/platform/asi_adapters.h");
        Check.that(!h.isEmpty(), "header read");
        Matcher m = Pattern.compile("\\{\"([a-z_]+)\", \"([^\"]+)\", SUPPORT_([A-Z]+),").matcher(h);
        List<String[]> rows = new ArrayList<String[]>();
        while (m.find())
            rows.add(new String[]{m.group(1), m.group(2), m.group(3)});
        List<AsiAdapterRegistry.Feature> fs = new ArrayList<>();
        for (AsiAdapterRegistry.Adapter adapter : AsiAdapterRegistry.ADAPTERS) {
            Check.that(h.contains("{\"" + adapter.id + "\", \"" + adapter.file + "\", \"" + adapter.sha256 + "\""),
                    "native fingerprint " + adapter.id);
            java.util.Collections.addAll(fs, adapter.features);
        }
        Check.eq(rows.size(), fs.size(), "feature count");
        for (int i = 0; i < Math.min(rows.size(), fs.size()); i++) {
            Check.eq(fs.get(i).id, rows.get(i)[0], "id " + i);
            Check.eq(fs.get(i).label, rows.get(i)[1], "label " + i);
            Check.eq(fs.get(i).support.name(), rows.get(i)[2], "support " + fs.get(i).id);
        }
        Check.that(h.contains("{\"cacmods\", \"cacmods.asi\", \"" + AsiAdapterRegistry.CACMODS.sha256 + "\""),
                "fingerprint");
        Matcher names = Pattern.compile("kNames\\[STATUS_COUNT\\] = \\{([^}]*)\\}").matcher(h.replace("\n", " "));
        Check.that(names.find(), "status names");
        String[] native_ = names.group(1).replace("\"", "").replace(" ", "").split(",");
        AsiAdapterRegistry.Status[] java = AsiAdapterRegistry.Status.values();
        Check.eq(native_.length, java.length, "status count");
        for (int i = 0; i < java.length && i < native_.length; i++)
            Check.eq(java[i].id, native_[i], "status " + i);
        Check.eq(AsiAdapterRegistry.find(AsiAdapterRegistry.CACMODS.sha256.toUpperCase(Locale.ROOT)),
                AsiAdapterRegistry.CACMODS, "any case");
        Check.eq(AsiAdapterRegistry.find("00"), null, "short");
        Check.that(AsiAdapterRegistry.featureText(AsiAdapterRegistry.CACMODS).contains("Auto Bike Spam — tidak tersedia"),
                "honest table text");
    }

    private static AsiInspector.Report report(AsiInspector.Verdict v, String sha) {
        AsiInspector.Report r = new AsiInspector.Report();
        r.verdict = v;
        r.sha256 = sha;
        return r;
    }

    private static void status() {
        Check.begin("status and columns", "REG-275");
        String cac = AsiAdapterRegistry.CACMODS.sha256;
        AsiInspector.Report pe = report(AsiInspector.Verdict.WINDOWS_PE, "ab");
        AsiInspector.Report known = report(AsiInspector.Verdict.WINDOWS_PE, cac);
        Check.eq(AsiAdapterRegistry.decide(pe, true, false, false), AsiAdapterRegistry.Status.UNSUPPORTED_PE, "PE");
        Check.eq(AsiAdapterRegistry.decide(known, true, true, false), AsiAdapterRegistry.Status.BLOCKED_SAFE_MODE, "safe");
        Check.eq(AsiAdapterRegistry.decide(known, false, false, false), AsiAdapterRegistry.Status.DETECTED_ONLY, "off");
        Check.eq(AsiAdapterRegistry.decide(known, true, false, true), AsiAdapterRegistry.Status.RUNTIME_ERROR, "error");
        Check.eq(AsiAdapterRegistry.decide(known, true, false, false), AsiAdapterRegistry.Status.PARTIAL, "on: partial");
        Check.eq(AsiAdapterRegistry.decide(report(AsiInspector.Verdict.WRONG_ABI, ""), true, false, false),
                AsiAdapterRegistry.Status.WRONG_ABI, "abi");
        AsiInspector.Report elf = report(AsiInspector.Verdict.NATIVE_ASI, "");
        Check.eq(AsiAdapterRegistry.decide(elf, true, false, false), AsiAdapterRegistry.Status.NATIVE_ANDROID, "elf");
        Check.eq(AsiAdapterRegistry.decide(elf, false, false, false), AsiAdapterRegistry.Status.DISABLED, "elf off");
        Check.eq(AsiAdapterRegistry.decide(elf, true, true, false), AsiAdapterRegistry.Status.BLOCKED_SAFE_MODE, "elf safe");
        elf.missing.add("libfoo.so");
        Check.eq(AsiAdapterRegistry.decide(elf, true, false, false), AsiAdapterRegistry.Status.MISSING_DEPENDENCY, "deps");
        Check.eq(AsiAdapterRegistry.decide(report(AsiInspector.Verdict.NATIVE_NO_ENTRY, ""), true, false, false),
                AsiAdapterRegistry.Status.RUNTIME_ERROR, "no entry");
        Check.eq(AsiAdapterRegistry.decide(report(AsiInspector.Verdict.INVALID, ""), true, false, false),
                AsiAdapterRegistry.Status.UNSUPPORTED_PE, "not a plugin");
        Check.eq(AsiAdapterRegistry.decide(null, true, false, false), AsiAdapterRegistry.Status.UNSUPPORTED_PE, "null");
        for (AsiAdapterRegistry.Status s : AsiAdapterRegistry.Status.values()) {
            String c = AsiAdapterRegistry.columns(s, known, true, Boolean.TRUE);
            Check.that(c.endsWith("Diverifikasi runtime: belum (PENDING DEVICE TEST)"), "never claims runtime: " + s);
        }
        Check.that(AsiAdapterRegistry.columns(AsiAdapterRegistry.Status.PARTIAL, known, true, null)
                .contains("Kompatibel: sebagian • Aktif: ya • Dimuat: -"), "partial columns");
        Check.that(AsiAdapterRegistry.columns(AsiAdapterRegistry.Status.UNSUPPORTED_PE, pe, false, null)
                .contains("Kompatibel: tidak"), "unsupported columns");
        Check.that(AsiAdapterRegistry.columns(AsiAdapterRegistry.Status.UNSUPPORTED_PE, pe, true, true)
                .contains("Aktif: tidak • Dimuat: tidak"), "unsupported never reported as active");
    }

    private static void cacmods() throws IOException {
        Check.begin("cacmods settings, launcher.conf, file match, menu, wiring", "REG-276");
        Map<String, Object> prefs = new LinkedHashMap<String, Object>();
        CacmodsSetting.Values d = CacmodsSetting.read(prefs, "ei");
        Check.that(!d.enabled && d.weather == -1 && d.hour == -1 && !d.lock && d.damageMs == 3000, "OFF by default");
        prefs.put(CacmodsSetting.key("ei", "weather"), 99);
        prefs.put(CacmodsSetting.key("ei", "hour"), "x");
        prefs.put(CacmodsSetting.key("ei", "damage_ms"), 5);
        prefs.put(CacmodsSetting.key("ei", "lock"), Boolean.TRUE);
        CacmodsSetting.Values b = CacmodsSetting.read(prefs, "ei");
        Check.that(b.weather == -1 && b.hour == -1 && b.damageMs == 3000 && !b.lock, "broken values: defaults");
        CacmodsSetting.Values v = new CacmodsSetting.Values();
        v.enabled = true;
        v.weather = 8;
        v.hour = 22;
        v.minute = 30;
        v.lock = true;
        v.thermal = true;
        v.damage = true;
        v.damageMs = 2000;
        v.fps = true;
        Map<String, Object> saved = new LinkedHashMap<String, Object>(CacmodsSetting.writes("clean", v));
        CacmodsSetting.Values back = CacmodsSetting.read(saved, "clean");
        Check.that(back.enabled && back.weather == 8 && back.hour == 22 && back.minute == 30 && back.lock && back.thermal
                && back.damage && back.damageMs == 2000 && back.fps, "round trip");
        Check.that(!CacmodsSetting.read(saved, "ei").enabled, "per installation");
        String on = CacmodsSetting.confLines(v, true, false);
        Check.eq(on, "cacmods=1\ncacmods_weather=8\ncacmods_hour=22\ncacmods_minute=30\ncacmods_lock=1\n"
                + "cacmods_thermal=1\ncacmods_damage=1\ncacmods_damage_ms=2000\ncacmods_fps=1\n", "ON lines");
        Check.eq(CacmodsSetting.confLines(v, false, false), "cacmods=0\n", "no matching file: off");
        Check.eq(CacmodsSetting.confLines(v, true, true), "cacmods=0\n", "Safe Mode: off");
        v.enabled = false;
        Check.eq(CacmodsSetting.confLines(v, true, false), "cacmods=0\n", "disabled: off");
        // every key written is one main.c passes on and cacmods_native.cpp reads
        String main = read("port/android/app/src/main/cpp/main.c");
        String nat = read("port/linux/platform/cacmods_native.cpp");
        for (String line : on.split("\n")) {
            String k = line.substring(0, line.indexOf('='));
            Check.that(main.contains("\"" + k + "\""), "main.c passes " + k);
            Check.that(nat.contains("\"GTASA_PORT_" + k.toUpperCase(Locale.ROOT) + "\""), "native reads " + k);
        }
        Check.eq(CacmodsSetting.WEATHER_NAMES.length, 23, "23 weather types");
        String weather = read("src/Game/Renderer/weather.h");
        for (String w : CacmodsSetting.WEATHER_NAMES)
            Check.that(weather.contains("WEATHER_" + w + ","), "weather.h names " + w);
        // the file match: only files of the adapter's size are hashed; the hash decides
        File dir = Files.createTempDirectory("cacmods").toFile();
        try {
            File scripts = new File(dir, "scripts");
            scripts.mkdirs();
            byte[] right = new byte[(int) AsiAdapterRegistry.CACMODS.size];
            Files.write(new File(dir, "other.asi").toPath(), new byte[100]);
            Files.write(new File(scripts, "renamed.asi").toPath(), right);
            Files.write(new File(scripts, "notasi.dll").toPath(), right);
            final int[] hashed = {0};
            File m = CacmodsSetting.matching(dir, f -> {
                hashed[0]++;
                return f.getName().equals("renamed.asi") ? AsiAdapterRegistry.CACMODS.sha256 : "00";
            });
            Check.that(m != null && m.getName().equals("renamed.asi"), "found by fingerprint, any name, in scripts/");
            Check.eq(hashed[0], 1, "only the right-size .asi hashed");
            File none = CacmodsSetting.matching(dir, f -> "00");
            Check.eq(none, null, "a wrong hash: no match");
            Check.eq(CacmodsSetting.matching(null, f -> "00"), null, "no folder");
        } finally {
            for (File f : new File[]{new File(dir, "scripts/renamed.asi"), new File(dir, "scripts/notasi.dll"),
                    new File(dir, "scripts"), new File(dir, "other.asi"), dir})
                //noinspection ResultOfMethodCallIgnored
                f.delete();
        }
        // the in-game menu's numbers are cacmods_policy.h's
        String policy = read("port/linux/platform/cacmods_policy.h");
        String[] names = {"CMD_WEATHER_NEXT", "CMD_WEATHER_RELEASE", "CMD_HOUR_NEXT", "CMD_LOCK_TOGGLE",
                "CMD_THERMAL_TOGGLE", "CMD_DAMAGE_TOGGLE", "CMD_FPS_TOGGLE"};
        Check.eq(CacmodsSetting.MENU.length, names.length, "seven commands");
        for (int i = 0; i < names.length; i++)
            Check.that(policy.contains("    " + names[i] + " = " + CacmodsSetting.MENU[i][1]), names[i]);
        // wiring
        String gate = read(javaSrc() + "/mu/alma/gtasa/port/GateActivity.java");
        Check.that(gate.contains("out.append(CacmodsSetting.confLines(cacmods, cacmods.enabled && !cacmodsSafe\n"
                + "                && CacmodsSetting.matching(dir, ModFiles::sha256) != null, cacmodsSafe));"),
                "launcher.conf: only a matching file, not Safe Mode");
        Check.that(gate.contains("boolean cacmodsSafe = launch != null && launch.safeMode;"), "Safe Mode from the launch");
        Check.that(gate.contains("AsiAdapterRegistry.Status status = AsiAdapterRegistry.decide(ar, enabled, safe, failed);"),
                "status shown");
        Check.that(gate.contains("settings.setOnClickListener(v -> showCacmodsSettings());"), "settings dialog");
        Check.that(gate.contains("for (java.util.Map.Entry<String, Object> w2 : CacmodsSetting.writes(id, v).entrySet())"),
                "saved per installation");
        String menu = read(javaSrc() + "/mu/alma/gtasa/port/GtaMenu.java");
        Check.that(menu.contains("Item it = item(m[0], ADAPTER, \"\");"), "Cacmods tab rows");
        String view = read(javaSrc() + "/mu/alma/gtasa/port/TouchControlsView.java");
        Check.that(view.contains("GameActivity.nativeAdapterCommand(Integer.parseInt(item.word));"), "command sent");
        Check.that(view.contains("if (GameActivity.nativeAdapterActive())\n                        GtaMenu.addAdapterTab(cheatMenu);"),
                "tab only while the adapter runs");
        Check.that(read(javaSrc() + "/mu/alma/gtasa/port/AsiInspector.java")
                .contains("\"RadarRect bawaan game (BENTUK MINIMAP di MODS: OTOMATIS/BULAT/KOTAK)\""), "radar note updated");
    }

    public static void main(String[] args) throws Exception {
        layerB();
        sync();
        status();
        cacmods();
        Check.finish("AsiAdapterTest");
    }

    @SuppressWarnings("unused")
    private static final ByteArrayOutputStream UNUSED = null;
}
