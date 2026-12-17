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
        return key.startsWith("layout.gta_mobile.v2.") || key.equals("layout.classic_ps")
                || key.equals(LauncherSettings.KEY_PLACE_CHEAT) || key.equals(LauncherSettings.KEY_PLACE_CLEO)
                || key.equals(LauncherSettings.KEY_PLACE_KEYBOARD) || key.equals(KEY_FLOATING)
                || key.equals(KEY_RADAR_SCALE);
    }

    /** A pad layout's key: what the HUD editor's Reset takes away (not the shortcuts, the panels or the radar). */
    static boolean padLayout(String key) {
        return key != null && (key.startsWith("layout.gta_mobile.v2.") || key.equals("layout.classic_ps"));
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
        StringBuilder out = new StringBuilder();
        out.append("; GTA Extreme Indonesia: HUD layout backup (restored after a reinstall)\n").append(HEADER).append('\n');
        for (Map.Entry<String, String> e : new TreeMap<String, String>(values).entrySet()) {
            if (!kept(e.getKey()))
                continue;
            out.append(e.getKey()).append('=').append(escape(e.getValue())).append('\n');
        }
        return out.toString();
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

    /** The backup's values, or an empty map without a readable one. */
    static Map<String, String> read(File file) {
        if (file == null || !file.isFile() || file.length() > MAX_BYTES)
            return new TreeMap<String, String>();
        InputStream in = null;
        try {
            in = new FileInputStream(file);
            ByteArrayOutputStream all = new ByteArrayOutputStream();
            byte[] buffer = new byte[8192];
            int n;
            while ((n = in.read(buffer)) > 0 && all.size() <= MAX_BYTES)
                all.write(buffer, 0, n);
            return parse(new String(all.toByteArray(), StandardCharsets.UTF_8));
        } catch (IOException e) {
            return new TreeMap<String, String>();
        } finally {
            if (in != null) {
                try {
                    in.close();
                } catch (IOException ignored) {
                }
            }
        }
    }

    /** Writes values (temporary file, then a rename); false when the folder or the file cannot be written. */
    static boolean write(File file, Map<String, String> values) {
        if (file == null)
            return false;
        File folder = file.getParentFile();
        if (folder != null && !folder.isDirectory() && !folder.mkdirs())
            return false;
        File temporary = new File(folder, file.getName() + ".tmp");
        FileOutputStream out = null;
        boolean ok = false;
        try {
            out = new FileOutputStream(temporary);
            out.write(format(values).getBytes(StandardCharsets.UTF_8));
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
