package mu.alma.gtasa.port;

import java.io.File;
import java.util.Map;
import java.util.UUID;

/**
 * v1.1.0 (55) P04: one launch's settings, written by the launcher just before PLAY (launch.json in its files and the
 * Intent's extra) and read once by the game's process as its only source for the game folder, the installation,
 * the mod profile and Safe Mode. The ":game" process no longer reads the launcher's KEY_DIR (another installation
 * picked meanwhile cannot move a running game); without a valid configuration it falls back to KEY_DIR, as v1.0.4
 * did, and says so. Pure: host-tested.
 */
final class LaunchConfiguration {
    static final int SCHEMA = 1;
    static final String FILE = "launch.json";
    static final String EXTRA = "mu.alma.gtasa.port.LAUNCH";

    final String sessionId, installationId, gameDir, profile;
    final boolean safeMode;
    final int versionCode;
    final long createdAt;

    LaunchConfiguration(String sessionId, String installationId, String gameDir, String profile, boolean safeMode,
                        int versionCode, long createdAt) {
        this.sessionId = sessionId == null ? "" : sessionId;
        this.installationId = installationId == null ? "" : installationId;
        this.gameDir = gameDir == null ? "" : gameDir;
        this.profile = profile == null ? "" : profile;
        this.safeMode = safeMode;
        this.versionCode = versionCode;
        this.createdAt = createdAt;
    }

    static LaunchConfiguration create(String installationId, String gameDir, String profile, boolean safeMode,
                                      int versionCode, long now) {
        return new LaunchConfiguration(UUID.randomUUID().toString(), installationId, gameDir, profile, safeMode,
                versionCode, now);
    }

    String toJson() {
        return "{\"schemaVersion\": " + SCHEMA + ", \"sessionId\": " + MiniJson.quote(sessionId)
                + ", \"installationId\": " + MiniJson.quote(installationId) + ", \"gameDir\": "
                + MiniJson.quote(gameDir) + ", \"profile\": " + MiniJson.quote(profile) + ", \"safeMode\": "
                + safeMode + ", \"versionCode\": " + versionCode + ", \"createdAt\": " + createdAt + "}\n";
    }

    /** The configuration a text holds, or null when it is not a valid one (no session id or game folder). */
    static LaunchConfiguration parse(String text) {
        if (text == null)
            return null;
        try {
            Map<String, Object> m = MiniJson.object(text);
            long schema = MiniJson.num(m, "schemaVersion", -1);
            String session = MiniJson.str(m, "sessionId", ""), dir = MiniJson.str(m, "gameDir", "");
            if (schema < 1 || schema > SCHEMA || session.isEmpty() || dir.isEmpty()
                    || !(dir.startsWith("/") || new File(dir).isAbsolute()))
                return null;
            return new LaunchConfiguration(session, MiniJson.str(m, "installationId", ""), dir,
                    MiniJson.str(m, "profile", ""), MiniJson.bool(m, "safeMode", false),
                    (int) MiniJson.num(m, "versionCode", 0), MiniJson.num(m, "createdAt", 0));
        } catch (IllegalArgumentException e) {
            return null;
        }
    }

    /** The extra's configuration, else the file's; null without either. */
    static LaunchConfiguration resolve(String extra, File file) {
        LaunchConfiguration c = parse(extra);
        return c != null ? c : parse(AtomicText.read(file));
    }

    // the game process's configuration (GameActivity sets it once; another process never sees it)
    private static volatile LaunchConfiguration current;

    static void setCurrent(LaunchConfiguration c) {
        current = c;
    }

    static LaunchConfiguration current() {
        return current;
    }

    /** The game folder: this launch's, else the legacy KEY_DIR value given (and the reason, for the log). */
    static String gameDirOr(String legacyDir) {
        LaunchConfiguration c = current;
        return c != null ? c.gameDir : legacyDir;
    }
}
