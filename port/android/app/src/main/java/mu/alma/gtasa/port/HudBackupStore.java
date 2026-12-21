package mu.alma.gtasa.port;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.Map;
import java.util.TreeMap;

/**
 * v1.0.3: the HUD's layout kept outside the app, in the game's data folder: {@code <gameDir>/user/hud_layout.ini}
 * (default /storage/emulated/0/gtaind/user/hud_layout.ini). SharedPreferences go with the app (an uninstall, a clean
 * update, a new phone); the data folder stays, so the layout comes back from it.
 *
 * What it keeps: every pad layout ({@code layout.gta_mobile.v2.*}, {@code layout.classic_ps}), where the CHEAT and
 * CLEO menus and the keyboard panel were dragged, the floating shortcuts and Ukuran Peta. No Android classes: the
 * prefs are handed in as a map of strings (GameActivity / GateActivity / HudEditorActivity do that), so the host tests
 * run it as it is.
 *
 * The file is "key=value" lines under a [hud_layout] header; a value's backslash, line break and '=' are escaped.
 * It is written to a temporary file and renamed over the old one, so a full or read-only storage leaves the last good
 * copy as it was (write() then returns false and nothing else happens).
 */
final class HudBackupStore {

    static final String FILE_NAME = "hud_layout.ini";
    static final String KEY_FLOATING = "floating_shortcuts";
    static final String KEY_RADAR_SCALE = "radar_scale";
    static final String HEADER = "[hud_layout]";
    /**
     * v1.1.0 (56) P08: the file's schema. 1: v1.0.3..v55 (no schema line). 2: a "schema=2" line, the contextual
     * buttons' places (layout.native.v1.*), and lines this version does not know kept as they are (a newer
     * launcher's, read by a downgrade, are not lost by its next save). Never read into the prefs: schema, unknown keys.
     */
    static final int SCHEMA = 2;
    static final String KEY_SCHEMA = "schema";
    /** The v1 file as it was, kept once before the first v2 write over it. */
    static final String V1_BACKUP = "hud_layout.v1.bak";
    private static final int MAX_BYTES = 1 << 20;

    private HudBackupStore() {
    }

    /** {@code <gameDir>/user/hud_layout.ini} */
    static File fileIn(File gameDir) {
        return new File(new File(gameDir, "user"), FILE_NAME);
    }

    /** A prefs key the backup keeps. */
    static boolean kept(String key) {
        if (key == null)
            return false;
        return key.startsWith("layout.gta_mobile.v2.") || key.equals("layout.classic_ps") || key.startsWith("layout.classic_ps.v2.") || key.equals("layout.lowrider.v1")
                || key.startsWith(NativeControls.KEY_PREFIX)  // v1.1.0 (56) P08: contextual buttons' places
                || key.equals(LauncherSettings.KEY_PLACE_CHEAT) || key.equals(LauncherSettings.KEY_PLACE_CLEO)
                || key.equals(LauncherSettings.KEY_PLACE_KEYBOARD) || key.equals(KEY_FLOATING)
                || key.equals(KEY_RADAR_SCALE);
    }

    /** A pad layout's key: what the HUD editor's Reset takes away (not the shortcuts, the panels or the radar). */
    static boolean padLayout(String key) {
        return key != null && (key.startsWith("layout.gta_mobile.v2.") || key.equals("layout.classic_ps") || key.startsWith("layout.classic_ps.v2.") || key.equals("layout.lowrider.v1")
                || key.startsWith(NativeControls.KEY_PREFIX));
    }

    /** The kept keys of all (prefs as strings), sorted. */
    static Map<String, String> pick(Map<String, ?> all) {
        Map<String, String> out = new TreeMap<String, String>();
        if (all == null)
            return out;
        for (Map.Entry<String, ?> e : all.entrySet()) {
            if (kept(e.getKey()) && e.getValue() != null)
                out.put(e.getKey(), String.valueOf(e.getValue()));
        }
        return out;
    }

    /** The prefs hold a layout of their own (a pad layout, a panel place or a shortcut): nothing to restore over. */
    static boolean hasLayout(Map<String, ?> all) {
        if (all == null)
            return false;
        for (String key : all.keySet()) {
            if (kept(key) && !KEY_RADAR_SCALE.equals(key))
                return true;
        }
        return false;
    }

    static String escape(String value) {
        StringBuilder out = new StringBuilder(value.length() + 8);
        for (int i = 0; i < value.length(); i++) {
            char c = value.charAt(i);
            switch (c) {
                case '\\': out.append("\\\\"); break;
                case '\n': out.append("\\n"); break;
                case '\r': out.append("\\r"); break;
                case '=': out.append("\\e"); break;
                default: out.append(c);
            }
        }
        return out.toString();
    }

    static String unescape(String value) {
        StringBuilder out = new StringBuilder(value.length());
        for (int i = 0; i < value.length(); i++) {
            char c = value.charAt(i);
            if (c != '\\' || i + 1 >= value.length()) {
                out.append(c);
                continue;
            }
            char next = value.charAt(++i);
            switch (next) {
                case 'n': out.append('\n'); break;
                case 'r': out.append('\r'); break;
                case 'e': out.append('='); break;
                default: out.append(next);
            }
        }
        return out.toString();
    }

    static String format(Map<String, String> values) {
        return format(values, null);
    }

    /** v1.1.0 (56) P08: schema 2, and others (unknown keys, values as escaped in their file) kept after the values. */
    static String format(Map<String, String> values, Map<String, String> others) {
        StringBuilder out = new StringBuilder();
        out.append("; GTA Extreme Indonesia: HUD layout backup (restored after a reinstall)\n").append(HEADER).append('\n');
        out.append(KEY_SCHEMA).append('=').append(SCHEMA).append('\n');
        for (Map.Entry<String, String> e : new TreeMap<String, String>(values).entrySet()) {
            if (!kept(e.getKey()))
                continue;
            out.append(e.getKey()).append('=').append(escape(e.getValue())).append('\n');
        }
        if (others != null)
            for (Map.Entry<String, String> e : new TreeMap<String, String>(others).entrySet()) {
                if (kept(e.getKey()) || KEY_SCHEMA.equals(e.getKey()) || !plainKey(e.getKey()))
                    continue;
                out.append(e.getKey()).append('=').append(e.getValue()).append('\n');
            }
        return out.toString();
    }

    private static boolean plainKey(String key) {
        if (key.isEmpty() || key.length() > 128)
            return false;
        for (int i = 0; i < key.length(); i++) {
            char c = key.charAt(i);
            if (c < 0x21 || c > 0x7e || c == '=' || c == ';' || c == '#' || c == '[')
                return false;
        }
        return true;
    }

    /** The file's schema: its schema line, else 1 (v55 and before). */
    static int schemaOf(String text) {
        String v = raw(text).get(KEY_SCHEMA);
        if (v == null)
            return 1;
        try {
            return Math.max(1, Integer.parseInt(v.trim()));
        } catch (NumberFormatException e) {
            return 1;
        }
    }

    /** Every key=value line as written (values still escaped), kept or not. */
    static Map<String, String> raw(String text) {
        Map<String, String> out = new TreeMap<String, String>();
        if (text == null)
            return out;
        for (String line : text.split("\n")) {
            if (line.endsWith("\r"))
                line = line.substring(0, line.length() - 1);
            if (line.isEmpty() || line.charAt(0) == ';' || line.charAt(0) == '#' || line.charAt(0) == '[')
                continue;
            int eq = line.indexOf('=');
            if (eq > 0)
                out.put(line.substring(0, eq).trim(), line.substring(eq + 1));
        }
        return out;
    }

    /** The unknown lines of a file (neither kept nor the schema), as written. */
    static Map<String, String> others(String text) {
        Map<String, String> out = new TreeMap<String, String>();
        for (Map.Entry<String, String> e : raw(text).entrySet())
            if (!kept(e.getKey()) && !KEY_SCHEMA.equals(e.getKey()) && plainKey(e.getKey()))
                out.put(e.getKey(), e.getValue());
        return out;
    }

    private static String text(File file) {
        if (file == null || !file.isFile() || file.length() > MAX_BYTES)
            return null;
        InputStream in = null;
        try {
            in = new FileInputStream(file);
            ByteArrayOutputStream all = new ByteArrayOutputStream();
            byte[] buffer = new byte[8192];
            int n;
            while ((n = in.read(buffer)) > 0 && all.size() <= MAX_BYTES)
                all.write(buffer, 0, n);
            return new String(all.toByteArray(), StandardCharsets.UTF_8);
        } catch (IOException e) {
            return null;
        } finally {
            if (in != null) {
                try {
                    in.close();
                } catch (IOException ignored) {
                }
            }
        }
    }

    /** What a migration did (for the log and the tests). */
    enum Migration { NONE, MIGRATED, CURRENT, FAILED }

    /**
     * v1.1.0 (56) P08: a schema 1 file to schema 2, once: the v1 file is first copied whole to hud_layout.v1.bak
     * (atomically, never over an existing one), then rewritten with the same values and its unknown lines. Every
     * place, size, panel, shortcut and the radar's size read back the same. A file already at schema 2 or later, a
     * missing or unreadable one: nothing written. A failure leaves the v1 file as it was.
     */
    static Migration migrate(File file) {
        String text = text(file);
        if (text == null)
            return Migration.NONE;
        if (schemaOf(text) >= SCHEMA)
            return Migration.CURRENT;
        File folder = file.getParentFile();
        File backup = new File(folder, V1_BACKUP);
        if (!backup.exists() && !atomicWrite(backup, text.getBytes(StandardCharsets.UTF_8)))
            return Migration.FAILED;
        byte[] bytes = format(parse(text), others(text)).getBytes(StandardCharsets.UTF_8);
        if (bytes.length > MAX_BYTES || !atomicWrite(file, bytes))
            return Migration.FAILED;
        return Migration.MIGRATED;
    }

    static Map<String, String> parse(String text) {
        Map<String, String> out = new TreeMap<String, String>();
        if (text == null)
            return out;
        for (String raw : text.split("\n")) {
            String line = raw.endsWith("\r") ? raw.substring(0, raw.length() - 1) : raw;
            if (line.isEmpty() || line.charAt(0) == ';' || line.charAt(0) == '#' || line.charAt(0) == '[')
                continue;
            int eq = line.indexOf('=');
            if (eq <= 0)
                continue;
            String key = line.substring(0, eq).trim();
            if (kept(key))
                out.put(key, unescape(line.substring(eq + 1)));
        }
        return out;
    }

    /** The backup's values, or an empty map without a readable one (missing, unreadable, past MAX_BYTES). */
    static Map<String, String> read(File file) {
        String text = text(file);
        return text == null ? new TreeMap<String, String>() : parse(text);
    }

    /**
     * Writes values (temporary file, then a rename); false when the folder or the file cannot be written. v1.1.0
     * (55): false too, with nothing written and the old file whole, when the text is past MAX_BYTES (read() would
     * refuse it): no backup is ever cut short.
     */
    static boolean write(File file, Map<String, String> values) {
        if (file == null)
            return false;
        // v1.1.0 (56) P08: schema 2; the unknown lines of the file it replaces stay
        byte[] bytes = format(values, others(text(file))).getBytes(StandardCharsets.UTF_8);
        if (bytes.length > MAX_BYTES)
            return false;
        return atomicWrite(file, bytes);
    }

    /** bytes into file through file.tmp and a rename: the old file whole on any failure. */
    private static boolean atomicWrite(File file, byte[] bytes) {
        File folder = file.getParentFile();
        if (folder != null && !folder.isDirectory() && !folder.mkdirs())
            return false;
        File temporary = new File(folder, file.getName() + ".tmp");
        FileOutputStream out = null;
        boolean ok = false;
        try {
            out = new FileOutputStream(temporary);
            out.write(bytes);
            out.flush();
            try {
                out.getFD().sync();
            } catch (IOException ignored) {
                // some storage gives no sync; the rename still keeps the old copy whole
            }
            out.close();
            out = null;
            ok = temporary.renameTo(file);
            if (!ok) {
                // renameTo over an existing file can fail on some file systems: replace it
                ok = (!file.exists() || file.delete()) && temporary.renameTo(file);
            }
        } catch (IOException | SecurityException e) {
            ok = false;
        } finally {
            if (out != null) {
                try {
                    out.close();
                } catch (IOException ignored) {
                }
            }
            if (!ok)
                //noinspection ResultOfMethodCallIgnored
                temporary.delete();
        }
        return ok;
    }

    /** What a sync decided (for the log and the tests). */
    enum Sync { RESTORED, WROTE_FIRST, UNCHANGED, NOTHING }

    /** The prefs side of a sync, as a map: an Android SharedPreferences in the app, a map in the tests. */
    interface Prefs {
        Map<String, ?> all();

        /** Puts these strings (a radar_scale as an int, as the launcher keeps it) and saves at once. */
        void put(Map<String, String> values);
    }

    /**
     * At a start (the launcher, the HUD editor, the game): prefs without a layout and a backup there: the backup
     * goes into the prefs. Prefs with a layout and no backup yet: the backup is written.
     */
    static Sync sync(Prefs prefs, File file) {
        migrate(file);  // v1.1.0 (56) P08: once, before anything reads it
        Map<String, ?> all = prefs.all();
        boolean have = hasLayout(all);
        Map<String, String> saved = read(file);
        if (!have && !saved.isEmpty()) {
            prefs.put(saved);
            return Sync.RESTORED;
        }
        if (have && (file == null || !file.isFile()))
            return write(file, pick(all)) ? Sync.WROTE_FIRST : Sync.NOTHING;
        return have ? Sync.UNCHANGED : Sync.NOTHING;
    }

    /** After a change in the prefs (Simpan, a drag, a shortcut, Ukuran Peta): the backup follows them. */
    static boolean save(Prefs prefs, File file) {
        return write(file, pick(prefs.all()));
    }
}
