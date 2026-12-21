package mu.alma.gtasa.port;

import java.io.File;
import java.io.IOException;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;

/**
 * v1.1.0 (55) P06: what installing an archive would do, decided before anything is written (REG-136, REG-137).
 *
 * Every entry name is untrusted: absolute paths, drive letters, "..", hidden or control-character names, links and
 * devices are refused. A file goes where the game's loaders look for it: CLEO/ (scripts, cleo_text), moonloader/
 * (Lua), scripts/ (ELF plugins), and everything else the game reads (models, textures, data) into a ModLoader pack
 * modloader/&lt;mod&gt;/, so a game's original file is never replaced by default. Windows binaries are refused
 * (they cannot run here); readme files and images outside a mod folder are skipped. The game's saves (user/), the
 * launcher's own data (.gtaind/) and modloader.ini are never a destination.
 */
final class ModInstallPlanner {
    static final long MAX_TOTAL = 4L * 1024 * 1024 * 1024;
    static final long MAX_ENTRY = 1024L * 1024 * 1024;
    static final int MAX_PATH = 512, MAX_DEPTH = 16, MAX_PART = 128;
    /** declared size this many times the archive's, and past 64 MiB: a decompression bomb, not a mod */
    static final long MAX_RATIO = 200, RATIO_FLOOR = 64L * 1024 * 1024;

    enum Action { INSTALL, REPLACE_OWN, OVERWRITE, SKIP, REFUSE }

    static final class Item {
        final ModArchive.Entry entry;
        final String source;      // the cleaned archive path, or the raw name when it was refused
        String dest = "";         // game-relative, '/'-separated
        Action action = Action.INSTALL;
        String reason = "";
        String owner = "";        // OVERWRITE: the installed mod that owns the file now ("" = the game's or the user's)
        boolean executable;

        Item(ModArchive.Entry entry, String source) {
            this.entry = entry;
            this.source = source;
        }

        boolean installs() {
            return action == Action.INSTALL || action == Action.REPLACE_OWN || action == Action.OVERWRITE;
        }
    }

    static final class Plan {
        String modId = "", modName = "", format = "";
        String blocked;           // null: can be installed; else why not (Indonesian)
        String updateOf = "";     // the installed mod this replaces, when the names match
        final List<Item> items = new ArrayList<Item>();
        long bytes;

        int count(Action a) {
            int n = 0;
            for (Item it : items)
                if (it.action == a)
                    n++;
            return n;
        }

        int executables() {
            int n = 0;
            for (Item it : items)
                if (it.installs() && it.executable)
                    n++;
            return n;
        }
    }

    private static final Set<String> CLEO_EXT = set(".cs", ".csa", ".csi", ".fxt");
    private static final Set<String> LUA_EXT = set(".lua", ".luac");
    private static final Set<String> WINDOWS_EXT = set(".asi", ".dll", ".exe", ".cleo", ".bat", ".cmd", ".msi");
    private static final Set<String> GAME_EXT = set(".dff", ".txd", ".col", ".ifp", ".ipl", ".ide", ".dat", ".cfg",
            ".fxp", ".img", ".wav", ".ogg", ".mp3", ".gxt", ".zon", ".rrr", ".scm", ".ifo", ".fxs");
    private static final Set<String> DOC_EXT = set(".txt", ".pdf", ".doc", ".docx", ".rtf", ".url", ".htm", ".html",
            ".jpg", ".jpeg", ".png", ".bmp", ".gif", ".md", ".nfo", ".webp", ".lnk");
    /** folder names that say where a file belongs, whatever wraps them */
    private static final String[] ANCHORS = {"modloader", "cleo", "moonloader", "scripts", "cleo_text"};
    private static final Set<String> GAME_DIRS = set("data", "models", "anim", "audio", "text", "movies");

    private static Set<String> set(String... v) {
        Set<String> s = new HashSet<String>();
        for (String x : v)
            s.add(x);
        return s;
    }

    static String lower(String s) {
        return PluginPolicyFile.asciiLower(s);
    }

    static String ext(String path) {
        int slash = path.lastIndexOf('/'), dot = path.lastIndexOf('.');
        return dot > slash ? lower(path.substring(dot)) : "";
    }

    static String base(String path) {
        return path.substring(path.lastIndexOf('/') + 1);
    }

    /**
     * An archive name made safe, or null with why[0] set. Backslashes are separators; "." parts are dropped. A
     * name is refused when it is absolute, has a drive, climbs with "..", has a hidden part, a control or
     * Windows-reserved character, a part ending in a dot or space, or is too long or deep.
     */
    static String clean(String name, String[] why) {
        if (name == null) {
            why[0] = "nama file bukan UTF-8";
            return null;
        }
        String n = name.replace('\\', '/');
        if (n.startsWith("/")) {
            why[0] = "path absolut";
            return null;
        }
        if (n.length() >= 2 && n.charAt(1) == ':') {
            why[0] = "path drive Windows";
            return null;
        }
        List<String> parts = new ArrayList<String>();
        for (String part : n.split("/", -1)) {
            if (part.isEmpty() || part.equals("."))
                continue;
            if (part.equals("..")) {
                why[0] = "naik folder (..)";
                return null;
            }
            if (part.startsWith(".")) {
                why[0] = "nama tersembunyi";
                return null;
            }
            for (int i = 0; i < part.length(); i++) {
                char c = part.charAt(i);
                if (c < 0x20 || c == 0x7F || ":*?\"<>|".indexOf(c) >= 0) {
                    why[0] = "karakter tidak valid";
                    return null;
                }
            }
            char last = part.charAt(part.length() - 1);
            if (last == '.' || last == ' ' || part.length() > MAX_PART) {
                why[0] = "nama tidak valid";
                return null;
            }
            parts.add(part);
        }
        if (parts.isEmpty()) {
            why[0] = "nama kosong";
            return null;
        }
        String out = String.join("/", parts);
        if (parts.size() > MAX_DEPTH || out.length() > MAX_PATH) {
            why[0] = "path terlalu panjang";
            return null;
        }
        return out;
    }

    /** a mod's name as a ModLoader folder and its id: letters, digits, space, - _ ( ) . only */
    static String modName(String raw) {
        StringBuilder b = new StringBuilder();
        for (int i = 0; i < raw.length() && b.length() < 48; i++) {
            char c = raw.charAt(i);
            boolean ok = Character.isLetterOrDigit(c) || " -_().".indexOf(c) >= 0;
            b.append(ok && c >= 0x20 ? c : ' ');
        }
        String s = b.toString().trim().replaceAll(" +", " ");
        while (s.endsWith("."))
            s = s.substring(0, s.length() - 1).trim();
        while (s.startsWith("."))
            s = s.substring(1).trim();
        return s.isEmpty() ? "Mod" : s;
    }

    static String modId(String name) {
        StringBuilder b = new StringBuilder();
        for (char c : lower(name).toCharArray())
            b.append((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ? c : '-');
        String s = b.toString().replaceAll("-+", "-");
        s = s.replaceAll("^-|-$", "");
        return s.isEmpty() ? "mod" : s;
    }

    static String archiveBase(String fileName) {
        String n = fileName;
        for (String e : new String[]{".zip", ".rar", ".7z"})
            if (lower(n).endsWith(e))
                return n.substring(0, n.length() - e.length());
        return n;
    }

    /**
     * The game-relative file for rel, or null when it leaves the game folder (a link on the way included): the
     * canonical path must be the game folder's canonical path plus exactly the same parts.
     */
    static File inside(File game, String rel) {
        File f = GameFolder.resolve(game, rel);
        try {
            String rootAbs = game.getAbsolutePath(), fAbs = f.getAbsolutePath();
            if (!fAbs.startsWith(rootAbs + File.separator))
                return null;
            String tail = fAbs.substring(rootAbs.length());
            String rootCan = game.getCanonicalPath(), fCan = f.getCanonicalPath();
            if (!fCan.equals(rootCan + tail))
                return null;
            // and each existing part below the game folder is itself no link (a volume whose canonical path does
            // not resolve links, e.g. a Windows host, is covered too)
            for (File part = f; part != null && !part.getAbsolutePath().equals(rootAbs); part = part.getParentFile())
                if (Links.is(part))
                    return null;
            return f;
        } catch (IOException | SecurityException e) {
            return null;
        }
    }

    /** java.nio.file where it exists (Android 8+, the host); Android 7 has the canonical check above */
    static final class Links {
        private static final boolean NIO;

        static {
            boolean ok;
            try {
                Class.forName("java.nio.file.Files");
                ok = true;
            } catch (ClassNotFoundException | LinkageError e) {
                ok = false;
            }
            NIO = ok;
        }

        static boolean is(File f) {
            return NIO && Nio.isLink(f);
        }

        private static final class Nio {
            static boolean isLink(File f) {
                return java.nio.file.Files.isSymbolicLink(f.toPath());
            }
        }
    }

    /**
     * The existing folder's own spelling (CLEO vs cleo), read from the listing: on a case-insensitive volume
     * (Android's shared storage) any spelling "exists", and the manifest should name the folder as it is.
     */
    private static String anchorName(File game, String anchor) {
        String preferred = anchor.equals("cleo") ? "CLEO" : anchor;
        File[] entries = game.listFiles();
        if (entries != null) {
            for (File e : entries)
                if (e.isDirectory() && e.getName().equals(preferred))
                    return preferred;
            for (File e : entries)
                if (e.isDirectory() && e.getName().equalsIgnoreCase(preferred))
                    return e.getName();
        }
        return preferred;
    }

    static Plan plan(String archiveFileName, long archiveSize, ModArchive.Listing listing, File game,
            List<ModManifest> installed, long usableSpace) {
        Plan plan = new Plan();
        plan.format = listing.format == null ? "" : listing.format;
        if (listing.error != null) {
            plan.blocked = ModArchive.explain(listing.error);
            return plan;
        }
        // 1. every name cleaned; links, devices and folders out
        List<Item> files = new ArrayList<Item>();
        for (ModArchive.Entry e : listing.entries) {
            if (e.type == ModArchive.DIR)
                continue;
            String[] why = {""};
            String cleaned = clean(e.name, why);
            Item it = new Item(e, cleaned != null ? cleaned : (e.name == null ? "?" : e.name));
            plan.items.add(it);
            if (cleaned == null) {
                it.action = Action.REFUSE;
                it.reason = why[0];
            } else if (e.type == ModArchive.LINK) {
                it.action = Action.REFUSE;
                it.reason = "tautan (symlink/hardlink)";
            } else if (e.type != ModArchive.FILE) {
                it.action = Action.REFUSE;
                it.reason = "bukan file biasa";
            } else {
                files.add(it);
            }
        }
        // 2. one wrapping folder (e.g. "Lampu sen/") names the mod and is not part of a destination
        String wrapper = null;
        for (Item it : files) {
            int slash = it.source.indexOf('/');
            String first = slash < 0 ? null : it.source.substring(0, slash);
            if (first == null || isAnchor(first) || GAME_DIRS.contains(lower(first))) {
                wrapper = null;
                break;
            }
            if (wrapper == null)
                wrapper = first;
            else if (!wrapper.equals(first)) {
                wrapper = null;
                break;
            }
        }
        plan.modName = modName(wrapper != null ? wrapper : archiveBase(archiveFileName));
        plan.modId = modId(plan.modName);
        for (ModManifest m : installed)
            if (m.id.equals(plan.modId))
                plan.updateOf = m.id;
        // 3. where each file goes
        Set<String> folderOfScripts = new HashSet<String>();
        for (Item it : files)
            if (CLEO_EXT.contains(ext(it.source)))
                folderOfScripts.add(parent(it.source));
        for (Item it : files)
            route(game, plan, wrapper, it, folderOfScripts);
        // 4. against the game folder, the installed mods and each other
        Map<String, ModManifest.FileRec> owned = new HashMap<String, ModManifest.FileRec>();
        Map<String, String> ownerOf = new HashMap<String, String>();
        for (ModManifest m : installed)
            for (ModManifest.FileRec f : m.files) {
                String key = lower(f.path);
                if (m.id.equals(plan.modId))
                    owned.put(key, f);
                else if (!ownerOf.containsKey(key))
                    ownerOf.put(key, m.name);
            }
        Set<String> taken = new HashSet<String>();
        for (Item it : plan.items) {
            if (!it.installs())
                continue;
            String key = lower(it.dest);
            if (!taken.add(key)) {
                it.action = Action.REFUSE;
                it.reason = "nama ganda di arsip";
                continue;
            }
            File dest = inside(game, it.dest);
            if (dest == null) {
                it.action = Action.REFUSE;
                it.reason = "di luar folder game";
                continue;
            }
            if (blockedByFile(game, it.dest)) {
                it.action = Action.REFUSE;
                it.reason = "jalur tujuan terhalang file";
                continue;
            }
            if (dest.isDirectory()) {
                it.action = Action.REFUSE;
                it.reason = "tujuan adalah folder";
                continue;
            }
            if (!dest.exists())
                continue;
            ModManifest.FileRec mine = owned.get(key);
            if (mine != null && !ownerOf.containsKey(key) && mine.sha.equals(ModFiles.sha256(dest))) {
                it.action = Action.REPLACE_OWN;
            } else {
                it.action = Action.OVERWRITE;
                it.owner = ownerOf.containsKey(key) ? ownerOf.get(key) : "";
            }
        }
        // 5. sizes, encryption, space
        long total = 0;
        int installs = 0;
        for (Item it : plan.items) {
            if (!it.installs())
                continue;
            installs++;
            if (it.entry.encrypted) {
                plan.blocked = ModArchive.explain("password");
                return plan;
            }
            if (it.entry.size > MAX_ENTRY) {
                plan.blocked = "file " + it.source + " melebihi 1 GiB";
                return plan;
            }
            if (it.entry.size > 0)
                total += it.entry.size;
        }
        plan.bytes = total;
        if (installs == 0)
            plan.blocked = "tidak ada file yang bisa dipasang dari arsip ini";
        else if (total > MAX_TOTAL)
            plan.blocked = "isi arsip melebihi 4 GiB";
        else if (archiveSize > 0 && total > RATIO_FLOOR && total / archiveSize > MAX_RATIO)
            plan.blocked = "rasio kompresi tidak wajar (kemungkinan arsip bom)";
        else if (usableSpace >= 0 && usableSpace < total + total / 10 + 16L * 1024 * 1024)
            plan.blocked = "ruang penyimpanan tidak cukup";
        return plan;
    }

    private static boolean isAnchor(String part) {
        for (String a : ANCHORS)
            if (a.equals(lower(part)))
                return true;
        return false;
    }

    private static String parent(String path) {
        int slash = path.lastIndexOf('/');
        return slash < 0 ? "" : path.substring(0, slash);
    }

    /** a folder on the way to rel that exists as a file */
    private static boolean blockedByFile(File game, String rel) {
        File f = game;
        String[] parts = rel.split("/");
        for (int i = 0; i < parts.length - 1; i++) {
            f = GameFolder.child(f, parts[i]);
            if (f.isFile())
                return true;
        }
        return false;
    }

    private static void route(File game, Plan plan, String wrapper, Item it, Set<String> folderOfScripts) {
        String path = wrapper != null ? it.source.substring(wrapper.length() + 1) : it.source;
        String[] parts = path.split("/");
        String e = ext(path);
        it.executable = CLEO_EXT.contains(e) && !e.equals(".fxt") || LUA_EXT.contains(e) || e.equals(".so");
        if (WINDOWS_EXT.contains(e)) {
            it.action = Action.REFUSE;
            it.reason = "program/plugin Windows: tidak bisa jalan di Android";
            return;
        }
        if (lower(base(path)).equals("modloader.ini")) {
            it.action = Action.REFUSE;
            it.reason = "konfigurasi ModLoader milik pengguna";
            return;
        }
        for (int i = 0; i < parts.length - 1; i++) {
            String a = lower(parts[i]);
            if (!isAnchor(a))
                continue;
            String rest = String.join("/", java.util.Arrays.copyOfRange(parts, i + 1, parts.length));
            if (a.equals("modloader")) {
                it.dest = anchorName(game, "modloader") + "/" + (parts.length - i - 1 >= 2 ? rest
                        : plan.modName + "/" + rest);
            } else if (a.equals("cleo_text")) {
                it.dest = anchorName(game, "cleo") + "/cleo_text/" + rest;
            } else {
                it.dest = anchorName(game, a) + "/" + rest;
            }
            if (a.equals("scripts") && !e.equals(".so") && !e.equals(".ini")) {
                it.action = Action.SKIP;
                it.reason = "bukan plugin ELF";
            }
            return;
        }
        String name = parts[parts.length - 1];
        if (CLEO_EXT.contains(e) || (e.equals(".ini") && folderOfScripts.contains(parent(it.source))))
            it.dest = anchorName(game, "cleo") + "/" + name;
        else if (LUA_EXT.contains(e))
            it.dest = anchorName(game, "moonloader") + "/" + name;
        else if (e.equals(".so"))
            it.dest = anchorName(game, "scripts") + "/" + name;
        else if (GAME_EXT.contains(e))
            it.dest = anchorName(game, "modloader") + "/" + plan.modName + "/" + path;
        else if (DOC_EXT.contains(e)) {
            it.action = Action.SKIP;
            it.reason = "dokumen (tidak dipasang)";
        } else {
            it.action = Action.SKIP;
            it.reason = "jenis file tidak dikenal (tidak dipasang)";
        }
        // a destination is never inside the saves, the launcher's data or another hidden folder
        if (it.installs()) {
            String first = lower(it.dest.split("/")[0]);
            if (first.equals("user") || first.startsWith(".")) {
                it.action = Action.REFUSE;
                it.reason = "folder terlindungi";
            }
        }
    }

    /** the lines of the preview dialog (Indonesian), at most limit file lines */
    static String describe(Plan p, int limit) {
        StringBuilder b = new StringBuilder();
        b.append("Mod: ").append(p.modName).append(p.updateOf.isEmpty() ? "" : " (memperbarui versi terpasang)")
                .append("\nArsip: ").append(p.format).append('\n');
        if (p.blocked != null)
            return b.append("TIDAK BISA DIPASANG: ").append(p.blocked).append('\n').toString();
        b.append("Dipasang ").append(p.count(Action.INSTALL) + p.count(Action.REPLACE_OWN) + p.count(Action.OVERWRITE))
                .append(" file (").append(ModFiles.size(p.bytes)).append("), menimpa ")
                .append(p.count(Action.OVERWRITE)).append(", dilewati ").append(p.count(Action.SKIP))
                .append(", ditolak ").append(p.count(Action.REFUSE)).append('\n');
        if (p.executables() > 0)
            b.append(p.executables()).append(" skrip/plugin baru menunggu izin sebelum jalan (PLAY menanyakannya)\n");
        int shown = 0;
        for (Item it : p.items) {
            if (shown++ >= limit) {
                b.append("\u2026 ").append(p.items.size() - limit).append(" lainnya\n");
                break;
            }
            switch (it.action) {
                case INSTALL: b.append("+ ").append(it.dest); break;
                case REPLACE_OWN: b.append("~ ").append(it.dest); break;
                case OVERWRITE: b.append("! ").append(it.dest).append("  (menimpa ")
                        .append(it.owner.isEmpty() ? "file yang sudah ada; dicadangkan" : "file mod " + it.owner)
                        .append(')'); break;
                case SKIP: b.append("- ").append(it.source).append("  (").append(it.reason).append(')'); break;
                default: b.append("x ").append(it.source).append("  (").append(it.reason).append(')');
            }
            b.append('\n');
        }
        return b.toString();
    }

    private ModInstallPlanner() {
    }
}
