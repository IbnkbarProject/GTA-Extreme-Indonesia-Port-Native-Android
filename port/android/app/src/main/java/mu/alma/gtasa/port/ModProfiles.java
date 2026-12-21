package mu.alma.gtasa.port;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.Comparator;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;

/**
 * v1.1.0 (55) P07: mod profiles, kept where the engine reads them: modloader.ini's [Folder.Config] Profile and its
 * [Profiles.&lt;name&gt;.&lt;part&gt;] sections (mod_formats.h ParseModloaderIni, PC modloader's Profiles.md). One
 * source: no profile copy elsewhere. Every operation here is a pure text change (host-tested); write() keeps a copy of
 * the file as it was in .gtaind/profiles/backups/ first (RESTORE), and lines the launcher does not understand are kept.
 * The file is read and written as ISO-8859-1, as GameFolder.setModEnabled does, so no byte of it changes but the ones
 * an operation means to.
 */
final class ModProfiles {
    static final String DEFAULT = "Default";
    static final int MAX_NAME = 32;
    static final int MAX_FILE = 1 << 20;
    static final int MAX_IMPORT = 256 << 10;
    static final int MAX_IMPORT_LINES = 4000;
    static final int KEEP_BACKUPS = 10;
    static final String BACKUPS = ".gtaind/profiles/backups";
    /** the parts of a profile the engine reads; an import keeps only these */
    static final List<String> PARTS = Arrays.asList("config", "priority", "ignoremods", "includemods", "ignorefiles");
    static final List<String> CONFIG_KEYS = Arrays.asList("ignoreallmods", "ignoreallfiles", "excludeallmods");

    private ModProfiles() {
    }

    /** An operation's answer: the new text, or why not. */
    static final class Change {
        final String text, error;

        private Change(String text, String error) {
            this.text = text;
            this.error = error;
        }

        static Change ok(String text) {
            return new Change(text, null);
        }

        static Change fail(String error) {
            return new Change(null, error);
        }
    }

    // ---- names -----------------------------------------------------------------------------------------------

    /** a name the sections can carry: letters, digits, space, '_' and '-', no dot (the section separator) */
    static String validName(String name) {
        if (name == null)
            return null;
        String n = name.trim();
        if (n.isEmpty() || n.length() > MAX_NAME)
            return null;
        for (int i = 0; i < n.length(); i++) {
            char c = n.charAt(i);
            if (!(c >= 'a' && c <= 'z' || c >= 'A' && c <= 'Z' || c >= '0' && c <= '9' || c == ' ' || c == '_'
                    || c == '-'))
                return null;
        }
        return n;
    }

    static String lower(String s) {
        return s.toLowerCase(Locale.ROOT);
    }

    private static List<String> lines(String contents) {
        List<String> lines = new ArrayList<String>(Arrays.asList(contents.split("\r?\n", -1)));
        while (!lines.isEmpty() && lines.get(lines.size() - 1).isEmpty())
            lines.remove(lines.size() - 1);
        return lines;
    }

    private static String end(String contents) {
        return contents.contains("\r\n") || contents.isEmpty() ? "\r\n" : "\n";
    }

    private static String join(List<String> lines, String end) {
        StringBuilder out = new StringBuilder();
        for (String line : lines)
            out.append(line).append(end);
        return out.toString();
    }

    /** a header's name, lowercase; null for a line that is no header */
    private static String header(String line) {
        String text = line.trim();
        if (!text.startsWith("["))
            return null;
        int close = text.indexOf(']');
        return lower(text.substring(1, close < 0 ? text.length() : close).trim());
    }

    /** "profiles.<name>.<part>" -> name as written in the header (case kept), else null */
    private static String profileOf(String line) {
        String text = line.trim();
        if (!text.startsWith("["))
            return null;
        int close = text.indexOf(']');
        String inner = text.substring(1, close < 0 ? text.length() : close).trim();
        if (!lower(inner).startsWith("profiles."))
            return null;
        int dot = inner.indexOf('.', 9);
        return dot > 9 ? inner.substring(9, dot) : null;
    }

    private static String partOf(String line) {
        String h = header(line);
        if (h == null || !h.startsWith("profiles."))
            return null;
        int dot = h.indexOf('.', 9);
        return dot > 9 ? h.substring(dot + 1) : null;
    }

    /** [Folder.Config]'s Profile as written, "Default" without one (ModloaderProfileName) */
    static String active(String contents) {
        return GameFolder.ModSettings.parse(contents).profileName;
    }

    /** every profile the file names, the active one and Default included, by case-insensitive name, sorted */
    static List<String> names(String contents) {
        Map<String, String> found = new LinkedHashMap<String, String>();
        found.put(lower(DEFAULT), DEFAULT);
        String active = active(contents);
        found.put(lower(active), active);
        for (String line : lines(contents)) {
            String p = profileOf(line);
            if (p != null && !p.trim().isEmpty() && !found.containsKey(lower(p.trim())))
                found.put(lower(p.trim()), p.trim());
        }
        List<String> out = new ArrayList<String>(found.values());
        Collections.sort(out, String.CASE_INSENSITIVE_ORDER);
        return out;
    }

    static boolean exists(String contents, String name) {
        for (String n : names(contents))
            if (n.equalsIgnoreCase(name))
                return true;
        return false;
    }

    // ---- operations ------------------------------------------------------------------------------------------

    /** [Folder.Config] Profile = name: the line replaced, or added under the header, or the section added */
    static Change setActive(String contents, String name) {
        String n = validName(name);
        if (n == null)
            return Change.fail("nama profil tidak valid");
        if (!exists(contents, n))
            return Change.fail("profil tidak ada: " + n);
        String end = end(contents);
        List<String> lines = lines(contents);
        int configAt = -1;
        boolean inConfig = false, done = false;
        for (int i = 0; i < lines.size(); i++) {
            String h = header(lines.get(i));
            if (h != null) {
                inConfig = h.equals("folder.config");
                if (inConfig && configAt < 0)
                    configAt = i;
                continue;
            }
            String text = lines.get(i).trim();
            int equals = text.indexOf('=');
            if (inConfig && equals >= 0 && lower(text.substring(0, equals).trim()).equals("profile")) {
                lines.set(i, text.substring(0, equals).trim() + " = " + n);
                done = true;
            }
        }
        if (!done) {
            if (configAt >= 0) {
                lines.add(configAt + 1, "Profile = " + n);
            } else {
                if (!lines.isEmpty())
                    lines.add("");
                lines.add("[Folder.Config]");
                lines.add("Profile = " + n);
            }
        }
        return Change.ok(join(lines, end));
    }

    /** a new, empty profile: every pack on at its default priority until the player changes it */
    static Change create(String contents, String name) {
        String n = validName(name);
        if (n == null)
            return Change.fail("nama profil tidak valid");
        if (exists(contents, n))
            return Change.fail("profil sudah ada: " + n);
        List<String> lines = lines(contents);
        if (!lines.isEmpty())
            lines.add("");
        lines.add("[Profiles." + n + ".Config]");
        return Change.ok(join(lines, end(contents)));
    }

    /** the lines of one profile's sections, headers included, in file order */
    private static List<String> sectionsOf(List<String> lines, String name) {
        List<String> out = new ArrayList<String>();
        boolean inside = false;
        for (String line : lines) {
            if (header(line) != null) {
                String p = profileOf(line);
                inside = p != null && p.trim().equalsIgnoreCase(name);
                if (inside && !out.isEmpty() && !out.get(out.size() - 1).isEmpty())
                    out.add("");
            }
            if (inside)
                out.add(line);
        }
        while (!out.isEmpty() && out.get(out.size() - 1).trim().isEmpty())
            out.remove(out.size() - 1);
        return out;
    }

    /** a header of one profile renamed: [Profiles.from.Part] -> [Profiles.to.Part], the part as written */
    private static String renamedHeader(String line, String to) {
        String text = line.trim();
        int close = text.indexOf(']');
        String inner = text.substring(1, close < 0 ? text.length() : close).trim();
        int dot = inner.indexOf('.', 9);
        return "[Profiles." + to + inner.substring(dot) + "]";
    }

    static Change duplicate(String contents, String from, String to) {
        String n = validName(to);
        if (n == null)
            return Change.fail("nama profil tidak valid");
        if (!exists(contents, from))
            return Change.fail("profil tidak ada: " + from);
        if (exists(contents, n))
            return Change.fail("profil sudah ada: " + n);
        List<String> lines = lines(contents);
        List<String> copy = sectionsOf(lines, from);
        if (!lines.isEmpty())
            lines.add("");
        if (copy.isEmpty()) {
            lines.add("[Profiles." + n + ".Config]");
        } else {
            for (String line : copy)
                lines.add(profileOf(line) != null ? renamedHeader(line, n) : line);
        }
        return Change.ok(join(lines, end(contents)));
    }

    static Change rename(String contents, String from, String to) {
        String n = validName(to);
        if (n == null)
            return Change.fail("nama profil tidak valid");
        if (!exists(contents, from))
            return Change.fail("profil tidak ada: " + from);
        if (exists(contents, n) && !n.equalsIgnoreCase(from))
            return Change.fail("profil sudah ada: " + n);
        boolean wasActive = active(contents).equalsIgnoreCase(from);
        List<String> lines = lines(contents);
        boolean any = false;
        for (int i = 0; i < lines.size(); i++) {
            String p = profileOf(lines.get(i));
            if (p != null && p.trim().equalsIgnoreCase(from)) {
                lines.set(i, renamedHeader(lines.get(i), n));
                any = true;
            }
        }
        if (!any) {
            if (!lines.isEmpty())
                lines.add("");
            lines.add("[Profiles." + n + ".Config]");
        }
        String text = join(lines, end(contents));
        return wasActive ? setActive(text, n) : Change.ok(text);
    }

    /** a profile's sections removed; never the active one (switch first), and other lines stay */
    static Change delete(String contents, String name) {
        if (!exists(contents, name))
            return Change.fail("profil tidak ada: " + name);
        if (active(contents).equalsIgnoreCase(name))
            return Change.fail("profil aktif tidak bisa dihapus: aktifkan profil lain dulu");
        List<String> lines = lines(contents);
        List<String> out = new ArrayList<String>();
        boolean drop = false;
        for (String line : lines) {
            if (header(line) != null) {
                String p = profileOf(line);
                drop = p != null && p.trim().equalsIgnoreCase(name);
            }
            if (!drop)
                out.add(line);
        }
        // the blank lines a removed section leaves at the end
        while (!out.isEmpty() && out.get(out.size() - 1).trim().isEmpty())
            out.remove(out.size() - 1);
        return Change.ok(join(out, end(contents)));
    }

    /**
     * Pack's priority in the profile ([Profiles.p.Priority], 1..100: higher is loaded later and wins). The
     * pack's old lines in that section go; a global [Priority] that would still decide is reported, not edited.
     */
    static Change setPriority(String contents, String profile, String pack, int value) {
        if (value < 1 || value > 100)
            return Change.fail("prioritas harus 1 sampai 100");
        if (!exists(contents, profile))
            return Change.fail("profil tidak ada: " + profile);
        if (pack == null || pack.isEmpty() || pack.contains("=") || pack.contains("[") || pack.contains("\n"))
            return Change.fail("nama mod tidak valid");
        String key = lower(pack.trim());
        String wanted = "profiles." + lower(profile) + ".priority";
        List<String> lines = lines(contents);
        String sectionName = null;
        boolean inside = false;
        int at = -1;
        for (int i = 0; i < lines.size(); i++) {
            String h = header(lines.get(i));
            if (h != null) {
                inside = h.equals(wanted);
                if (inside) {
                    at = i + 1;
                    sectionName = lines.get(i);
                }
                continue;
            }
            if (!inside)
                continue;
            String text = lines.get(i).trim();
            int equals = text.indexOf('=');
            if (equals >= 0 && lower(text.substring(0, equals).trim()).equals(key)) {
                lines.remove(i--);
                continue;
            }
            if (!text.isEmpty())
                at = i + 1;
        }
        String entry = pack.trim() + " = " + value;
        if (sectionName == null) {
            if (!lines.isEmpty())
                lines.add("");
            lines.add("[Profiles." + profileName(contents, profile) + ".Priority]");
            lines.add(entry);
        } else {
            lines.add(at, entry);
        }
        String text = join(lines, end(contents));
        if (GameFolder.ModSettings.parse(text, profile).priorityOf(key) != value)
            return Change.fail("prioritas " + pack + " juga diatur di bagian [Priority] global modloader.ini");
        return Change.ok(text);
    }

    /** the profile's name as the file writes it (its first header's case), else as given */
    private static String profileName(String contents, String profile) {
        for (String n : names(contents))
            if (n.equalsIgnoreCase(profile))
                return n;
        return profile;
    }

    // ---- load order ------------------------------------------------------------------------------------------

    /** One pack as the profile loads it. */
    static final class Pack {
        final String name;
        final boolean enabled;
        final int priority;

        Pack(String name, boolean enabled, int priority) {
            this.name = name;
            this.enabled = enabled;
            this.priority = priority;
        }
    }

    /**
     * The packs in the engine's order (modloader.cpp ModFileBefore: priority, then path by ASCII case, then
     * bytes): the later one wins a file both have. Disabled packs at the end, by name.
     */
    static List<Pack> loadOrder(String contents, String profile, List<String> packs) {
        final GameFolder.ModSettings s = GameFolder.ModSettings.parse(contents, profile);
        List<Pack> on = new ArrayList<Pack>(), off = new ArrayList<Pack>();
        for (String p : packs) {
            boolean enabled = s.enabled(p);
            (enabled ? on : off).add(new Pack(p, enabled, s.priorityOf(p)));
        }
        Collections.sort(on, new Comparator<Pack>() {
            @Override
            public int compare(Pack a, Pack b) {
                if (a.priority != b.priority)
                    return a.priority < b.priority ? -1 : 1;
                return pathOrder(a.name + "/", b.name + "/");
            }
        });
        Collections.sort(off, new Comparator<Pack>() {
            @Override
            public int compare(Pack a, Pack b) {
                return a.name.compareToIgnoreCase(b.name);
            }
        });
        on.addAll(off);
        return on;
    }

    /** strcasecmp (ASCII case only) over the UTF-8 bytes, then the bytes: modloader.cpp PathBefore */
    static int pathOrder(String a, String b) {
        byte[] x = a.getBytes(StandardCharsets.UTF_8), y = b.getBytes(StandardCharsets.UTF_8);
        int n = Math.min(x.length, y.length);
        for (int i = 0; i < n; i++) {
            int p = asciiLower(x[i] & 0xff), q = asciiLower(y[i] & 0xff);
            if (p != q)
                return p - q;
        }
        if (x.length != y.length)
            return x.length - y.length;
        for (int i = 0; i < n; i++)
            if (x[i] != y[i])
                return (x[i] & 0xff) - (y[i] & 0xff);
        return 0;
    }

    private static int asciiLower(int c) {
        return c >= 'A' && c <= 'Z' ? c + 32 : c;
    }

    // ---- export / import -------------------------------------------------------------------------------------

    static final String EXPORT_HEAD = "; GTA Extreme Indonesia - profil mod (modloader.ini)";

    /** the profile's sections as a file of their own, to keep or share */
    static String exportText(String contents, String profile) {
        List<String> out = new ArrayList<String>();
        out.add(EXPORT_HEAD);
        out.add("; profile: " + profileName(contents, profile));
        List<String> sections = sectionsOf(lines(contents), profile);
        if (sections.isEmpty())
            sections = Collections.singletonList("[Profiles." + profileName(contents, profile) + ".Config]");
        out.addAll(sections);
        return join(out, "\r\n");
    }

    /**
     * An exported profile added under the name given. Read as untrusted: one profile's sections, the parts the
     * engine reads and their keys only, bounded in size; anything else refused or dropped (counted in the result).
     */
    static Change importText(String contents, String imported, String name) {
        String n = validName(name);
        if (n == null)
            return Change.fail("nama profil tidak valid");
        if (exists(contents, n))
            return Change.fail("profil sudah ada: " + n);
        if (imported == null || imported.length() > MAX_IMPORT)
            return Change.fail("file profil terlalu besar atau kosong");
        List<String> in = lines(imported);
        if (in.size() > MAX_IMPORT_LINES)
            return Change.fail("file profil terlalu banyak baris");
        String source = null;
        String part = null;
        List<String> add = new ArrayList<String>();
        int kept = 0;
        for (String line : in) {
            for (int i = 0; i < line.length(); i++) {
                char c = line.charAt(i);
                if (c < 0x20 && c != '\t' || c == 0x7f || c > 0xff)
                    return Change.fail("file profil memuat karakter tidak valid");
            }
            String text = line.trim();
            if (text.isEmpty() || text.startsWith(";") || text.startsWith("#"))
                continue;
            if (text.startsWith("[")) {
                String p = profileOf(text);
                String pt = partOf(text);
                if (p == null || pt == null || p.trim().isEmpty())
                    return Change.fail("bukan file profil: bagian " + text);
                if (source == null)
                    source = p.trim();
                else if (!source.equalsIgnoreCase(p.trim()))
                    return Change.fail("file memuat lebih dari satu profil");
                part = PARTS.contains(pt) ? pt : null;
                if (part != null) {
                    if (!add.isEmpty())
                        add.add("");
                    add.add(renamedHeader(text, n));
                }
                continue;
            }
            if (part == null)
                continue;  // a part the engine does not read
            if (text.length() > 256)
                continue;
            int equals = text.indexOf('=');
            String key = lower((equals < 0 ? text : text.substring(0, equals)).trim());
            if (key.isEmpty())
                continue;
            if (part.equals("config") && !CONFIG_KEYS.contains(key))
                continue;  // Parents and the like: not supported by the engine
            if (part.equals("priority") && equals < 0)
                continue;
            add.add(text);
            kept++;
        }
        if (source == null)
            return Change.fail("bukan file profil: tidak ada bagian [Profiles.<nama>.*]");
        List<String> lines = lines(contents);
        if (!lines.isEmpty())
            lines.add("");
        if (add.isEmpty())
            add.add("[Profiles." + n + ".Config]");
        lines.addAll(add);
        return Change.ok(join(lines, end(contents)));
    }

    // ---- the file --------------------------------------------------------------------------------------------

    static File iniOf(File game) {
        return GameFolder.child(GameFolder.child(game, "modloader"), "modloader.ini");
    }

    /** the file's text ("" when there is none), null when unreadable or past MAX_FILE */
    static String read(File game) {
        File ini = iniOf(game);
        if (!ini.exists())
            return "";
        if (!ini.isFile() || ini.length() > MAX_FILE)
            return null;
        try (InputStream in = new FileInputStream(ini)) {
            ByteArrayOutputStream all = new ByteArrayOutputStream();
            byte[] buffer = new byte[8192];
            int n;
            while ((n = in.read(buffer)) > 0) {
                all.write(buffer, 0, n);
                if (all.size() > MAX_FILE)
                    return null;
            }
            return new String(all.toByteArray(), StandardCharsets.ISO_8859_1);
        } catch (IOException | SecurityException e) {
            return null;
        }
    }

    /**
     * The new text, the old file kept first as .gtaind/profiles/backups/modloader-&lt;now&gt;.ini (KEEP_BACKUPS
     * newest stay). Written to a temporary file, synced, then renamed over the old one. null when it worked.
     */
    static String write(File game, String text, long now) {
        if (text == null)
            return "tidak ada perubahan";
        byte[] bytes = text.getBytes(StandardCharsets.ISO_8859_1);
        if (!new String(bytes, StandardCharsets.ISO_8859_1).equals(text) || bytes.length > MAX_FILE)
            return "teks modloader.ini tidak valid";
        File ini = iniOf(game);
        String old = read(game);
        if (old == null)
            return "modloader.ini tidak terbaca";
        if (ini.isFile()) {
            File folder = new File(game, BACKUPS);
            if (!folder.isDirectory() && !folder.mkdirs())
                return "folder cadangan tidak bisa dibuat";
            File backup = new File(folder, "modloader-" + now + ".ini");
            for (int i = 1; backup.exists() && i < 100; i++)
                backup = new File(folder, "modloader-" + now + "-" + i + ".ini");
            if (!writeBytes(backup, old.getBytes(StandardCharsets.ISO_8859_1)))
                return "cadangan modloader.ini gagal ditulis";
            prune(game);
        }
        File folder = ini.getParentFile();
        if (!folder.isDirectory() && !folder.mkdirs())
            return "folder modloader tidak bisa dibuat";
        File temporary = new File(folder, ini.getName() + ".tmp");
        if (!writeBytes(temporary, bytes)) {
            temporary.delete();
            return "modloader.ini gagal ditulis";
        }
        if (!temporary.renameTo(ini) && !(ini.delete() && temporary.renameTo(ini))) {
            temporary.delete();
            return "modloader.ini gagal diganti";
        }
        return null;
    }

    private static boolean writeBytes(File f, byte[] bytes) {
        try (FileOutputStream out = new FileOutputStream(f)) {
            out.write(bytes);
            out.flush();
            try {
                out.getFD().sync();
            } catch (IOException ignored) {
                // some storage has no sync
            }
            return true;
        } catch (IOException | SecurityException e) {
            return false;
        }
    }

    /** the backups, newest first */
    static List<File> backups(File game) {
        List<File> out = new ArrayList<File>();
        File[] files = new File(game, BACKUPS).listFiles();
        if (files != null)
            for (File f : files)
                if (f.isFile() && f.getName().startsWith("modloader-") && f.getName().endsWith(".ini"))
                    out.add(f);
        Collections.sort(out, new Comparator<File>() {
            @Override
            public int compare(File a, File b) {
                long x = stampOf(a), y = stampOf(b);
                if (x != y)
                    return x > y ? -1 : 1;
                return b.getName().compareTo(a.getName());
            }
        });
        return out;
    }

    /** the time in a backup's name (modloader-&lt;millis&gt;[-n].ini), 0 when it has none */
    static long stampOf(File f) {
        String n = f.getName();
        String digits = n.substring("modloader-".length(), n.length() - 4);
        int dash = digits.indexOf('-');
        if (dash >= 0)
            digits = digits.substring(0, dash);
        try {
            return Long.parseLong(digits);
        } catch (NumberFormatException e) {
            return 0;
        }
    }

    private static void prune(File game) {
        List<File> all = backups(game);
        for (int i = KEEP_BACKUPS; i < all.size(); i++)
            all.get(i).delete();
    }

    /** a backup made the file again (the current one backed up first); null when it worked */
    static String restore(File game, File backup, long now) {
        if (backup == null || !backup.isFile() || backup.length() > MAX_FILE)
            return "cadangan tidak ada";
        File folder = new File(game, BACKUPS);
        try {
            if (!backup.getCanonicalFile().getParentFile().equals(folder.getCanonicalFile()))
                return "cadangan di luar folder cadangan";
        } catch (IOException e) {
            return "cadangan tidak terbaca";
        }
        try (InputStream in = new FileInputStream(backup)) {
            ByteArrayOutputStream all = new ByteArrayOutputStream();
            byte[] buffer = new byte[8192];
            int n;
            while ((n = in.read(buffer)) > 0)
                all.write(buffer, 0, n);
            return write(game, new String(all.toByteArray(), StandardCharsets.ISO_8859_1), now);
        } catch (IOException | SecurityException e) {
            return "cadangan tidak terbaca";
        }
    }
}
