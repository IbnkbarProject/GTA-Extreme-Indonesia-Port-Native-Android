package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.util.Arrays;

/**
 * v1.1.0 (56) P11B: KECERAHAN in SETTINGS › GRAPHICS (docs/GRAPHICS_PARITY.md). The one value it shows and changes is
 * the game's own brightness, the menu's Display Setup › Brightness (CMenuManager::m_field3c, 0..384, PC's default
 * 256), which the game keeps in the installation's user/gta_sa.set and turns into PC's gamma ramp
 * (CGamma::setGamma). No second multiplier, no Android screen brightness, no permission.
 *
 * gta_sa.set is PC's binary settings file (Frontend_PC.cpp SaveSettings; port/linux/platform/graphics_parity.h has
 * the same numbers, checked on a PC's own file): 2900 bytes, int32 version >= 6, 4 x 59 control records of 12 bytes
 * (int32 action 0..58 each), the brightness's little-endian int32 at 2848 and the check bytes 0x54 at 2862, 0x1d at
 * 2883 and 0x5f at 2899. The launcher changes those 4 bytes only, in a file the game would load, and writes it whole
 * through a temporary file (no half-written settings). Any other file is left alone: the value then goes to the game
 * once through launcher.conf (brightness=, GTASA_PORT_BRIGHTNESS), which the game puts into its menu and saves.
 *
 * Plain Java (no Android imports, java.io only: minSdk 24 has no java.nio.file) for host unit tests.
 */
final class GameBrightness {

    private GameBrightness() {
    }

    static final int MIN = 0, MAX = 384, DEFAULT = 256;
    /** the launcher's slider steps (256 is one of them) */
    static final int STEP = 8;
    static final String FILE = "gta_sa.set";
    static final String ORIGINAL = "original", CUSTOM = "custom";

    static final int SET_LENGTH = 2900, SET_VERSION_MIN = 6, SET_WAYS = 4, SET_ACTIONS = 59, SET_RECORD = 12;
    static final int SET_BRIGHTNESS = 2848, SET_CHECK1 = 2862, SET_CHECK2 = 2883, SET_CHECK3 = 2899;

    /** prefs: the value waiting for a game with no loadable gta_sa.set yet, per installation */
    static String pendingKey(String installationId) {
        return "graphics." + (installationId == null ? "" : installationId) + ".brightness_pending";
    }

    static int clamp(int value) {
        return Math.max(MIN, Math.min(MAX, value));
    }

    /** Original PC is the game's own default (the menu's Reset), anything else Custom. */
    static String mode(int value) {
        return value == DEFAULT ? ORIGINAL : CUSTOM;
    }

    private static int le32(byte[] d, int at) {
        return (d[at] & 0xff) | (d[at + 1] & 0xff) << 8 | (d[at + 2] & 0xff) << 16 | (d[at + 3] & 0xff) << 24;
    }

    /** The brightness in a gta_sa.set the game itself would load (LoadSettings' checks), or -1. */
    static int read(byte[] d) {
        if (d == null || d.length != SET_LENGTH)
            return -1;
        if (le32(d, 0) < SET_VERSION_MIN)
            return -1;
        if ((d[SET_CHECK1] & 0xff) != 0x54 || (d[SET_CHECK2] & 0xff) != 0x1d || (d[SET_CHECK3] & 0xff) != 0x5f)
            return -1;
        int at = 4;
        for (int way = 0; way < SET_WAYS; way++)
            for (int action = 0; action < SET_ACTIONS; action++, at += SET_RECORD)
                if (le32(d, at) != action)
                    return -1;
        int value = le32(d, SET_BRIGHTNESS);
        return value < MIN || value > MAX ? -1 : value;
    }

    /** A copy with the brightness changed and every other byte as it was, or null if the game wouldn't load d. */
    static byte[] patched(byte[] d, int value) {
        if (read(d) < 0)
            return null;
        int v = clamp(value);
        byte[] out = Arrays.copyOf(d, d.length);
        out[SET_BRIGHTNESS] = (byte) v;
        out[SET_BRIGHTNESS + 1] = (byte) (v >>> 8);
        out[SET_BRIGHTNESS + 2] = (byte) (v >>> 16);
        out[SET_BRIGHTNESS + 3] = (byte) (v >>> 24);
        return out;
    }

    /** launcher.conf's line: only for a value the file couldn't take (pending < 0: none). */
    static String confLine(int pending) {
        return pending < MIN || pending > MAX ? "" : "brightness=" + pending + "\n";
    }

    /** PC's ramp exponent for the value (CGamma::setGamma: 1 - 0.7 * value / 512 + 0.2) */
    static double exponent(int value) {
        return 1.0 - value / 512.0 * 0.7 + 0.2;
    }

    /** the 8-bit level a mid grey (127) leaves the present pass at: what the user sees change */
    static int midGrey(int value) {
        int word = (int) (Math.pow(128 / 256.0, exponent(value)) * 65535.0);
        return (word * 255 + 32767) / 65535;
    }

    static String describe(int value) {
        return value + " / " + MAX + (value == DEFAULT ? " (default PC)" : "") + " · gamma " + String.format(
                java.util.Locale.ROOT, "%.2f", exponent(value)) + ", abu-abu 127 → " + midGrey(value);
    }

    // ---- the file (the installation's user folder) ----

    static File file(File gameDir) {
        return new File(new File(gameDir, "user"), FILE);
    }

    /** the whole file, if it is gta_sa.set's size; null otherwise */
    private static byte[] readSet(File f) throws IOException {
        if (!f.isFile() || f.length() != SET_LENGTH)
            return null;
        byte[] d = new byte[SET_LENGTH];
        FileInputStream in = new FileInputStream(f);
        try {
            int at = 0;
            while (at < d.length) {
                int n = in.read(d, at, d.length - at);
                if (n < 0)
                    return null;
                at += n;
            }
            return in.read() < 0 ? d : null;
        } finally {
            in.close();
        }
    }

    private static void writeAll(File f, byte[] d) throws IOException {
        FileOutputStream stream = new FileOutputStream(f);
        try {
            stream.write(d);
            stream.getFD().sync();
        } finally {
            stream.close();
        }
    }

    /** The value in the installation's gta_sa.set, or -1 (none, or one the game wouldn't load). */
    static int readFile(File gameDir) {
        try {
            return read(readSet(file(gameDir)));
        } catch (IOException | RuntimeException e) {
            return -1;
        }
    }

    /** The value written into the installation's own gta_sa.set; false (nothing changed) if it can't be. */
    static boolean writeFile(File gameDir, int value) {
        File f = file(gameDir);
        File tmp = new File(f.getParentFile(), FILE + ".tmp");
        try {
            byte[] out = patched(readSet(f), value);
            if (out == null)
                return false;
            writeAll(tmp, out);
            if (read(readSet(tmp)) != clamp(value))
                return false;
            if (!tmp.renameTo(f))
                // a rename onto an existing file can fail on some storage: the old file is replaced only now that
                // the new bytes are on disk and read back right
                writeAll(f, out);
            return read(readSet(f)) == clamp(value);
        } catch (IOException | RuntimeException e) {
            return false;
        } finally {
            if (tmp.exists() && !tmp.delete())
                tmp.deleteOnExit();
        }
    }

    /** The status line under the control. */
    static String status(int fileValue, int pending) {
        if (fileValue >= 0)
            return "Tersimpan di user/gta_sa.set instalasi ini (sama dengan menu game Display Setup › Brightness): "
                    + describe(fileValue) + ".";
        if (pending >= 0)
            return "gta_sa.set belum ada: " + pending + " dipakai saat game dibuka, lalu disimpan game sendiri.";
        return "gta_sa.set belum ada: game memakai default PC (" + DEFAULT + ").";
    }
}
