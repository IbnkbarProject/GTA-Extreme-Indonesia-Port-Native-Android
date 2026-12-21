package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;

/**
 * v1.1.0 (55) P05: what an installation holds for the Plugin Manager, found where the loaders look and never run:
 * <ul>
 * <li>asi (asi_loader.cpp): .so/.asi in the game folder, then scripts/, plugins/, update/ and their sub folders one
 * level down; the header tells a native ELF of the app's ABI from another ABI or a Windows PE;</li>
 * <li>cleo (cleo.cpp Scan): .cs/.cs3/.cs4/.csa/.csi under the enabled modloader packs (modloader.ini), CLEO/ and
 * cleo/, 8 levels deep, without .staging, .installed and mods-removed; a cleo_text/x.txt with no x script is
 * "installed half" (cleo_text_orphans.h); a name found twice runs twice;</li>
 * <li>lua (moonloader.cpp): moonloader/*.lua and enabled Mod Loader packs; Lua bytecode and files of 256 KiB or more are refused there;</li>
 * <li>windows: .asi/.cleo Windows PE anywhere above, .dll in the plugin folders (CLEO+, NewOpcodes, ...): shown,
 * never run, never deleted; the game folder's own .dll files (bass, ogg, vorbis, ...) are not plugins.</li>
 * </ul>
 * Hashes (for the approvals) are read only when asked and cached by path, size and time. Pure: host-tested.
 */
final class PluginScanner {
    enum Kind { ASI, CLEO, LUA, WINDOWS, TEXT_ORPHAN }

    enum Compat {
        NATIVE("Native"), WRONG_ABI("ABI lain"), WINDOWS_PE("Windows PE: tidak bisa dijalankan di Android"),
        INVALID("Bukan plugin ELF"), LUA_BYTECODE("Lua bytecode: tidak didukung"), TOO_LARGE("Terlalu besar"),
        SCRIPT("Skrip"), HALF_INSTALLED("Teks tanpa skrip (.cs tidak ada)");

        final String label;

        Compat(String label) {
            this.label = label;
        }
    }

    static final class Item {
        final Kind kind;
        final String rel;  // as the loaders compare it (PluginPolicyFile.normalize)
        final String shown;  // as found, for the player
        final File file;
        final Compat compat;
        final String detail;
        String duplicateOf = "";

        Item(Kind kind, String shown, File file, Compat compat, String detail) {
            this.kind = kind;
            this.shown = shown;
            this.rel = PluginPolicyFile.normalize(shown);
            this.file = file;
            this.compat = compat;
            this.detail = detail;
        }

        /** whether a loader would run it once allowed (the policy matters only for these) */
        boolean runnable() {
            return compat == Compat.NATIVE || compat == Compat.SCRIPT;
        }

        String wireKind() {
            return kind == Kind.ASI ? "asi" : kind == Kind.CLEO ? "cleo" : kind == Kind.LUA ? "lua" : "";
        }
    }

    static final int CLEO_DEPTH = 8;
    /** enough for the PE signature: e_lfanew is 0x40..0x200 in the linkers' output */
    static final int PE_HEAD = 1024;
    static final int LUA_MAX = 256 * 1024;
    static final Set<String> CLEO_EXT = new HashSet<String>(Arrays.asList(".cs", ".cs3", ".cs4", ".csa", ".csi"));

    /** abi64/arm: the game's libmain (arm64-v8a: true, true; armeabi-v7a: false, true) */
    static List<Item> scan(File root, boolean abi64, boolean arm) {
        List<Item> out = new ArrayList<Item>();
        // asi: the game folder, then scripts/ plugins/ update/ (sub folders one level, as CollectFolder)
        asiFolder(root, "", false, abi64, arm, out);
        for (String folder : new String[]{"scripts", "plugins", "update"}) {
            File f = GameFolder.child(root, folder);
            if (f.isDirectory())
                asiFolder(f, f.getName() + "/", true, abi64, arm, out);
        }
        // cleo: modloader packs (enabled ones), CLEO/, cleo/
        List<String> texts = new ArrayList<String>();
        File modloader = GameFolder.child(root, "modloader");
        String[] packs = modloader.list();
        if (packs != null) {
            Arrays.sort(packs, String.CASE_INSENSITIVE_ORDER);
            for (String name : packs) {
                if (name.startsWith("."))
                    continue;
                File pack = new File(modloader, name);
                String mod = pack.isFile() ? withoutExtension(name) : name;
                if (!GameFolder.isModEnabled(root, mod))
                    continue;
                if (pack.isDirectory())
                    asiFolder(pack, modloader.getName() + "/" + name + "/", true, abi64, arm, out);
                cleoEntry(pack, modloader.getName() + "/" + name, 1, out, texts);
            }
        }
        Set<String> seenCleoDirs = new HashSet<String>();
        for (String name : new String[]{"CLEO", "cleo"}) {
            File dir = GameFolder.child(root, name);
            String key = dir.getAbsolutePath().toLowerCase(Locale.ROOT);
            if (dir.isDirectory() && seenCleoDirs.add(key))
                cleoFolder(dir, dir.getName(), 0, out, texts);
        }
        // orphans and duplicate names
        Set<String> stems = new HashSet<String>();
        Map<String, String> firstByName = new HashMap<String, String>();
        for (Item it : out) {
            if (it.kind != Kind.CLEO)
                continue;
            String base = baseName(it.shown).toLowerCase(Locale.ROOT);
            stems.add(withoutExtension(base));
            String first = firstByName.get(base);
            if (first == null)
                firstByName.put(base, it.shown);
            else
                it.duplicateOf = first;
        }
        for (String t : texts) {
            String stem = withoutExtension(baseName(t)).toLowerCase(Locale.ROOT);
            if (!stems.contains(stem))
                out.add(new Item(Kind.TEXT_ORPHAN, t, new File(root, t), Compat.HALF_INSTALLED,
                        "cleo_text/" + stem + ".txt tanpa " + stem + ".cs"));
        }
        for (File f : GameFolder.moonEntries(root)) {
            String rel = f.getAbsolutePath().substring(root.getAbsolutePath().length() + 1).replace(File.separatorChar, '/');
            byte[] head = head(f, 4);
            int offset = head.length >= 3 && head[0] == (byte)0xef && head[1] == (byte)0xbb && head[2] == (byte)0xbf ? 3 : 0;
            Compat c = f.length() >= LUA_MAX ? Compat.TOO_LARGE
                    : head.length > offset && head[offset] == 0x1b ? Compat.LUA_BYTECODE : Compat.SCRIPT;
            out.add(new Item(Kind.LUA, rel, f, c, c.label));
        }
        return out;
    }

    private static void asiFolder(File dir, String prefix, boolean recursive, boolean abi64, boolean arm,
                                  List<Item> out) {
        String[] names = dir.list();
        if (names == null)
            return;
        Arrays.sort(names, String.CASE_INSENSITIVE_ORDER);
        List<File> folders = new ArrayList<File>();
        boolean pack = prefix.toLowerCase(Locale.ROOT).startsWith("modloader/");
        for (String name : names) {
            if (pack && (name.startsWith(".") || name.toLowerCase(Locale.ROOT).endsWith(".img")))
                continue;
            File f = new File(dir, name);
            if (f.isDirectory()) {
                if (recursive)
                    folders.add(f);
                continue;
            }
            String lower = name.toLowerCase(Locale.ROOT);
            boolean asi = lower.endsWith(".so") || lower.endsWith(".asi");
            if (pack && !asi) continue;
            // a .dll in the game folder itself is the game's own (bass, ogg, vorbis, eax, dinput8): not a plugin
            boolean windows = lower.endsWith(".cleo") || (lower.endsWith(".dll") && !prefix.isEmpty());
            if (!f.isFile() || (!asi && !windows))
                continue;
            byte[] h = head(f, PE_HEAD);
            String pe = peMachine(h);
            if (pe != null) {
                out.add(new Item(asi ? Kind.ASI : Kind.WINDOWS, prefix + name, f, Compat.WINDOWS_PE, pe));
                continue;
            }
            if (windows)
                continue;  // a .cleo/.dll that is not PE is not a plugin of anything
            String elf = elfError(h, abi64, arm);
            out.add(new Item(Kind.ASI, prefix + name, f, elf == null ? Compat.NATIVE
                    : elf.startsWith("wrong") ? Compat.WRONG_ABI : Compat.INVALID,
                    elf == null ? "ELF " + (abi64 ? "arm64" : "armv7") : elf));
        }
        java.util.Collections.sort(folders);
        for (File f : folders)
            asiFolder(f, prefix + f.getName() + "/", false, abi64, arm, out);
    }

    private static void cleoEntry(File f, String shown, int depth, List<Item> out, List<String> texts) {
        if (f.isDirectory()) {
            cleoFolder(f, shown, depth, out, texts);
            return;
        }
        if (!f.isFile())
            return;
        String lower = f.getName().toLowerCase(Locale.ROOT);
        int dot = lower.lastIndexOf('.');
        if (dot >= 0 && CLEO_EXT.contains(lower.substring(dot))) {
            out.add(new Item(Kind.CLEO, shown, f, Compat.SCRIPT, "CLEO"));
        } else if (lower.endsWith(".txt") && shown.toLowerCase(Locale.ROOT).replace('\\', '/')
                .endsWith("/cleo_text/" + lower)) {
            texts.add(shown);
        } else if (lower.endsWith(".cleo")) {
            byte[] h = head(f, PE_HEAD);
            String pe = peMachine(h);
            if (pe != null)
                out.add(new Item(Kind.WINDOWS, shown, f, Compat.WINDOWS_PE, pe));
        }
    }

    private static void cleoFolder(File dir, String shown, int depth, List<Item> out, List<String> texts) {
        if (depth > CLEO_DEPTH)
            return;
        String[] names = dir.list();
        if (names == null)
            return;
        Arrays.sort(names);
        for (String name : names) {
            if (name.equals(".staging") || name.equals(".installed") || name.equals("mods-removed"))
                continue;
            cleoEntry(new File(dir, name), shown + "/" + name, depth + 1, out, texts);
        }
    }

    // ---- headers (read, never run) ------------------------------------------------------------------------------

    static byte[] head(File f, int n) {
        try (InputStream in = new FileInputStream(f)) {
            byte[] b = new byte[n];
            int got = 0, r;
            while (got < n && (r = in.read(b, got, n - got)) > 0)
                got += r;
            return Arrays.copyOf(b, got);
        } catch (IOException | SecurityException e) {
            return new byte[0];
        }
    }

    /** "Windows PE i386" / "Windows PE x64" / "Windows PE" for an MZ file, else null */
    static String peMachine(byte[] h) {
        if (h.length < 2 || h[0] != 'M' || h[1] != 'Z')
            return null;
        if (h.length >= 0x40) {
            int lfanew = (h[0x3C] & 0xFF) | (h[0x3D] & 0xFF) << 8 | (h[0x3E] & 0xFF) << 16 | (h[0x3F] & 0xFF) << 24;
            if (lfanew > 0 && lfanew + 6 <= h.length && h[lfanew] == 'P' && h[lfanew + 1] == 'E') {
                int m = (h[lfanew + 4] & 0xFF) | (h[lfanew + 5] & 0xFF) << 8;
                if (m == 0x14c)
                    return "Windows PE i386";
                if (m == 0x8664)
                    return "Windows PE x64";
            }
        }
        return "Windows PE";
    }

    /** play_policy.h PortPluginError, for an ELF (null: the game would load it) */
    static String elfError(byte[] h, boolean wide, boolean arm) {
        if (h.length < 20 || h[0] != 127 || h[1] != 'E' || h[2] != 'L' || h[3] != 'F')
            return "invalid ELF header";
        if (h[4] != (wide ? 2 : 1) || (arm && (h[5] != 1 || (h[18] & 0xFF) != (wide ? 183 : 40) || h[19] != 0)))
            return wide ? "wrong ELF ABI (expected 64-bit)" : "wrong ELF ABI (expected 32-bit)";
        return null;
    }

    // ---- hashes -------------------------------------------------------------------------------------------------

    static final long HASH_MAX = 64L << 20;  // plugin_runtime.cpp's limit
    private static final Map<String, String> CACHE = new HashMap<String, String>();

    /** the file's SHA-256 hex, or null (unreadable, past 64 MiB); cached by path, size and time */
    static String sha256(File f) {
        long size = f.length(), time = f.lastModified();
        String key = f.getAbsolutePath() + "|" + size + "|" + time;
        synchronized (CACHE) {
            String hit = CACHE.get(key);
            if (hit != null)
                return hit;
        }
        if (!f.isFile() || size > HASH_MAX)
            return null;
        try (InputStream in = new FileInputStream(f)) {
            MessageDigest md = MessageDigest.getInstance("SHA-256");
            byte[] buffer = new byte[65536];
            int n;
            long total = 0;
            while ((n = in.read(buffer)) > 0) {
                total += n;
                if (total > HASH_MAX)
                    return null;
                md.update(buffer, 0, n);
            }
            String hex = hex(md.digest());
            synchronized (CACHE) {
                if (CACHE.size() > 4096)
                    CACHE.clear();
                CACHE.put(key, hex);
            }
            return hex;
        } catch (IOException | SecurityException | NoSuchAlgorithmException e) {
            return null;
        }
    }

    static String hex(byte[] d) {
        StringBuilder b = new StringBuilder(d.length * 2);
        for (byte x : d)
            b.append(Character.forDigit((x >> 4) & 15, 16)).append(Character.forDigit(x & 15, 16));
        return b.toString();
    }

    static String baseName(String path) {
        String p = path.replace('\\', '/');
        return p.substring(p.lastIndexOf('/') + 1);
    }

    static String withoutExtension(String name) {
        int dot = name.lastIndexOf('.');
        return dot <= 0 ? name : name.substring(0, dot);
    }

    // ---- what PLAY asks ----------------------------------------------------------------------------------------

    /** runnable items the policy would not run because they were never approved or changed since */
    static List<Item> needingApproval(List<Item> items, PluginPolicyFile policy) {
        List<Item> out = new ArrayList<Item>();
        for (Item it : items) {
            if (!it.runnable())
                continue;
            PluginPolicyFile.Decision d = policy.decide(it.rel, sha256(it.file));
            if (d == PluginPolicyFile.Decision.PENDING || d == PluginPolicyFile.Decision.CHANGED)
                out.add(it);
        }
        return out;
    }

    /**
     * Only previously runnable files get the legacy migration. Native code and Lua
     * discovered inside a mod pack needs explicit permission, even on first use.
     */
    static PluginPolicyFile firstPolicy(List<Item> items) {
        PluginPolicyFile p = PluginPolicyFile.parse(PluginPolicyFile.HEADER + "\n");
        for (Item it : items) {
            if ((it.kind == Kind.ASI || it.kind == Kind.LUA) && it.rel.startsWith("modloader/")) continue;
            String sha = it.runnable() ? sha256(it.file) : null;
            if (sha != null)
                p.approve(it.rel, sha);
        }
        return p;
    }

    private PluginScanner() {
    }
}
