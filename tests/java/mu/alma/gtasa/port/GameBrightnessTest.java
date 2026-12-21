// PRODUCTION: GameBrightness.java AsiAdapterRegistry.java
package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.Arrays;

/**
 * v1.1.0 (56) P11B: KECERAHAN in SETTINGS › GRAPHICS (GameBrightness), the game's own brightness in gta_sa.set.
 * REG-288: the file's checks (as graphics_parity.h / the game), the 4 bytes changed and every other byte kept, the
 *          write through a temporary file, nothing written to a file the game wouldn't load, PC's own file read-only.
 * REG-289: per installation; Original PC / Custom; the one-time launcher.conf value only without a loadable file;
 *          an old file is never rewritten unless the value is moved (legacy settings kept); the GateActivity wiring
 *          (APPLY & SAVE only, the newly active installation's file, no Android screen brightness / permission);
 *          cacmods' Brightness Fix text honest.
 */
public final class GameBrightnessTest {

    private static String javaSrc() {
        return System.getProperty("gtaind.javasrc", "port/android/app/src/main/java");
    }

    private static String read(String path) {
        try {
            return new String(Files.readAllBytes(Paths.get(path)), StandardCharsets.UTF_8).replace("\r", "");
        } catch (IOException e) {
            return "";
        }
    }

    private static String between(String text, String from, String to) {
        int a = text.indexOf(from);
        if (a < 0)
            return "";
        int b = text.indexOf(to, a + from.length());
        return b < 0 ? "" : text.substring(a, b);
    }

    /** a gta_sa.set the game would load (graphics_parity.h's layout) */
    static byte[] makeSet(int brightness) {
        byte[] d = new byte[GameBrightness.SET_LENGTH];
        d[0] = 6;
        int at = 4;
        for (int way = 0; way < 4; way++)
            for (int action = 0; action < 59; action++, at += 12) {
                d[at] = (byte) action;
                d[at + 4] = (byte) (0x30 + action % 7);  // the binding: something to keep
            }
        for (int i = 2836; i < GameBrightness.SET_LENGTH; i++)
            d[i] = (byte) (i * 31);  // the other settings: something to keep
        d[2848] = (byte) brightness;
        d[2849] = (byte) (brightness >>> 8);
        d[2850] = (byte) (brightness >>> 16);
        d[2851] = (byte) (brightness >>> 24);
        d[2862] = 0x54;
        d[2883] = 0x1d;
        d[2899] = 0x5f;
        return d;
    }

    private static void write(File f, byte[] d) throws IOException {
        FileOutputStream out = new FileOutputStream(f);
        try {
            out.write(d);
        } finally {
            out.close();
        }
    }

    private static void fileFormat() throws IOException {
        Check.begin("gta_sa.set: checks, patch, atomic write", "REG-288");
        Check.eq(GameBrightness.read(makeSet(256)), 256, "default");
        Check.eq(GameBrightness.read(makeSet(0)), 0, "min");
        Check.eq(GameBrightness.read(makeSet(384)), 384, "max");
        Check.eq(GameBrightness.read(makeSet(385)), -1, "past max");
        Check.eq(GameBrightness.read(makeSet(-1)), -1, "negative");
        Check.eq(GameBrightness.read(null), -1, "null");
        Check.eq(GameBrightness.read(Arrays.copyOf(makeSet(256), 2899)), -1, "short");
        Check.eq(GameBrightness.read(Arrays.copyOf(makeSet(256), 2901)), -1, "long");
        for (int at : new int[]{2862, 2883, 2899}) {
            byte[] bad = makeSet(256);
            bad[at] ^= 1;
            Check.eq(GameBrightness.read(bad), -1, "check byte " + at);
        }
        byte[] old = makeSet(256);
        old[0] = 5;
        Check.eq(GameBrightness.read(old), -1, "version 5");
        byte[] controls = makeSet(256);
        controls[4 + 12 * 200] = 3;
        Check.eq(GameBrightness.read(controls), -1, "control record out of order");
        // the patch: those 4 bytes, nothing else
        byte[] d = makeSet(256);
        byte[] p = GameBrightness.patched(d, 300);
        Check.eq(GameBrightness.read(p), 300, "patched value");
        int diff = 0;
        for (int i = 0; i < d.length; i++)
            if (d[i] != p[i]) {
                diff++;
                Check.that(i >= 2848 && i < 2852, "only the brightness's bytes change (" + i + ")");
            }
        Check.that(diff >= 1 && diff <= 4, "a few bytes changed");
        Check.eq(GameBrightness.read(d), 256, "the original array untouched");
        Check.eq(GameBrightness.read(GameBrightness.patched(d, 9999)), 384, "clamped high");
        Check.eq(GameBrightness.read(GameBrightness.patched(d, -9)), 0, "clamped low");
        Check.that(GameBrightness.patched(old, 300) == null, "no patch of a file the game drops");
        Check.eq(GameBrightness.SET_BRIGHTNESS, 4 + 4 * 59 * 12 + 4 + 3 + 5, "offset from SaveSettings' writes");
        // PC's own file, read-only (never written)
        File pc = new File("C:/Users/Administrator/Documents/GTA San Andreas User Files/gta_sa.set");
        if (pc.isFile()) {
            int v = GameBrightness.read(Files.readAllBytes(pc.toPath()));
            System.out.println("  PC gta_sa.set (read-only): brightness " + v);
            Check.that(v >= 0 && v <= GameBrightness.MAX, "PC's own file reads");
        }
        // the files: a temporary installation folder, removed after
        File game = Files.createTempDirectory("gtaind_p11b_").toFile();
        File user = new File(game, "user");
        File set = new File(user, "gta_sa.set");
        File tmp = new File(user, "gta_sa.set.tmp");
        try {
            Check.eq(GameBrightness.readFile(game), -1, "no user folder");
            Check.that(!GameBrightness.writeFile(game, 200), "no file: nothing written");
            Check.that(!set.exists(), "and none made");
            Check.that(user.mkdir(), "user folder");
            write(set, old);
            Check.that(!GameBrightness.writeFile(game, 200), "a file the game drops: not written");
            Check.that(Arrays.equals(Files.readAllBytes(set.toPath()), old), "and left as it was");
            write(set, d);
            Check.eq(GameBrightness.readFile(game), 256, "read");
            Check.that(GameBrightness.writeFile(game, 312), "written");
            Check.eq(GameBrightness.readFile(game), 312, "read back");
            Check.that(Arrays.equals(Files.readAllBytes(set.toPath()), GameBrightness.patched(d, 312)),
                    "every other byte kept");
            Check.that(!tmp.exists(), "no temporary file left");
        } finally {
            tmp.delete();
            set.delete();
            user.delete();
            game.delete();
        }
        Check.that(!game.exists(), "temporary folder removed");
    }

    private static void launcher() {
        Check.begin("per installation, modes, one-time value, wiring", "REG-289");
        Check.eq(GameBrightness.DEFAULT, 256, "PC's default");
        Check.eq(GameBrightness.MAX, 384, "the menu's max");
        Check.eq(GameBrightness.DEFAULT % GameBrightness.STEP, 0, "the default is a slider step");
        Check.eq(GameBrightness.mode(256), GameBrightness.ORIGINAL, "256: Original PC");
        Check.eq(GameBrightness.mode(255), GameBrightness.CUSTOM, "else Custom");
        Check.that(!GameBrightness.pendingKey("ei").equals(GameBrightness.pendingKey("clean")), "per installation");
        Check.eq(GameBrightness.confLine(-1), "", "nothing waiting: no line (the game's own file decides)");
        Check.eq(GameBrightness.confLine(300), "brightness=300\n", "waiting value");
        Check.eq(GameBrightness.confLine(385), "", "out of range: no line");
        Check.that(Math.abs(GameBrightness.exponent(256) - 0.85) < 1e-9, "PC's exponent at the default");
        Check.eq(GameBrightness.midGrey(256), 141, "mid grey at the default (graphics_parity.h's golden)");
        Check.that(GameBrightness.midGrey(0) < GameBrightness.midGrey(256)
                && GameBrightness.midGrey(256) < GameBrightness.midGrey(384), "brighter with the value");
        Check.that(GameBrightness.describe(256).contains("default PC"), "describe");
        Check.that(GameBrightness.status(256, -1).contains("Display Setup"), "status: the game's own value");
        Check.that(GameBrightness.status(-1, 300).contains("300"), "status: waiting");
        Check.that(GameBrightness.status(-1, -1).contains("256"), "status: PC default");

        String gate = read(javaSrc() + "/mu/alma/gtasa/port/GateActivity.java");
        Check.that(gate.contains("buildBrightness(display);"), "KECERAHAN in GRAPHICS");
        String build = between(gate, "private void buildBrightness(", "/** The active installation's value");
        Check.that(build.contains("\"ORIGINAL PC\"") && build.contains("\"CUSTOM\"")
                && build.contains("\"RESET KE DEFAULT GAME\""), "Original PC / Custom / Reset");
        Check.that(build.contains("Bukan kecerahan layar Android"), "says it is not the screen's brightness");
        String save = between(gate, "private void saveBrightness()", "private void refreshBrightnessStatus()");
        Check.that(save.contains("if (brightnessRow == null || !brightnessChanged)\n            return;"),
                "written only when moved (an old file untouched otherwise)");
        Check.that(save.contains("GameBrightness.writeFile(currentDir(), value)"), "into the active installation");
        Check.that(save.contains("prefs.edit().putInt(key, value).commit();"), "else waiting for the game");
        String load = between(gate, "private void loadBrightness()", "/** APPLY & SAVE:");
        Check.that(load.contains("GameBrightness.readFile(currentDir())"), "read from the active installation");
        Check.that(load.contains("if (file >= 0 && pending >= 0) {"), "the game's own file wins over a waiting value");
        Check.that(gate.contains("loadRadarShape();\n            loadBrightness();"), "follows an installation switch");
        Check.that(gate.contains("loadRadarShape();\n        loadBrightness();"), "loaded with the settings");
        Check.that(gate.contains("saveBrightness();\n        // v1.0.3: Ukuran Peta"), "APPLY & SAVE");
        Check.that(gate.contains("GameBrightness.confLine(prefs.getInt(GameBrightness.pendingKey("
                + "activeInstallationId()), -1))"), "launcher.conf: the waiting value only");
        Check.that(gate.contains(".append(brightnessRow.get());"), "a move marks the settings changed");
        for (String[] row : new String[][]{{"worldWidthRow", "KEY_WORLD_WIDTH", "world_width"},
                                          {"carFillRow", "KEY_CAR_FILL", "car_fill"}}) {
            Check.that(gate.contains(row[0] + ".set(100);"), "restore " + row[0]);
            Check.that(gate.contains(row[0] + ".set(prefs.getInt(LauncherSettings." + row[1] + ", 100))"), "load " + row[0]);
            Check.that(gate.contains(".putInt(LauncherSettings." + row[1] + ", " + row[0] + ".get())"), "save " + row[0]);
            Check.that(gate.contains("out.append(\"" + row[2] + "=\").append(" + row[0] + ".get())"), "config " + row[0]);
        }
        Check.that(gate.contains("worldWidthRow.bar.setEnabled(widescreenSwitch.isChecked())"), "switch on load");
        String all = gate + read(javaSrc() + "/mu/alma/gtasa/port/GameBrightness.java");
        Check.that(!all.contains("SCREEN_BRIGHTNESS") && !all.contains("WRITE_SETTINGS")
                && !all.contains("screenBrightness"), "no Android screen brightness or permission");
        String manifest = read("port/android/app/src/main/AndroidManifest.xml");
        Check.that(manifest.isEmpty() || !manifest.contains("WRITE_SETTINGS"), "no new permission");
        // cacmods' Brightness Fix: the game's brightness, no "fixed because GLES" claim
        AsiAdapterRegistry.Feature f = null;
        for (AsiAdapterRegistry.Feature x : AsiAdapterRegistry.CACMODS.features)
            if (x.id.equals("brightness"))
                f = x;
        Check.that(f != null, "cacmods brightness row");
        if (f != null) {
            Check.that(f.how.contains("KECERAHAN") && f.how.contains("tidak terdokumentasi")
                    && f.how.contains("belum diuji"), "honest text");
            Check.that(!f.how.contains("tidak ada di GLES"), "no GLES claim");
        }
    }

    public static void main(String[] args) throws IOException {
        fileFormat();
        launcher();
        Check.finish("GameBrightnessTest");
    }
}
