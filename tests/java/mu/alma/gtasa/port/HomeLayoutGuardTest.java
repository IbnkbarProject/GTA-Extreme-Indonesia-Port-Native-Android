// PRODUCTION:
package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.security.MessageDigest;
import java.util.Properties;
import java.util.TreeMap;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * REG-087..094 and XF-41..47: the original three-card HOME stays as v1.0.4 (54) drew it.
 *
 * The four HOME artworks and the four HOME methods of GateActivity (buildHome, buildHero, buildSideCard,
 * crossFadeHero) are compared by SHA-256 with tests/fixtures/home_baseline.properties, recorded once from commit
 * 616e5cb83 (v1.0.4) with --record. Structural checks name what a change would break, so a failure says which
 * part of the HOME moved. Run from the repository root (run_all.py does).
 */
public final class HomeLayoutGuardTest {
    /** run_all.py passes -Dgtaind.javasrc (a mutated scratch copy's); the repository's by default. */
    static final String GATE = System.getProperty("gtaind.javasrc", "port/android/app/src/main/java")
            + "/mu/alma/gtasa/port/GateActivity.java";
    static final String ART = "port/android/app/src/main/res/drawable-nodpi/";
    static final String[] ARTWORK = {"hero_gtaind.jpg", "hero_alt_sudirman.jpg", "card_mods.jpg", "card_dyom.jpg"};
    static final String[][] METHODS = {
        {"buildHome", "    private View buildHome() {"},
        {"buildHero", "    private View buildHero() {"},
        {"buildSideCard", "    private View buildSideCard(int art, String title, TextView stat, View.OnClickListener click) {"},
        {"crossFadeHero", "    private void crossFadeHero() {"},
    };
    static final String BASELINE = "tests/fixtures/home_baseline.properties";

    public static void main(String[] args) throws Exception {
        boolean record = args.length > 0 && args[0].equals("--record");
        String gate = new String(Files.readAllBytes(new File(GATE).toPath()), StandardCharsets.UTF_8);
        TreeMap<String, String> now = new TreeMap<String, String>();
        for (String art : ARTWORK)
            now.put("drawable." + art, sha256(Files.readAllBytes(new File(ART + art).toPath())));
        for (String[] m : METHODS) {
            String body = method(gate, m[1]);
            now.put("method." + m[0], body == null ? "MISSING" : sha256(body.getBytes(StandardCharsets.UTF_8)));
        }
        if (record) {
            Properties p = new Properties();
            p.putAll(now);
            OutputStream out = new FileOutputStream(BASELINE);
            try {
                p.store(out, "HOME baseline recorded from v1.0.4 (54) commit 616e5cb83; do not edit by hand");
            } finally {
                out.close();
            }
            System.out.println("recorded " + now.size() + " entries");
            return;
        }

        Properties base = new Properties();
        InputStream in = new FileInputStream(BASELINE);
        try {
            base.load(in);
        } finally {
            in.close();
        }

        Check.begin("original artwork is byte-identical", "REG-088,XF-46,XF-47");
        for (String art : ARTWORK)
            Check.eq(now.get("drawable." + art), base.getProperty("drawable." + art), art);

        Check.begin("HOME methods are unchanged from v1.0.4", "REG-087,REG-094,XF-41");
        for (String[] m : METHODS)
            Check.eq(now.get("method." + m[0]), base.getProperty("method." + m[0]), m[0]);

        String home = method(gate, METHODS[0][1]);
        String hero = method(gate, METHODS[1][1]);
        String fade = method(gate, METHODS[3][1]);
        home = home == null ? "" : home;
        hero = hero == null ? "" : hero;
        fade = fade == null ? "" : fade;

        Check.begin("hero rotation interval 8000 ms and crossfade duration 1200 ms are separate", "REG-089");
        Check.that(Pattern.compile("HERO_ROTATE_MS\\s*=\\s*8000\\s*;").matcher(gate).find(), "HERO_ROTATE_MS = 8000");
        Check.eq(count(fade, "setDuration(1200)"), 2, "crossfade animates both heroes for 1200 ms");
        Check.that(!fade.contains("8000") && !fade.contains("HERO_ROTATE_MS"), "crossfade does not use the interval");
        Check.eq(count(gate, "postDelayed(heroRotate, HERO_ROTATE_MS)") + count(gate, "postDelayed(this, HERO_ROTATE_MS)"),
                2, "rotation scheduled with the interval");

        Check.begin("three cards: hero 64 : side 36 with exactly two side cards", "REG-087,REG-094");
        Check.that(home.contains("buildHero(), ui.weight(64f, true)"), "hero 64");
        Check.that(home.contains("middle.addView(side, ui.weight(36f, true))"), "side 36");
        Check.eq(count(home, "buildSideCard("), 2, "two side cards");
        Check.that(hero.contains("R.drawable.hero_gtaind") && hero.contains("R.drawable.hero_alt_sudirman"), "hero art");

        Check.begin("MODS and SETTINGS cards keep their art and navigation", "REG-091,REG-092,XF-44,XF-45");
        Check.that(home.contains("R.drawable.card_mods, LauncherText.CARD_MODS"), "MODS art");
        Check.that(home.contains("openSettings(TAB_MODS)"), "MODS -> TAB_MODS");
        Check.that(home.contains("R.drawable.card_dyom, LauncherText.CARD_SETTINGS"), "SETTINGS art");
        Check.that(home.contains("openSettings(TAB_GENERAL)"), "SETTINGS -> TAB_GENERAL");

        Check.begin("footer: version, status, Telegram, YouTube, Donate Me, PLAY", "REG-087,REG-090,XF-43");
        Check.that(home.contains("footerVersion") && home.contains("footerStatus"), "version and status");
        Check.that(home.contains("\"Telegram\"") && home.contains("\"YouTube\"") && home.contains("\"Donate Me\""),
                "community pills");
        Check.that(home.contains("ui.button(\"PLAY\"") && home.contains("setOnClickListener(v -> startGame())"),
                "PLAY starts the game");

        Check.finish("HomeLayoutGuardTest");
    }

    /** The method starting at the line signature, through its matching brace; null when not found. */
    static String method(String source, String signature) {
        int start = source.indexOf(signature + "\n");
        if (start < 0)
            start = source.indexOf(signature + "\r\n");
        if (start < 0)
            return null;
        int depth = 0;
        for (int i = start; i < source.length(); i++) {
            char c = source.charAt(i);
            if (c == '{')
                depth++;
            else if (c == '}') {
                depth--;
                if (depth == 0)
                    return source.substring(start, i + 1).replace("\r\n", "\n");
            }
        }
        return null;
    }

    static int count(String text, String needle) {
        int n = 0;
        for (int i = text.indexOf(needle); i >= 0; i = text.indexOf(needle, i + needle.length()))
            n++;
        return n;
    }

    static String sha256(byte[] data) throws Exception {
        MessageDigest md = MessageDigest.getInstance("SHA-256");
        StringBuilder out = new StringBuilder();
        for (byte b : md.digest(data))
            out.append(String.format("%02x", b & 0xFF));
        return out.toString();
    }
}
