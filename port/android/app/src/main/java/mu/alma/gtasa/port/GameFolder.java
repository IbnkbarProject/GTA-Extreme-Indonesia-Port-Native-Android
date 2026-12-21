package mu.alma.gtasa.port;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashMap;
import java.util.HashSet;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * The game folder's mod layout (CLEO/, modloader/, plugins/, imfx/, user/): creates what is
 * missing, seeds limit_adjuster.ini and counts what the launcher shows. Names are matched
 * without case, as the native side does (ResolvePath). Plain java.io, no Android classes.
 */
final class GameFolder {

    private static final String[] LAYOUT = {
            "CLEO", "modloader", "plugins", "user/MPACK", "user/SD", "user/DSL",
    };

    static final String LIMITS_FILE = "limit_adjuster.ini";
    /** What earlier launchers wrote: a file still exactly this was never edited by the player. */
    static final String OLD_LIMITS_DEFAULT =
            "; streaming memory in MB, read by the port at start\r\n"
                    + "StreamingMemory = 192\r\n";
    /** The launcher's choices for StreamingMemory, in MB (limits.cpp takes 24..512). */
    static final int[] STREAMING_CHOICES = {192, 256, 320, 384, 512};
    static final int STREAMING_MIN = 24, STREAMING_MAX = 512;

    static String limitsText(int megabytes) {
        return "; streaming memory in MB, read by the port at start\r\n"
                + "StreamingMemory = " + megabytes + "\r\n";
    }

    /** At or under this, StreamingMemory is the old seed's budget, too small for GTA IND's HD files. */
    static final int STREAMING_OLD_MAX = 192;

    /**
     * The streaming budget for a phone with this much memory (ActivityManager.MemoryInfo.totalMem):
     * 320 MB when it reports under 4 GiB, which includes every phone sold as 4 GB (they report
     * 3.6-3.8 GiB); 512 MB from 5 GiB, which includes every phone sold as 6 GB (5.5-5.8 GiB); 384 MB
     * between. GTA IND's gta3.img is 1.8 GB of HD models and textures, and 192 MB made the streamer
     * drop and reload walls' textures in sight. Unknown (0) counts as the middle phone.
     */
    static int defaultStreamingMemory(long totalMemBytes) {
        return defaultStreamingMemory(totalMemBytes, false);
    }

    /** v1.0.2 (v49): Android Go's budget (ActivityManager.isLowRamDevice()), and a 4 GB phone's that is not Go. */
    static final int STREAMING_GO = 192, STREAMING_4GB = 256;
    /** v1.0.2 (v49): at or under this a tier is a low-RAM one, which PLAY may lower a launcher's budget to. */
    static final int STREAMING_LOW_TIER_MAX = STREAMING_4GB;

    /**
     * v1.0.2 (v49): the tiers with Android Go. The four v1.0.2 (48) sessions on a TECNO KL4 (Android 14 Go, MemTotal
     * 3794 MB) at 320 MB ended with no crash line at RSS 931 MB, lmkd's kill (port_tecno_kl4_v48_latest_10.log):
     * - Android Go (lowRamDevice): 192 MB, whatever the RAM;
     * - up to 4 GiB (MemTotal at or under 4096 MB, every phone sold as 4 GB): 256 MB;
     * - up to 5 GiB: 384 MB; from 5 GiB (every phone sold as 6 GB or 8 GB): 512 MB.
     * Unknown memory (0) that is not Go counts as the middle phone.
     */
    static int defaultStreamingMemory(long totalMemBytes, boolean lowRamDevice) {
        if (lowRamDevice)
            return STREAMING_GO;
        if (totalMemBytes > 0 && totalMemBytes <= 4096L * 1024 * 1024)
            return STREAMING_4GB;
        if (totalMemBytes >= 5120L * 1024 * 1024)
            return 512;
        return 384;
    }

    private GameFolder() {
    }

    /** parent/name in whatever case it is on disk, or parent/name itself if nothing matches. */
    static File child(File parent, String name) {
        File exact = new File(parent, name);
        if (exact.exists())
            return exact;
        File[] entries = parent.listFiles();
        if (entries != null) {
            for (File entry : entries) {
                if (entry.getName().equalsIgnoreCase(name))
                    return entry;
            }
        }
        return exact;
    }

    /** A path of '/'-separated components under root, each matched without case. */
    static File resolve(File root, String path) {
        File file = root;
        for (String part : path.split("/")) {
            if (!part.isEmpty())
                file = child(file, part);
        }
        return file;
    }

    /** Creates the missing folders of the layout; false if one could not be made. */
    static boolean ensureLayout(File root) {
        boolean ok = true;
        for (String path : LAYOUT) {
            File folder = resolve(root, path);
            if (!folder.isDirectory() && !folder.mkdirs())
                ok = false;
        }
        return ok;
    }

    /**
     * Writes limit_adjuster.ini with the given budget when the folder has none, or when the file is still
     * byte for byte the old 192 MB seed. True when it wrote the file. Any other file with an old budget is
     * upgradeStreamingMemory's.
     */
    static boolean seedLimitAdjuster(File root, int megabytes) throws IOException {
        File file = child(root, LIMITS_FILE);
        if (file.exists()) {
            if (!OLD_LIMITS_DEFAULT.equals(readText(file)))
                return false;
        }
        writeBytes(file, limitsText(megabytes));
        return true;
    }

    /**
     * The file whose StreamingMemory the game uses. limits.cpp reads limit_adjuster.ini and then
     * modloader/limit_adjuster.ini, and the last line read wins: the modloader one when it has the key.
     */
    static File effectiveLimitsFile(File root) {
        File modloader = resolve(root, "modloader/" + LIMITS_FILE);
        if (modloader.isFile() && readStreamingIn(modloader) > 0)
            return modloader;
        return child(root, LIMITS_FILE);
    }

    /**
     * Raises an old budget (STREAMING_OLD_MAX or less) to deviceMb in the file the game reads, keeping its
     * other lines, comments and line ends. Fix 3 only replaced a file that was byte for byte its seed, and
     * the launcher's spinner showed the file's own 192, so PLAY wrote nothing and the phone kept 192 MB.
     * A value the player picked in the launcher (userChoseMb, -1 for none) is theirs and stays.
     * Returns the old value when it wrote, else -1.
     */
    static int upgradeStreamingMemory(File root, int deviceMb, int userChoseMb) throws IOException {
        return upgradeStreamingMemory(root, deviceMb, userChoseMb, -1);
    }

    /**
     * The budgets earlier launchers wrote on their own (defaultStreamingMemory's tiers before 512 MB existed): with
     * no record of what this launcher wrote, a file at one of these was the launcher's choice, not the player's.
     */
    static final int[] LAUNCHER_TIERS = {320, 384};

    /**
     * True when PLAY should raise current to deviceMb: it is smaller, the player did not pick it (userChoseMb), and
     * the launcher wrote it: an old budget (192 MB or less), the value this launcher wrote last (launcherWroteMb, -1
     * for no record), or with no record one of LAUNCHER_TIERS. So a 320 MB written when the phone (or the emulator,
     * MuMu at 320 MB in port baru 4.log) had less memory, or by a launcher without 512, follows the device; a
     * value the player picked or typed stays. Never lowers a budget.
     */
    static boolean followsDevice(int current, int deviceMb, int userChoseMb, int launcherWroteMb) {
        if (current <= 0 || deviceMb <= current || current == userChoseMb)
            return false;
        if (current <= STREAMING_OLD_MAX || current == launcherWroteMb)
            return true;
        if (launcherWroteMb > 0)
            return false;
        for (int tier : LAUNCHER_TIERS)
            if (current == tier)
                return true;
        return false;
    }

    /**
     * v1.0.2 (v49): true when PLAY should lower current to a low-RAM tier's deviceMb (STREAMING_LOW_TIER_MAX or less:
     * Android Go or a 4 GB phone): it is larger, the player did not pick it (userChoseMb), and the launcher wrote it
     * (launcherWroteMb, or with no record one of LAUNCHER_TIERS). A value the player picked or typed stays, and no
     * phone with more memory is ever lowered.
     */
    static boolean lowersToDevice(int current, int deviceMb, int userChoseMb, int launcherWroteMb) {
        if (current <= 0 || deviceMb <= 0 || deviceMb > STREAMING_LOW_TIER_MAX || current <= deviceMb
                || current == userChoseMb)
            return false;
        if (current == launcherWroteMb)
            return true;
        if (launcherWroteMb > 0)
            return false;
        for (int tier : LAUNCHER_TIERS)
            if (current == tier)
                return true;
        return false;
    }

    /** v1.0.2 (v49): the launcher's budget follows this phone's tier, up (followsDevice) or down (lowersToDevice). */
    static boolean launcherBudgetMoves(int current, int deviceMb, int userChoseMb, int launcherWroteMb) {
        return followsDevice(current, deviceMb, userChoseMb, launcherWroteMb)
                || lowersToDevice(current, deviceMb, userChoseMb, launcherWroteMb);
    }

    /**
     * Raises a budget that followsDevice to deviceMb, as upgradeStreamingMemory(root, deviceMb, userChoseMb).
     * v1.0.2 (v49): or lowers one that lowersToDevice (Android Go, 4 GB).
     */
    static int upgradeStreamingMemory(File root, int deviceMb, int userChoseMb, int launcherWroteMb)
            throws IOException {
        File file = effectiveLimitsFile(root);
        int current = readStreamingIn(file);
        if (!launcherBudgetMoves(current, deviceMb, userChoseMb, launcherWroteMb))
            return -1;
        writeStreamingIn(file, deviceMb);
        return current;
    }

    private static void writeBytes(File file, String text) throws IOException {
        OutputStream out = new FileOutputStream(file);
        try {
            out.write(text.getBytes("ISO-8859-1"));
        } finally {
            out.close();
        }
    }

    /** The key as limits.cpp reads it: no spaces, tabs, '_' or '-', lower case. */
    private static String limitsKey(String key) {
        StringBuilder out = new StringBuilder();
        for (int i = 0; i < key.length(); i++) {
            char c = key.charAt(i);
            if (c != ' ' && c != '\t' && c != '_' && c != '-')
                out.append(Character.toLowerCase(c));
        }
        return out.toString();
    }

    private static boolean isStreamingKey(String line) {
        String text = line;
        int comment = indexOfComment(text);
        if (comment >= 0)
            text = text.substring(0, comment);
        int equals = text.indexOf('=');
        if (equals < 0)
            return false;
        String key = limitsKey(text.substring(0, equals));
        return key.equals("streamingmemory") || key.equals("streamingmemorymb") || key.equals("memory");
    }

    private static int indexOfComment(String text) {
        int a = text.indexOf(';'), b = text.indexOf('#');
        if (a < 0)
            return b;
        if (b < 0)
            return a;
        return Math.min(a, b);
    }

    /** StreamingMemory in MB as the game will read it (effectiveLimitsFile), or -1 if none or no file. */
    static int readStreamingMemory(File root) {
        return readStreamingIn(effectiveLimitsFile(root));
    }

    /** A UTF-8 byte-order mark, as ISO-8859-1 reads it: limits.cpp skips it, so the key after it counts. */
    private static final String BOM = "ï»¿";

    /** StreamingMemory in MB in this file (the last such line wins), or -1 if none or no file. */
    private static int readStreamingIn(File file) {
        if (!file.isFile())
            return -1;
        String text;
        try {
            text = readText(file);
        } catch (IOException e) {
            return -1;
        }
        if (text.startsWith(BOM))
            text = text.substring(BOM.length());
        int found = -1;
        for (String line : text.split("\r?\n|\r", -1)) {
            if (!isStreamingKey(line))
                continue;
            String value = line;
            int comment = indexOfComment(value);
            if (comment >= 0)
                value = value.substring(0, comment);
            value = value.substring(value.indexOf('=') + 1).trim();
            try {
                int mb = Integer.parseInt(value);
                found = Math.max(STREAMING_MIN, Math.min(STREAMING_MAX, mb));
            } catch (NumberFormatException ignored) {
                // limits.cpp ignores it too
            }
        }
        return found;
    }

    /**
     * Sets StreamingMemory in limit_adjuster.ini: the first such line takes the value, later ones go,
     * every other line (pools, comments) and the file's line ends stay. A file without one gets it added.
     */
    static void writeStreamingMemory(File root, int megabytes) throws IOException {
        writeStreamingIn(effectiveLimitsFile(root), megabytes);
    }

    private static void writeStreamingIn(File file, int megabytes) throws IOException {
        int mb = Math.max(STREAMING_MIN, Math.min(STREAMING_MAX, megabytes));
        if (!file.isFile()) {
            writeBytes(file, limitsText(mb));
            return;
        }
        String text = readText(file);
        String bom = "";
        if (text.startsWith(BOM)) {
            bom = BOM;
            text = text.substring(BOM.length());
        }
        String end = text.contains("\r\n") ? "\r\n" : (text.contains("\n") ? "\n" : "\r\n");
        String[] lines = text.split("\r?\n|\r", -1);
        StringBuilder out = new StringBuilder();
        boolean written = false;
        int count = lines.length;
        if (count > 0 && lines[count - 1].isEmpty())
            count--;  // the file's last line end
        for (int i = 0; i < count; i++) {
            String line = lines[i];
            if (isStreamingKey(line)) {
                if (written)
                    continue;
                int equals = line.indexOf('=');
                int comment = indexOfComment(line);
                String trailer = comment > equals ? "  " + line.substring(comment).trim() : "";
                line = line.substring(0, equals + 1).replaceAll("\\s+$", "") + " " + mb + trailer;
                written = true;
            }
            out.append(line).append(end);
        }
        if (!written)
            out.append("StreamingMemory = ").append(mb).append(end);
        writeBytes(file, bom + out.toString());
    }

    /** Top-level Lua entry points only. Match the native index and the active profile. */
    static java.util.List<File> moonEntries(File root) {
        java.util.List<File> out = new java.util.ArrayList<File>();
        addLuaFiles(child(root, "moonloader"), null, "", out);
        File mods = child(root, "modloader");
        File[] packs = mods.listFiles();
        if (packs == null) return out;
        ModSettings settings = ModSettings.read(modIni(root));
        java.util.Arrays.sort(packs, (a, b) -> a.getName().compareToIgnoreCase(b.getName()));
        for (File pack : packs) {
            if (pack.getName().startsWith(".") || !pack.isDirectory() || !settings.enabled(pack.getName())) continue;
            addLuaFiles(pack, settings, "", out);
            File moon = child(pack, "moonloader");
            addLuaFiles(moon, settings, moon.getName() + "/", out);
        }
        return out;
    }

    private static void addLuaFiles(File folder, ModSettings settings, String prefix, java.util.List<File> out) {
        String[] names = folder.list();
        if (names == null) return;
        java.util.Arrays.sort(names);
        for (String name : names) {
            if (name.length() <= 4 || !name.toLowerCase(java.util.Locale.ROOT).endsWith(".lua")) continue;
            if (settings != null && (name.startsWith(".") || settings.fileIgnored(prefix + name))) continue;
            File file = new File(folder, name);
            if (file.isFile()) out.add(file);
        }
    }

    static int moonScripts(File root) {
        return moonEntries(root).size();
    }

    /** CLEO scripts under root/folder, by the rules of cleo.cpp's ScanFolder. */
    static int countScripts(File root, String folder) {
        return countScripts(child(root, folder), 0);
    }

    private static int countScripts(File folder, int depth) {
        File[] entries = folder.listFiles();
        if (depth > 8 || entries == null)
            return 0;
        int count = 0;
        for (File entry : entries) {
            String name = entry.getName();
            if (entry.isDirectory()) {
                if (!name.equals(".staging") && !name.equals(".installed") && !name.equals("mods-removed"))
                    count += countScripts(entry, depth + 1);
            } else if (endsWith(name, ".cs", ".cs3", ".cs4", ".csa", ".csi")) {
                count++;
            }
        }
        return count;
    }

    /**
     * {enabled, total} CLEO scripts under modloader/: cleo.cpp loads a pack's scripts only when
     * modloader.ini leaves the pack on (a file in modloader/ itself counts as a pack by its name).
     */
    static int[] modScripts(File root) {
        ModSettings settings = ModSettings.read(modIni(root));
        int[] count = new int[2];
        File[] entries = child(root, "modloader").listFiles();
        if (entries == null)
            return count;
        for (File entry : entries) {
            String name = entry.getName();
            if (name.startsWith("."))
                continue;
            int scripts;
            if (entry.isDirectory()) {
                scripts = countScripts(entry, 1);
            } else {
                scripts = endsWith(name, ".cs", ".cs3", ".cs4", ".csa", ".csi") ? 1 : 0;
                int dot = name.lastIndexOf('.');
                if (dot >= 0)
                    name = name.substring(0, dot);
            }
            count[1] += scripts;
            if (settings.enabled(name))
                count[0] += scripts;
        }
        return count;
    }

    /** {enabled, total} packs: modloader/'s sub folders against modloader.ini. */
    static int[] modPacks(File root) {
        ModSettings settings = ModSettings.read(modIni(root));
        int enabled = 0;
        List<String> packs = packNames(root);
        for (String name : packs) {
            if (settings.enabled(name))
                enabled++;
        }
        return new int[]{enabled, packs.size()};
    }

    /** modloader/'s sub folders by name, without PC modloader's own (.data, .profiles). */
    static List<String> packNames(File root) {
        List<String> names = new ArrayList<String>();
        File[] entries = child(root, "modloader").listFiles();
        if (entries != null) {
            for (File entry : entries) {
                if (entry.isDirectory() && !entry.getName().startsWith("."))
                    names.add(entry.getName());
            }
        }
        Collections.sort(names, String.CASE_INSENSITIVE_ORDER);
        return names;
    }

    static boolean isModEnabled(File root, String pack) {
        return ModSettings.read(modIni(root)).enabled(pack);
    }

    private static File modIni(File root) {
        return child(child(root, "modloader"), "modloader.ini");
    }

    /**
     * Switches one pack in modloader.ini and leaves every other pack as it was. The change is made
     * in the active profile's IgnoreMods; an entry elsewhere that would defeat it (IgnoreAllMods,
     * ExcludeAllMods, priority 0) is adjusted too. Every other line is kept.
     */
    static void setModEnabled(File root, String pack, boolean on) throws IOException {
        File ini = modIni(root);
        String contents = ini.isFile() ? readText(ini) : "";
        ModSettings settings = ModSettings.parse(contents);

        Set<String> wanted = new HashSet<String>();
        Set<String> unwanted = new LinkedHashSet<String>();
        for (String name : packNames(root)) {
            boolean enable = name.equalsIgnoreCase(pack) ? on : settings.enabled(name);
            (enable ? wanted : unwanted).add(lower(name));
        }

        String end = contents.contains("\r\n") || contents.isEmpty() ? "\r\n" : "\n";
        List<String> lines = new ArrayList<String>(Arrays.asList(contents.split("\r?\n", -1)));
        while (!lines.isEmpty() && lines.get(lines.size() - 1).isEmpty())
            lines.remove(lines.size() - 1);
        String prefix = "profiles." + settings.profile + ".";

        // drop what keeps a wanted pack off
        String section = "";
        for (int i = 0; i < lines.size(); i++) {
            String text = lines.get(i).trim();
            if (text.startsWith("[")) {
                section = sectionName(text);
                continue;
            }
            if (text.isEmpty() || text.startsWith(";") || text.startsWith("#"))
                continue;
            String part = section.startsWith(prefix) ? section.substring(prefix.length()) : section;
            int equals = text.indexOf('=');
            String key = lower((equals < 0 ? text : text.substring(0, equals)).trim());
            boolean drop = false;
            if (part.equals("ignoremods"))
                drop = matchesAny(key, wanted);
            else if (part.equals("priority"))
                drop = wanted.contains(key) && settings.priorityOf(key) <= 0;
            else if (section.equals(prefix + "config") && !wanted.isEmpty() && settings.ignoreAll
                    && (key.equals("ignoreallmods") || key.equals("ignoreallfiles")))
                lines.set(i, text.substring(0, equals < 0 ? text.length() : equals).trim() + " = false");
            if (drop)
                lines.remove(i--);
        }

        ModSettings left = ModSettings.parse(join(lines, end));
        for (String name : packNames(root)) {
            String key = lower(name);
            if (unwanted.contains(key) && !matches(left.ignoreMods, key))
                addToSection(lines, settings.profileName, "IgnoreMods", key);
            else if (wanted.contains(key) && left.excludeAll && !matches(left.includeMods, key))
                addToSection(lines, settings.profileName, "IncludeMods", key);
        }

        File folder = ini.getParentFile();
        if (!folder.isDirectory() && !folder.mkdirs())
            throw new IOException("cannot create " + folder);
        File temporary = new File(folder, ini.getName() + ".tmp");
        OutputStream out = new FileOutputStream(temporary);
        try {
            out.write(join(lines, end).getBytes("ISO-8859-1"));
        } finally {
            out.close();
        }
        if (!temporary.renameTo(ini) && !(ini.delete() && temporary.renameTo(ini)))
            throw new IOException("cannot replace " + ini);
    }

    private static boolean matchesAny(String pattern, Set<String> names) {
        for (String name : names) {
            if (glob(pattern, name))
                return true;
        }
        return false;
    }

    private static boolean matches(List<String> patterns, String name) {
        for (String pattern : patterns) {
            if (glob(pattern, name))
                return true;
        }
        return false;
    }

    /** '*' is any run of characters, '?' is one. Both lowercase. */
    private static boolean glob(String pattern, String text) {
        StringBuilder regex = new StringBuilder();
        for (int i = 0; i < pattern.length(); i++) {
            char c = pattern.charAt(i);
            if (c == '*')
                regex.append(".*");
            else if (c == '?')
                regex.append('.');
            else
                regex.append(Pattern.quote(String.valueOf(c)));
        }
        return text.matches(regex.toString());
    }

    private static String sectionName(String text) {
        int close = text.indexOf(']');
        return lower(text.substring(1, close < 0 ? text.length() : close).trim());
    }

    private static String join(List<String> lines, String end) {
        StringBuilder out = new StringBuilder();
        for (String line : lines)
            out.append(line).append(end);
        return out.toString();
    }

    /** After the last entry of [Profiles.profile.name], which is added at the end if missing. */
    private static void addToSection(List<String> lines, String profile, String name, String entry) {
        String wanted = lower("profiles." + profile + "." + name);
        int at = -1;
        boolean inside = false;
        for (int i = 0; i < lines.size(); i++) {
            String text = lines.get(i).trim();
            if (text.startsWith("[")) {
                inside = sectionName(text).equals(wanted);
                if (inside)
                    at = i + 1;
            } else if (inside && !text.isEmpty()) {
                at = i + 1;
            }
        }
        if (at < 0) {
            if (!lines.isEmpty())
                lines.add("");
            lines.add("[Profiles." + profile + "." + name + "]");
            at = lines.size();
        }
        lines.add(at, entry);
    }

    private static String readText(File file) throws IOException {
        InputStream in = new FileInputStream(file);
        try {
            ByteArrayOutputStream bytes = new ByteArrayOutputStream();
            byte[] buffer = new byte[8192];
            int count;
            while ((count = in.read(buffer)) > 0)
                bytes.write(buffer, 0, count);
            return bytes.toString("ISO-8859-1");
        } finally {
            in.close();
        }
    }

    /**
     * What modloader.ini says, by the rules of mod_formats.h's ParseModloaderIni. v1.1.0 (55) P07: package-visible
     * (ModProfiles, ModConflicts), IgnoreFiles read as the engine does, and parse(contents, profile) reads another
     * profile than [Folder.Config]'s (the conflict view of a profile not active yet).
     */
    static final class ModSettings {
        String profileName = "Default";
        String profile = "default";
        boolean ignoreAll;
        boolean excludeAll;
        final Map<String, Integer> priority = new HashMap<String, Integer>();
        final List<String> ignoreMods = new ArrayList<String>();
        final List<String> includeMods = new ArrayList<String>();
        final List<String> ignoreFiles = new ArrayList<String>();  // lowercase, forward slashes

        static ModSettings read(File ini) {
            try {
                return parse(ini.isFile() ? readText(ini) : "");
            } catch (IOException e) {
                // unreadable: show every pack as enabled
                return new ModSettings();
            }
        }

        static ModSettings parse(String contents) {
            return parse(contents, null);
        }

        /** profile: null for [Folder.Config]'s, else that profile's sections (any case) */
        static ModSettings parse(String contents, String profile) {
            ModSettings settings = new ModSettings();
            String[] lines = contents.split("\r?\n");
            String section = "";
            for (String line : lines) {
                String text = line.trim();
                if (text.startsWith("[")) {
                    section = sectionName(text);
                    continue;
                }
                int equals = text.indexOf('=');
                if (section.equals("folder.config") && equals >= 0
                        && lower(text.substring(0, equals).trim()).equals("profile")
                        && !text.substring(equals + 1).trim().isEmpty()) {
                    settings.profileName = text.substring(equals + 1).trim();
                    settings.profile = lower(settings.profileName);
                }
            }

            if (profile != null && !profile.trim().isEmpty()) {
                settings.profileName = profile.trim();
                settings.profile = lower(settings.profileName);
            }
            String prefix = "profiles." + settings.profile + ".";
            section = "";
            for (String line : lines) {
                String text = line.trim();
                if (text.isEmpty() || text.startsWith(";") || text.startsWith("#"))
                    continue;
                if (text.startsWith("[")) {
                    section = sectionName(text);
                    continue;
                }
                int comment = text.indexOf(';');
                if (comment > 0 && text.charAt(comment - 1) <= ' ')
                    text = text.substring(0, comment).trim();
                String part;
                if (section.startsWith(prefix))
                    part = section.substring(prefix.length());
                else if (section.equals("priority") || section.equals("ignoremods"))
                    part = section;
                else
                    continue;
                int equals = text.indexOf('=');
                String key = lower((equals < 0 ? text : text.substring(0, equals)).trim());
                String value = equals < 0 ? "" : text.substring(equals + 1).trim();
                if (key.isEmpty())
                    continue;
                if (part.equals("config")) {
                    if (key.equals("ignoreallmods") || key.equals("ignoreallfiles"))
                        settings.ignoreAll = truthy(value);
                    else if (key.equals("excludeallmods"))
                        settings.excludeAll = truthy(value);
                } else if (part.equals("priority") && equals >= 0) {
                    settings.priority.put(key, leadingInt(value));
                } else if (part.equals("ignoremods") && (equals < 0 || truthy(value))) {
                    settings.ignoreMods.add(key);
                } else if (part.equals("includemods") && (equals < 0 || truthy(value))) {
                    settings.includeMods.add(key);
                } else if (part.equals("ignorefiles")) {
                    settings.ignoreFiles.add(lower(text).replace('\\', '/'));
                }
            }
            return settings;
        }

        /** strtol's reading: the digits the value starts with, 0 without any. */
        private static int leadingInt(String value) {
            Matcher number = Pattern.compile("^[+-]?\\d{1,9}").matcher(value);
            return number.find() ? Integer.parseInt(number.group()) : 0;
        }

        private static boolean truthy(String value) {
            String text = lower(value.trim());
            return !text.isEmpty() && !text.equals("0") && !text.equals("false")
                    && !text.equals("no") && !text.equals("off");
        }

        int priorityOf(String mod) {
            Integer value = priority.get(lower(mod));
            return value != null ? value : 50;
        }

        boolean enabled(String mod) {
            String name = lower(mod);
            if (ignoreAll || priorityOf(name) <= 0 || matches(ignoreMods, name))
                return false;
            return !excludeAll || matches(includeMods, name);
        }

        /** Settings::FileIgnored: inMod is the file's path inside its mod folder */
        boolean fileIgnored(String inMod) {
            String path = lower(inMod).replace('\\', '/');
            int slash = path.lastIndexOf('/');
            String base = slash < 0 ? path : path.substring(slash + 1);
            for (String pattern : ignoreFiles)
                if (glob(pattern, pattern.indexOf('/') < 0 ? base : path))
                    return true;
            return false;
        }
    }

    /**
     * Writes the CLEO drawer's shortcuts if the game folder has none. The player's file is kept, but for
     * the default rows a newer launcher renamed (ModControls.RENAMED_ROWS), matched as whole lines, and (v1.0.1) the
     * skin screen's row added once under the two skin rows (ModControls.withSkinSelector).
     */
    static void seedControls(File root) throws IOException {
        File file = child(root, ModControls.FILE);
        if (file.exists()) {
            if (file.isFile() && file.length() < 256 * 1024)
                renameControlRows(file);
            return;
        }
        OutputStream out = new FileOutputStream(file);
        try {
            out.write(ModControls.defaultText().getBytes("UTF-8"));
        } finally {
            out.close();
        }
    }

    /** True when it rewrote the file: renamed default rows, or v1.0.1's skin screen row added. */
    static boolean renameControlRows(File file) throws IOException {
        InputStream in = new FileInputStream(file);
        String text;
        try {
            ByteArrayOutputStream bytes = new ByteArrayOutputStream();
            byte[] buffer = new byte[4096];
            int count;
            while ((count = in.read(buffer)) > 0)
                bytes.write(buffer, 0, count);
            text = bytes.toString("UTF-8");
        } finally {
            in.close();
        }
        String changed = text;
        for (String[] row : ModControls.RENAMED_ROWS)
            changed = changed.replaceAll("(?m)^" + Pattern.quote(row[0]) + "(?=\\r?$)",
                    Matcher.quoteReplacement(row[1]));
        changed = ModControls.withSkinSelector(changed);
        if (changed.equals(text))
            return false;
        OutputStream out = new FileOutputStream(file);
        try {
            out.write(changed.getBytes("UTF-8"));
        } finally {
            out.close();
        }
        return true;
    }

    /** The shortcuts of the game folder's file, or the built-in ones if it cannot be read. */
    static ModControls.Config controls(File root) {
        File file = child(root, ModControls.FILE);
        if (file.isFile() && file.length() < 256 * 1024) {
            try {
                InputStream in = new FileInputStream(file);
                try {
                    ByteArrayOutputStream bytes = new ByteArrayOutputStream();
                    byte[] buffer = new byte[4096];
                    int count;
                    while ((count = in.read(buffer)) > 0)
                        bytes.write(buffer, 0, count);
                    return ModControls.parse(bytes.toString("UTF-8"));
                } finally {
                    in.close();
                }
            } catch (IOException e) {
                // the built-in ones below
            }
        }
        return ModControls.parse(ModControls.defaultText());
    }

    /** The launcher's line about controls_cleo.ini. */
    static String controlsStatus(File root) {
        if (!child(root, ModControls.FILE).isFile())
            return ModControls.FILE + ": written on PLAY";
        ModControls.Config config = controls(root);
        String status = ModControls.FILE + ": " + config.count() + " shortcuts in "
                + config.groups.size() + " groups";
        if (!config.errors.isEmpty())
            status += ", " + config.errors.size() + " bad lines (" + config.errors.get(0) + ")";
        return status;
    }

    static boolean hasDyomScript(File root) {
        return resolve(root, "user/MPACK/MPACK5/scr.scm").isFile();
    }

    /** DYOM's audio folders: the sub folders of user/SD. */
    static int dyomAudioFolders(File root) {
        File[] entries = resolve(root, "user/SD").listFiles();
        int count = 0;
        if (entries != null) {
            for (File entry : entries) {
                if (entry.isDirectory())
                    count++;
            }
        }
        return count;
    }

    /** imfx's data: the .png and .dat files under imfx/. */
    static int imfxAssets(File root) {
        return countAssets(child(root, "imfx"), 0);
    }

    private static int countAssets(File folder, int depth) {
        File[] entries = folder.listFiles();
        if (depth > 3 || entries == null)
            return 0;
        int count = 0;
        for (File entry : entries) {
            if (entry.isDirectory())
                count += countAssets(entry, depth + 1);
            else if (endsWith(entry.getName(), ".png", ".dat"))
                count++;
        }
        return count;
    }

    /** The launcher's status lines. */
    static String summary(File root) {
        int[] packs = modPacks(root);
        int[] scripts = modScripts(root);
        int imfx = imfxAssets(root);
        return "CLEO scripts: " + countScripts(root, "CLEO") + " in CLEO/, "
                + scripts[0] + " of " + scripts[1] + " in modloader/ (enabled packs)"
                + "\nModLoader packs: " + packs[0] + "/" + packs[1] + " enabled in modloader.ini"
                + "\nDYOM: " + (hasDyomScript(root) ? "scr.scm found" : "no user/MPACK/MPACK5/scr.scm")
                + ", " + dyomAudioFolders(root) + " audio folders in user/SD"
                + "\nimfx: " + (imfx > 0 ? imfx + " asset files" : "not found");
    }

    private static boolean endsWith(String name, String... extensions) {
        String lower = lower(name);
        for (String extension : extensions) {
            if (lower.endsWith(extension))
                return true;
        }
        return false;
    }

    private static String lower(String text) {
        return text.toLowerCase(Locale.US);
    }
}
