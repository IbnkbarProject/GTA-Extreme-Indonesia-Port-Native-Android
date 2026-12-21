package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;

/**
 * v1.1.0 (55) P11: the ASI Compatibility Inspector (EXPERIMENTAL). Reads a plugin file's headers, never runs or loads
 * it: the format (Windows PE / ELF), the machine and ABI, what it needs (PE import DLLs, ELF DT_NEEDED) and which
 * entry points it exports (InitializeASI, GtaIndPluginGetApiVersion, GtaIndPluginInit: pc_plugin_api.h), then what
 * asi_loader.cpp would do with it. A Windows .asi is a 32-bit x86 DLL: it never runs on Android; when the game has
 * the same feature built in, {@link #KNOWN} says where. The verdict is static analysis, never proof that a plugin
 * works. Pure: host-tested (AsiInspectorTest).
 */
final class AsiInspector {
    enum Verdict {
        NATIVE_API("ELF native: API GTA IND + entry"),
        NATIVE_ASI("ELF native: InitializeASI"),
        NATIVE_NO_ENTRY("ELF native tanpa entry point: tidak akan dipanggil"),
        WRONG_ABI("ELF ABI lain: tidak dimuat"),
        WINDOWS_PE("Windows PE: tidak bisa dijalankan di Android"),
        INVALID("Bukan plugin (header tidak dikenali)"),
        UNREADABLE("Tidak bisa dibaca / terlalu besar");

        final String label;

        Verdict(String label) {
            this.label = label;
        }
    }

    static final int MAX_BYTES = 16 << 20;  // a plugin past 16 MiB is not inspected
    static final int MAX_NAMES = 256;       // imports / needed / exports kept per file

    /** the libraries a plugin may need on Android: the NDK's public system libraries and the APK's own */
    static final Set<String> AVAILABLE_LIBS = new HashSet<String>(Arrays.asList(
            "libc.so", "libm.so", "libdl.so", "liblog.so", "libz.so", "libandroid.so", "libEGL.so", "libGLESv1_CM.so",
            "libGLESv2.so", "libGLESv3.so", "libjnigraphics.so", "libOpenSLES.so", "libaaudio.so", "libvulkan.so",
            "libnativewindow.so", "libmediandk.so", "libstdc++.so", "libsync.so", "libmain.so"));

    /** what the game has built in for a known Windows .asi (by file name, lower case); empty: nothing verified */
    static final Map<String, String> KNOWN;

    static {
        Map<String, String> k = new HashMap<String, String>();
        k.put("cleo.asi", "CLEO bawaan game (skrip .cs, CLEO 4 + sebagian CLEO+/NewOpcodes)");
        k.put("moonloader.asi", "MoonLoader bawaan (Lua 5.1, sebagian API PC, tanpa DLL Windows)");
        k.put("modloader.asi", "ModLoader bawaan game (folder modloader/, profil di PROFIL & KONFLIK)");
        k.put("imfx.asi", "IMFX bawaan game (switch IMFX effects di GRAPHICS)");
        k.put("radarrect.asi", "RadarRect bawaan game (BENTUK MINIMAP di MODS: OTOMATIS/BULAT/KOTAK)");
        k.put("driverview.asi", "Driver view bawaan game (switch Driver view di MODS)");
        k.put("gtasa_widescreen_fix.asi", "Widescreen Fix + Hor+ bawaan game");
        k.put("gta3vcsa_resolution_override.asi", "Resolusi diatur oleh RESOLUTION SCALE di GRAPHICS");
        k.put("flickr.asi", "Flickr Fix bawaan game");
        k.put("silentpatchsa.asi", "SilentPatch bawaan game (perbaikan yang berlaku di port)");
        k.put("iii.vc.sa.limitadjuster.asi", "Limit Adjuster bawaan game");
        KNOWN = Collections.unmodifiableMap(k);
    }

    /** v1.1.0 (56) P09 Layer B: what a Windows PE was built against (imports first, then its strings). */
    enum Trait {
        DIRECT3D9("DirectX 9 (d3d9)"),
        D3DX9("D3DX9"),
        WIN32_INPUT("Input Win32 (keyboard/mouse)"),
        IMGUI("ImGui"),
        SAMP("SA-MP (samp.dll)"),
        PLUGIN_SDK("plugin-sdk"),
        THREADS("Thread sendiri"),
        MEMORY_PATCH("Patch memori proses (VirtualProtect/WriteProcessMemory)"),
        FILES("Akses file Win32");

        final String label;

        Trait(String label) {
            this.label = label;
        }
    }

    static final int MAX_APIS = 2048;  // imported functions kept per file

    static final class Report {
        Verdict verdict = Verdict.INVALID;
        String format = "";                       // "PE32 i386", "ELF64 arm64", ...
        final List<String> needs = new ArrayList<String>();     // PE imports / ELF DT_NEEDED
        final List<String> missing = new ArrayList<String>();   // ELF: needed but not on Android or in the APK
        final List<String> exports = new ArrayList<String>();   // the entry points found (of ENTRY_NAMES)
        String builtIn = "";                      // KNOWN[name]
        boolean truncated;                        // the tables were cut at MAX_NAMES or the file ended early
        // v1.1.0 (56) P09 Layer B
        String sha256 = "";                       // of the whole file (the adapter registry's key)
        final List<String> apis = new ArrayList<String>();      // PE: "dll!function" ("dll!#ordinal")
        final Set<Trait> traits = java.util.EnumSet.noneOf(Trait.class);

        String summary() {
            StringBuilder b = new StringBuilder(verdict.label);
            if (!format.isEmpty())
                b.append(" • ").append(format);
            if (!builtIn.isEmpty())
                b.append(" • Padanan: ").append(builtIn);
            if (!missing.isEmpty())
                b.append(" • Library tidak tersedia: ").append(join(missing));
            return b.toString();
        }

        String details() {
            StringBuilder b = new StringBuilder();
            b.append("Status: ").append(verdict.label).append('\n');
            b.append("Format: ").append(format.isEmpty() ? "-" : format).append('\n');
            b.append(verdict == Verdict.WINDOWS_PE ? "Import DLL: " : "Butuh: ").append(needs.isEmpty() ? "-"
                    : join(needs)).append('\n');
            if (!missing.isEmpty())
                b.append("Tidak tersedia di Android/APK: ").append(join(missing)).append('\n');
            b.append("Entry point: ").append(exports.isEmpty() ? "-" : join(exports)).append('\n');
            if (!builtIn.isEmpty())
                b.append("Padanan bawaan: ").append(builtIn).append('\n');
            if (!traits.isEmpty()) {
                b.append("Dibuat untuk: ");
                boolean first = true;
                for (Trait t : traits) {
                    b.append(first ? "" : ", ").append(t.label);
                    first = false;
                }
                b.append('\n');
            }
            if (!apis.isEmpty())
                b.append("Fungsi diimpor: ").append(apis.size()).append('\n');
            if (!sha256.isEmpty())
                b.append("SHA-256: ").append(sha256).append('\n');
            if (truncated)
                b.append("Analisis terpotong (tabel terlalu besar atau file tidak lengkap)\n");
            b.append("Analisis statis: bukan bukti plugin berjalan.");
            return b.toString();
        }
    }

    static final List<String> ENTRY_NAMES = Arrays.asList("InitializeASI", "GtaIndPluginGetApiVersion",
            "GtaIndPluginInit", "GtaIndProfile", "@GtaIndProfile@4");

    private AsiInspector() {
    }

    static Report inspect(File f, boolean abi64) {
        String name = f.getName();
        long size = f.length();
        if (!f.isFile() || size > MAX_BYTES) {
            Report r = new Report();
            r.verdict = Verdict.UNREADABLE;
            r.builtIn = known(name);
            return r;
        }
        byte[] data;
        try (InputStream in = new FileInputStream(f)) {
            data = new byte[(int) size];
            int got = 0, n;
            while (got < data.length && (n = in.read(data, got, data.length - got)) > 0)
                got += n;
            if (got < data.length)
                data = Arrays.copyOf(data, got);
        } catch (IOException | SecurityException e) {
            Report r = new Report();
            r.verdict = Verdict.UNREADABLE;
            r.builtIn = known(name);
            return r;
        }
        return inspect(name, data, abi64);
    }

    /** abi64: the game's libmain (arm64-v8a true, armeabi-v7a false) */
    static Report inspect(String name, byte[] d, boolean abi64) {
        Report r = new Report();
        r.builtIn = known(name);
        r.sha256 = sha256(d);
        if (d.length >= 2 && d[0] == 'M' && d[1] == 'Z')
            pe(d, r);
        else if (d.length >= 4 && d[0] == 0x7F && d[1] == 'E' && d[2] == 'L' && d[3] == 'F')
            elf(d, abi64, r);
        if (r.verdict == Verdict.WINDOWS_PE)
            traits(d, r);  // v1.1.0 (56) P09
        return r;
    }

    static String known(String name) {
        String k = KNOWN.get(name.toLowerCase(Locale.ROOT));
        return k == null ? "" : k;
    }

    // ---- Windows PE ----------------------------------------------------------------------------------------------

    private static void pe(byte[] d, Report r) {
        r.verdict = Verdict.WINDOWS_PE;
        r.format = "Windows PE";
        long lfanew = u32(d, 0x3C);
        if (lfanew < 0 || lfanew + 24 > d.length || d[(int) lfanew] != 'P' || d[(int) lfanew + 1] != 'E'
                || d[(int) lfanew + 2] != 0 || d[(int) lfanew + 3] != 0) {
            r.truncated = true;
            return;
        }
        int coff = (int) lfanew + 4;
        int machine = u16(d, coff);
        int sections = u16(d, coff + 2);
        int optSize = u16(d, coff + 16);
        int opt = coff + 20;
        int magic = u16(d, opt);
        boolean plus = magic == 0x20B;
        String arch = machine == 0x14C ? "i386" : machine == 0x8664 ? "x64" : machine == 0xAA64 ? "arm64"
                : machine == 0x1C4 ? "arm" : String.format(Locale.ROOT, "machine 0x%04X", machine);
        r.format = (plus ? "PE32+ " : "PE32 ") + arch;
        int dirs = opt + (plus ? 112 : 96);
        if (magic != 0x10B && magic != 0x20B || opt + optSize > d.length || dirs + 16 > opt + optSize) {
            r.truncated = true;
            return;
        }
        int secTable = opt + optSize;
        long exportRva = u32(d, dirs), importRva = u32(d, dirs + 8);
        // exports: the entry names this loader knows (a Windows ASI's InitializeASI, for the record)
        int exp = rvaToOffset(d, secTable, sections, exportRva);
        if (exportRva != 0 && exp >= 0 && exp + 40 <= d.length) {
            long names = u32(d, exp + 24);
            int table = rvaToOffset(d, secTable, sections, u32(d, exp + 32));
            for (long i = 0; i < names && table >= 0; i++) {
                if (i >= 4096 || table + 4 * i + 4 > d.length) {
                    r.truncated = true;
                    break;
                }
                String n = cString(d, rvaToOffset(d, secTable, sections, u32(d, table + 4 * (int) i)));
                if (n != null && ENTRY_NAMES.contains(n) && !r.exports.contains(n))
                    r.exports.add(n);
            }
        }
        // imports: one 20-byte descriptor per DLL, the last all zero
        int imp = rvaToOffset(d, secTable, sections, importRva);
        if (importRva != 0 && imp >= 0) {
            for (int at = imp; ; at += 20) {
                if (at + 20 > d.length) {
                    r.truncated = true;
                    break;
                }
                long nameRva = u32(d, at + 12);
                if (nameRva == 0 && u32(d, at) == 0 && u32(d, at + 16) == 0)
                    break;
                if (r.needs.size() >= MAX_NAMES) {
                    r.truncated = true;
                    break;
                }
                String n = cString(d, rvaToOffset(d, secTable, sections, nameRva));
                if (n != null && !n.isEmpty()) {
                    r.needs.add(n);
                    // v1.1.0 (56) P09: its functions (the lookup table, else the address table), bounded
                    long lookup = u32(d, at);
                    int thunk = rvaToOffset(d, secTable, sections, lookup != 0 ? lookup : u32(d, at + 16));
                    int width = plus ? 8 : 4;
                    for (int k = 0; thunk >= 0; k++) {
                        int o = thunk + k * width;
                        if (o + width > d.length || r.apis.size() >= MAX_APIS || k >= 4096) {
                            r.truncated = true;
                            break;
                        }
                        long lo = u32(d, o), hi = plus ? u32(d, o + 4) : 0;
                        if (lo == 0 && hi == 0)
                            break;
                        boolean ordinal = plus ? (hi & 0x80000000L) != 0 : (lo & 0x80000000L) != 0;
                        String fn = ordinal ? "#" + (lo & 0xFFFF)
                                : cString(d, rvaToOffset(d, secTable, sections, lo & 0x7FFFFFFFL) < 0 ? -1
                                : rvaToOffset(d, secTable, sections, lo & 0x7FFFFFFFL) + 2);
                        if (fn != null && !fn.isEmpty())
                            r.apis.add(n + "!" + fn);
                    }
                }
            }
        }
    }

    /** v1.1.0 (56) P09: the traits, from the imports and (for what is loaded at run time) the file's strings. */
    static void traits(byte[] d, Report r) {
        for (String dll : r.needs) {
            String l = dll.toLowerCase(Locale.ROOT);
            if (l.equals("d3d9.dll"))
                r.traits.add(Trait.DIRECT3D9);
            if (l.startsWith("d3dx9"))
                r.traits.add(Trait.D3DX9);
            if (l.equals("samp.dll"))
                r.traits.add(Trait.SAMP);
        }
        for (String api : r.apis) {
            String fn = api.substring(api.indexOf('!') + 1);
            if (fn.equals("GetAsyncKeyState") || fn.equals("GetKeyState") || fn.equals("GetKeyboardState")
                    || fn.equals("GetCursorPos") || fn.equals("SetCursorPos") || fn.startsWith("MapVirtualKey"))
                r.traits.add(Trait.WIN32_INPUT);
            if (fn.equals("CreateThread") || fn.equals("_beginthreadex"))
                r.traits.add(Trait.THREADS);
            if (fn.equals("VirtualProtect") || fn.equals("WriteProcessMemory") || fn.equals("FlushInstructionCache"))
                r.traits.add(Trait.MEMORY_PATCH);
            if (fn.equals("CreateFileA") || fn.equals("CreateFileW"))
                r.traits.add(Trait.FILES);
        }
        if (contains(d, "d3d9.dll") || contains(d, "Direct3DCreate9"))
            r.traits.add(Trait.DIRECT3D9);
        if (contains(d, "imgui") || contains(d, "ImGui"))
            r.traits.add(Trait.IMGUI);
        if (contains(d, "samp.dll"))
            r.traits.add(Trait.SAMP);
        if (contains(d, "plugin-sdk") || contains(d, "plugin_sa"))
            r.traits.add(Trait.PLUGIN_SDK);
    }

    /** Whether the bytes hold this ASCII text. */
    static boolean contains(byte[] d, String text) {
        byte[] t = text.getBytes(StandardCharsets.US_ASCII);
        outer:
        for (int i = 0; i + t.length <= d.length; i++) {
            if (d[i] != t[0])
                continue;
            for (int j = 1; j < t.length; j++)
                if (d[i + j] != t[j])
                    continue outer;
            return true;
        }
        return false;
    }

    static String sha256(byte[] d) {
        try {
            byte[] h = java.security.MessageDigest.getInstance("SHA-256").digest(d);
            StringBuilder b = new StringBuilder(64);
            for (byte x : h)
                b.append(String.format(Locale.ROOT, "%02x", x & 0xFF));
            return b.toString();
        } catch (java.security.NoSuchAlgorithmException e) {
            return "";
        }
    }

    static int rvaToOffset(byte[] d, int secTable, int sections, long rva) {
        if (rva <= 0)
            return -1;
        for (int i = 0; i < sections && i < 96; i++) {
            int s = secTable + 40 * i;
            if (s + 40 > d.length)
                return -1;
            long vsize = u32(d, s + 8), va = u32(d, s + 12), rawSize = u32(d, s + 16), raw = u32(d, s + 20);
            long span = Math.max(vsize, rawSize);
            if (rva >= va && rva < va + span) {
                long off = raw + (rva - va);
                return off < d.length && rva - va < rawSize ? (int) off : -1;
            }
        }
        return -1;
    }

    // ---- ELF -----------------------------------------------------------------------------------------------------

    private static void elf(byte[] d, boolean abi64, Report r) {
        if (d.length < 52 || d[5] != 1) {
            r.verdict = Verdict.INVALID;
            r.format = d.length >= 6 && d[5] == 2 ? "ELF big-endian" : "ELF";
            return;
        }
        boolean wide = d[4] == 2;
        int machine = u16(d, 18);
        int type = u16(d, 16);
        String arch = machine == 183 ? "arm64" : machine == 40 ? "arm" : machine == 62 ? "x86_64"
                : machine == 3 ? "x86" : "machine " + machine;
        r.format = (wide ? "ELF64 " : "ELF32 ") + arch + (type == 3 ? "" : " (bukan shared library)");
        boolean abiOk = d[4] == (abi64 ? 2 : 1) && machine == (abi64 ? 183 : 40) && type == 3;
        if (d[4] != 1 && d[4] != 2 || wide && d.length < 64) {
            r.verdict = Verdict.INVALID;
            return;
        }
        // dynamic section: DT_NEEDED names out of DT_STRTAB (mapped through PT_LOAD)
        long phoff = wide ? u64(d, 32) : u32(d, 28);
        int phentsize = u16(d, wide ? 54 : 42), phnum = u16(d, wide ? 56 : 44);
        long dynOff = -1, dynSize = 0;
        List<long[]> loads = new ArrayList<long[]>();
        for (int i = 0; i < phnum && i < 64; i++) {
            long p = phoff + (long) i * phentsize;
            if (p < 0 || p + (wide ? 56 : 32) > d.length) {
                r.truncated = true;
                break;
            }
            int pt = (int) u32(d, (int) p);
            long off = wide ? u64(d, (int) p + 8) : u32(d, (int) p + 4);
            long vaddr = wide ? u64(d, (int) p + 16) : u32(d, (int) p + 8);
            long filesz = wide ? u64(d, (int) p + 32) : u32(d, (int) p + 16);
            if (pt == 1)
                loads.add(new long[]{vaddr, off, filesz});
            else if (pt == 2) {
                dynOff = off;
                dynSize = filesz;
            }
        }
        if (dynOff >= 0) {
            int ent = wide ? 16 : 8;
            long strtab = -1, strsz = 0;
            List<Long> needed = new ArrayList<Long>();
            for (long at = dynOff; at + ent <= dynOff + dynSize && at + ent <= d.length; at += ent) {
                long tag = wide ? u64(d, (int) at) : u32(d, (int) at);
                long val = wide ? u64(d, (int) at + 8) : u32(d, (int) at + 4);
                if (tag == 0)
                    break;
                if (tag == 1 && needed.size() < MAX_NAMES)
                    needed.add(val);
                else if (tag == 1)
                    r.truncated = true;
                else if (tag == 5)
                    strtab = vaddrToOffset(loads, val);
                else if (tag == 10)
                    strsz = val;
            }
            for (long n : needed) {
                String s = strtab >= 0 && n < strsz ? cString(d, (int) Math.min(Integer.MAX_VALUE, strtab + n)) : null;
                if (s == null) {
                    r.truncated = true;
                    continue;
                }
                r.needs.add(s);
                if (!AVAILABLE_LIBS.contains(s))
                    r.missing.add(s);
            }
        }
        // the defined global symbols of .dynsym that are entry points
        long shoff = wide ? u64(d, 40) : u32(d, 32);
        int shentsize = u16(d, wide ? 58 : 46), shnum = u16(d, wide ? 60 : 48);
        for (int i = 0; i < shnum && i < 256 && shoff > 0; i++) {
            long s = shoff + (long) i * shentsize;
            if (s + (wide ? 64 : 40) > d.length) {
                r.truncated = true;
                break;
            }
            if (u32(d, (int) s + 4) != 11)  // SHT_DYNSYM
                continue;
            long off = wide ? u64(d, (int) s + 24) : u32(d, (int) s + 16);
            long size = wide ? u64(d, (int) s + 32) : u32(d, (int) s + 20);
            int link = (int) u32(d, (int) s + (wide ? 40 : 24));
            long entsize = wide ? u64(d, (int) s + 56) : u32(d, (int) s + 36);
            long l = shoff + (long) link * shentsize;
            if (link >= shnum || l + (wide ? 64 : 40) > d.length || entsize < (wide ? 24 : 16)) {
                r.truncated = true;
                break;
            }
            long str = wide ? u64(d, (int) l + 24) : u32(d, (int) l + 16);
            for (long at = off; at + entsize <= off + size && at + entsize <= d.length; at += entsize) {
                long nameOff = u32(d, (int) at);
                int info = d[(int) at + (wide ? 4 : 12)] & 0xFF;
                int shndx = u16(d, (int) at + (wide ? 6 : 14));
                int bind = info >> 4;
                if (shndx == 0 || (bind != 1 && bind != 2))
                    continue;  // undefined, or local
                String n = cString(d, (int) Math.min(Integer.MAX_VALUE, str + nameOff));
                if (n != null && ENTRY_NAMES.contains(n) && !r.exports.contains(n))
                    r.exports.add(n);
            }
            break;
        }
        Collections.sort(r.exports, (a, b) -> ENTRY_NAMES.indexOf(a) - ENTRY_NAMES.indexOf(b));
        if (!abiOk)
            r.verdict = Verdict.WRONG_ABI;
        else if (r.exports.contains("GtaIndPluginGetApiVersion") && r.exports.contains("GtaIndPluginInit"))
            r.verdict = Verdict.NATIVE_API;
        else if (r.exports.contains("InitializeASI"))
            r.verdict = Verdict.NATIVE_ASI;
        else
            r.verdict = Verdict.NATIVE_NO_ENTRY;
    }

    private static long vaddrToOffset(List<long[]> loads, long vaddr) {
        for (long[] l : loads)
            if (vaddr >= l[0] && vaddr < l[0] + l[2])
                return l[1] + (vaddr - l[0]);
        return -1;
    }

    // ---- bytes ---------------------------------------------------------------------------------------------------

    static int u16(byte[] d, int at) {
        if (at < 0 || at + 2 > d.length)
            return 0;
        return (d[at] & 0xFF) | (d[at + 1] & 0xFF) << 8;
    }

    static long u32(byte[] d, int at) {
        if (at < 0 || at + 4 > d.length)
            return 0;
        return (d[at] & 0xFFL) | (d[at + 1] & 0xFFL) << 8 | (d[at + 2] & 0xFFL) << 16 | (d[at + 3] & 0xFFL) << 24;
    }

    static long u64(byte[] d, int at) {
        if (at < 0 || at + 8 > d.length)
            return 0;
        long v = u32(d, at) | u32(d, at + 4) << 32;
        return v < 0 ? Long.MAX_VALUE : v;  // past any file: every bound check then fails
    }

    /** a 0-terminated name of printable ASCII (at most 255 bytes), or null */
    static String cString(byte[] d, int at) {
        if (at < 0 || at >= d.length)
            return null;
        int end = at;
        while (end < d.length && d[end] != 0 && end - at < 256) {
            if (d[end] < 0x20 || d[end] > 0x7E)
                return null;
            end++;
        }
        if (end >= d.length || d[end] != 0)
            return null;
        return new String(d, at, end - at, StandardCharsets.US_ASCII);
    }

    static String join(List<String> list) {
        StringBuilder b = new StringBuilder();
        for (String s : list) {
            if (b.length() > 0)
                b.append(", ");
            b.append(s);
        }
        return b.toString();
    }
}
