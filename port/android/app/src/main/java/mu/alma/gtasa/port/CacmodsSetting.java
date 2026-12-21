package mu.alma.gtasa.port;

import java.io.File;
import java.util.LinkedHashMap;
import java.util.Map;

/**
 * v1.1.0 (56) P10: the cacmods adapter's settings, per installation (prefs "cacmods.<installationId>.<key>"), and
 * its launcher.conf lines (main.c: GTASA_PORT_CACMODS*; cacmods_policy.h reads them with the same ranges). OFF by
 * default; written ON only when that installation really has the cacmods.asi the adapter was made for (size, then
 * SHA-256: AsiAdapterRegistry.CACMODS) and the launch is not in Safe Mode. Plain Java (no Android imports).
 */
final class CacmodsSetting {

    private CacmodsSetting() {
    }

    static final String ENABLED = "enabled", WEATHER = "weather", HOUR = "hour", MINUTE = "minute", LOCK = "lock",
            THERMAL = "thermal", DAMAGE = "damage", DAMAGE_MS = "damage_ms", FPS = "fps";

    /** CWeather's 23 types (weather.h eWeatherType, names as there), for the chooser. */
    static final String[] WEATHER_NAMES = {
            "EXTRASUNNY_LA", "SUNNY_LA", "EXTRASUNNY_SMOG_LA", "SUNNY_SMOG_LA", "CLOUDY_LA", "SUNNY_SF",
            "EXTRASUNNY_SF", "CLOUDY_SF", "RAINY_SF", "FOGGY_SF", "SUNNY_VEGAS", "EXTRASUNNY_VEGAS", "CLOUDY_VEGAS",
            "EXTRASUNNY_COUNTRYSIDE", "SUNNY_COUNTRYSIDE", "CLOUDY_COUNTRYSIDE", "RAINY_COUNTRYSIDE",
            "EXTRASUNNY_DESERT", "SUNNY_DESERT", "SANDSTORM_DESERT", "UNDERWATER", "EXTRACOLOURS_1", "EXTRACOLOURS_2"};

    static String key(String installationId, String name) {
        return "cacmods." + (installationId == null || installationId.isEmpty() ? "default" : installationId) + "."
                + name;
    }

    private static int intOf(Map<String, ?> prefs, String key, int lo, int hi, int fallback) {
        Object v = prefs == null ? null : prefs.get(key);
        if (v instanceof Integer) {
            int i = (Integer) v;
            return i >= lo && i <= hi ? i : fallback;
        }
        if (v instanceof String) {
            try {
                int i = Integer.parseInt(((String) v).trim());
                return i >= lo && i <= hi ? i : fallback;
            } catch (NumberFormatException e) {
                return fallback;
            }
        }
        return fallback;
    }

    private static boolean boolOf(Map<String, ?> prefs, String key) {
        Object v = prefs == null ? null : prefs.get(key);
        return Boolean.TRUE.equals(v);
    }

    /** The settings of an installation, validated (a broken value is the default). */
    static final class Values {
        boolean enabled, lock, thermal, damage, fps;
        int weather = -1, hour = -1, minute, damageMs = 3000;
    }

    static Values read(Map<String, ?> prefs, String id) {
        Values v = new Values();
        v.enabled = boolOf(prefs, key(id, ENABLED));
        v.weather = intOf(prefs, key(id, WEATHER), -1, 22, -1);
        v.hour = intOf(prefs, key(id, HOUR), -1, 23, -1);
        v.minute = intOf(prefs, key(id, MINUTE), 0, 59, 0);
        v.lock = boolOf(prefs, key(id, LOCK)) && v.hour >= 0;
        v.thermal = boolOf(prefs, key(id, THERMAL));
        v.damage = boolOf(prefs, key(id, DAMAGE));
        v.damageMs = intOf(prefs, key(id, DAMAGE_MS), 500, 10000, 3000);
        v.fps = boolOf(prefs, key(id, FPS));
        return v;
    }

    /** The prefs writes for these values (ints and booleans, as SharedPreferences keeps them). */
    static Map<String, Object> writes(String id, Values v) {
        Map<String, Object> w = new LinkedHashMap<String, Object>();
        w.put(key(id, ENABLED), v.enabled);
        w.put(key(id, WEATHER), v.weather);
        w.put(key(id, HOUR), v.hour);
        w.put(key(id, MINUTE), v.minute);
        w.put(key(id, LOCK), v.lock);
        w.put(key(id, THERMAL), v.thermal);
        w.put(key(id, DAMAGE), v.damage);
        w.put(key(id, DAMAGE_MS), v.damageMs);
        w.put(key(id, FPS), v.fps);
        return w;
    }

    /**
     * launcher.conf's lines: the adapter ON only when enabled, the file matches and not Safe Mode; else only
     * "cacmods=0" (the game's default anyway: nothing of the adapter runs).
     */
    static String confLines(Values v, boolean fileMatches, boolean safeMode) {
        if (v == null || !v.enabled || !fileMatches || safeMode)
            return "cacmods=0\n";
        return "cacmods=1\n"
                + "cacmods_weather=" + v.weather + "\n"
                + "cacmods_hour=" + v.hour + "\n"
                + "cacmods_minute=" + v.minute + "\n"
                + "cacmods_lock=" + (v.lock ? 1 : 0) + "\n"
                + "cacmods_thermal=" + (v.thermal ? 1 : 0) + "\n"
                + "cacmods_damage=" + (v.damage ? 1 : 0) + "\n"
                + "cacmods_damage_ms=" + v.damageMs + "\n"
                + "cacmods_fps=" + (v.fps ? 1 : 0) + "\n";
    }

    /** Where a Windows .asi may sit (asi_loader.cpp's folders). */
    static final String[] FOLDERS = {"", "scripts", "plugins", "update"};

    /** Hashing a file of the right size: the injectable part, for the tests. */
    interface Hasher {
        String sha256(File f);
    }

    /**
     * The installation's cacmods.asi the adapter was made for, or null: any .asi in its folders with the adapter's
     * size (only those are hashed) and its SHA-256. Never opened by anything but the hash.
     */
    static File matching(File gameDir, Hasher hasher) {
        AsiAdapterRegistry.Adapter a = AsiAdapterRegistry.CACMODS;
        if (gameDir == null)
            return null;
        for (String folder : FOLDERS) {
            File dir = folder.isEmpty() ? gameDir : new File(gameDir, folder);
            File[] files = dir.listFiles();
            if (files == null)
                continue;
            java.util.Arrays.sort(files);
            for (File f : files) {
                if (!f.isFile() || f.length() != a.size || !f.getName().toLowerCase(java.util.Locale.ROOT).endsWith(".asi"))
                    continue;
                if (a.sha256.equals(hasher.sha256(f)))
                    return f;
            }
        }
        return null;
    }

    /** The in-game menu's commands (cacmods_policy.h Command), label first. */
    static final String[][] MENU = {
            {"Cuaca berikutnya", "1"}, {"Cuaca normal (lepas)", "2"}, {"Jam +1", "3"}, {"Kunci jam ON/OFF", "4"},
            {"Thermal Vision ON/OFF", "5"}, {"Damage Informer ON/OFF", "6"}, {"Live FPS ON/OFF", "7"}};
}
