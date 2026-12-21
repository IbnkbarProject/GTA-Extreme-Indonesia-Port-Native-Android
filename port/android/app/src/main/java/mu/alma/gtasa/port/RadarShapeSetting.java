package mu.alma.gtasa.port;

import java.util.Collection;
import java.util.LinkedHashMap;
import java.util.Map;

/**
 * v1.1.0 (56) P08: "BENTUK MINIMAP", per installation (docs/RADAR_SHAPE.md). OTOMATIS (the default), BULAT (the game's
 * round radar) or KOTAK (radarrect.asi's square). The game works out AUTO itself from the hud.txd it really opens
 * (port/linux/platform/radar_shape.h) and notes what it chose in <game>/user/radar_shape.txt, which the launcher and
 * the HUD editor show.
 *
 * Migration from the one global switch of v55 and before (LauncherSettings.KEY_RADAR_RECT, saved true by default on
 * every APPLY & SAVE): once, idempotently (KEY_MIGRATED),
 *   - radarrect false was always the player's own choice: each installation known then keeps it, as BULAT;
 *   - radarrect true (or never saved) cannot be told from the default: those installations get OTOMATIS, which still
 *     shows GTA Extreme Indonesia square (its radardisc is) and a clean game round (the bug: square map, round ring);
 *   - an installation added later starts at OTOMATIS, never the old global value;
 *   - nothing else is touched: no HUD layout, shortcut, panel, radar size or hud_layout.ini backup key.
 * Back to OTOMATIS is a choice like the others. A stored value that is none of the three reads as OTOMATIS.
 *
 * Plain Java (no Android imports) for host unit tests.
 */
final class RadarShapeSetting {

    private RadarShapeSetting() {
    }

    static final String AUTO = "auto", ROUND = "round", SQUARE = "square";
    static final String[] VALUES = {AUTO, ROUND, SQUARE};
    static final String KEY_PREFIX = "radar_shape.";
    static final String KEY_MIGRATED = "radar_shape_migrated";
    /** What the game writes into <game>/user/ (PortRadarShapeNote): the shape it resolved and why. */
    static final String CACHE_FILE = "radar_shape.txt";

    static String normalize(String value) {
        if (value != null)
            for (String v : VALUES)
                if (v.equalsIgnoreCase(value.trim()))
                    return v;
        return AUTO;
    }

    /** The prefs key of an installation's shape ("" or null: the folder field's game, no library entry). */
    static String key(String installationId) {
        return KEY_PREFIX + (installationId == null || installationId.isEmpty() ? "default" : installationId);
    }

    /** The installation's configured shape: its own value, else OTOMATIS. */
    static String configured(Map<String, ?> prefs, String installationId) {
        Object v = prefs == null ? null : prefs.get(key(installationId));
        return v instanceof String ? normalize((String) v) : AUTO;
    }

    /** The writes the one-time migration makes (empty once it ran): see the class comment. */
    static Map<String, Object> migrate(Map<String, ?> prefs, Collection<String> installationIds) {
        Map<String, Object> writes = new LinkedHashMap<String, Object>();
        if (prefs != null && Boolean.TRUE.equals(prefs.get(KEY_MIGRATED)))
            return writes;
        Object legacy = prefs == null ? null : prefs.get(LauncherSettings.KEY_RADAR_RECT);
        if (Boolean.FALSE.equals(legacy) && installationIds != null)
            for (String id : installationIds) {
                String k = key(id);
                if (prefs.get(k) == null)
                    writes.put(k, ROUND);
            }
        writes.put(KEY_MIGRATED, Boolean.TRUE);
        return writes;
    }

    /** The legacy switch kept for an older launcher / engine: square unless BULAT. */
    static boolean legacyRect(String configured) {
        return !ROUND.equals(normalize(configured));
    }

    /** launcher.conf's lines: the shape (main.c: GTASA_PORT_RADARSHAPE), the old radarrect, the installation. */
    static String confLines(String configured, String installationId) {
        String shape = normalize(configured);
        return "radarshape=" + shape + "\n"
                + "radarrect=" + (SQUARE.equals(shape) ? 1 : 0) + "\n"
                + "install_id=" + oneLine(installationId == null ? "" : installationId) + "\n";
    }

    private static String oneLine(String s) {
        StringBuilder b = new StringBuilder();
        for (int i = 0; i < s.length() && b.length() < 64; i++) {
            char c = s.charAt(i);
            b.append(c == '\n' || c == '\r' || c == '=' ? '_' : c);
        }
        return b.toString();
    }

    static String label(String value) {
        switch (normalize(value)) {
            case ROUND: return "BULAT (ORIGINAL)";
            case SQUARE: return "KOTAK (RECTANGULAR)";
            default: return "OTOMATIS";
        }
    }

    /** The game's note (user/radar_shape.txt: key=value lines), or null when it is not one. */
    static Map<String, String> parseCache(String text) {
        if (text == null)
            return null;
        Map<String, String> out = new LinkedHashMap<String, String>();
        for (String line : text.split("\n")) {
            int eq = line.indexOf('=');
            if (eq > 0)
                out.put(line.substring(0, eq).trim(), line.substring(eq + 1).trim());
        }
        String resolved = out.get("resolved");
        return ROUND.equals(resolved) || SQUARE.equals(resolved) ? out : null;
    }

    /**
     * The shape a preview shows: the chosen one; for OTOMATIS the game's last answer for this installation (its note),
     * else a guess from radarrect.asi being there (said as a guess).
     */
    static String preview(String configured, Map<String, String> cache, boolean radarRectAsi) {
        String c = normalize(configured);
        if (!AUTO.equals(c))
            return c;
        if (cache != null && cache.get("configured") != null && !AUTO.equals(normalize(cache.get("configured"))))
            cache = null;  // noted under another choice: not AUTO's answer
        if (cache != null)
            return cache.get("resolved");
        return radarRectAsi ? SQUARE : ROUND;
    }

    /** The launcher's line under the choice. */
    static String status(String configured, Map<String, String> cache, boolean radarRectAsi) {
        String c = normalize(configured);
        String shown = preview(c, cache, radarRectAsi);
        String name = SQUARE.equals(shown) ? "KOTAK" : "BULAT";
        if (!AUTO.equals(c))
            return "Dipilih: " + name + ". Berlaku saat game dibuka lagi.";
        if (cache != null && preview(c, cache, radarRectAsi).equals(cache.get("resolved")) && cache.get("reason") != null)
            return "Terdeteksi: " + name + " (" + cache.get("reason") + "). Berlaku saat game dibuka lagi.";
        return "Perkiraan: " + name + (radarRectAsi ? " (radarrect.asi ada)" : "")
                + ". Game memeriksa hud.txd saat dibuka.";
    }
}
