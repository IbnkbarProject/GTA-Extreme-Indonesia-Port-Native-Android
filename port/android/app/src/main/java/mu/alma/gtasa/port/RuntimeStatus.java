package mu.alma.gtasa.port;

import java.io.File;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * v1.1.0 (55) P05: <game>/.gtaind/runtime_status.json as plugin_runtime.cpp writes it. A state counts only when the
 * file's sessionId is the session the launcher last started for this installation (LaunchConfiguration); otherwise
 * it is "from an earlier session" or unknown, never the current state. A file found is never "loaded" by itself.
 * Pure: host-tested.
 */
final class RuntimeStatus {
    static final String NAME = "runtime_status.json";

    enum Freshness { CURRENT, PREVIOUS_SESSION, NONE }

    final Freshness freshness;
    final String sessionId, installationId, buildId, stage;
    final int versionCode;
    final boolean safeMode;
    final long writtenAt;
    final int dropped;
    /** "kind|rel" -> {state, reason} */
    final Map<String, String[]> entries;

    private RuntimeStatus(Freshness f, String session, String installation, String build, String stage, int version,
                          boolean safe, long at, int dropped, Map<String, String[]> entries) {
        this.freshness = f;
        this.sessionId = session;
        this.installationId = installation;
        this.buildId = build;
        this.stage = stage;
        this.versionCode = version;
        this.safeMode = safe;
        this.writtenAt = at;
        this.dropped = dropped;
        this.entries = entries;
    }

    static RuntimeStatus none() {
        return new RuntimeStatus(Freshness.NONE, "", "", "", "", 0, false, 0, 0, new HashMap<String, String[]>());
    }

    static File fileIn(File gameDir) {
        return new File(new File(gameDir, PluginPolicyFile.DIR), NAME);
    }

    /** expectedSession: the sessionId of the launcher's last PLAY of this installation ("" when unknown) */
    @SuppressWarnings("unchecked")
    static RuntimeStatus parse(String text, String expectedSession) {
        if (text == null)
            return none();
        try {
            Map<String, Object> m = MiniJson.object(text);
            if (MiniJson.num(m, "schemaVersion", -1) != 1)
                return none();
            String session = MiniJson.str(m, "sessionId", "");
            Map<String, String[]> entries = new HashMap<String, String[]>();
            Object list = m.get("entries");
            if (list instanceof List) {
                for (Object o : (List<Object>) list) {
                    if (!(o instanceof Map))
                        continue;
                    Map<String, Object> e = (Map<String, Object>) o;
                    String kind = MiniJson.str(e, "kind", ""), path = PluginPolicyFile.normalize(
                            MiniJson.str(e, "path", ""));
                    if (kind.isEmpty() || path.isEmpty())
                        continue;
                    entries.put(kind + "|" + path, new String[]{MiniJson.str(e, "state", ""),
                            MiniJson.str(e, "reason", "")});
                }
            }
            Freshness f = !session.isEmpty() && session.equals(expectedSession) ? Freshness.CURRENT
                    : Freshness.PREVIOUS_SESSION;
            return new RuntimeStatus(f, session, MiniJson.str(m, "installationId", ""),
                    MiniJson.str(m, "buildId", ""), MiniJson.str(m, "stage", ""),
                    (int) MiniJson.num(m, "versionCode", 0), MiniJson.bool(m, "safeMode", false),
                    MiniJson.num(m, "writtenAt", 0), (int) MiniJson.num(m, "dropped", 0), entries);
        } catch (IllegalArgumentException e) {
            return none();
        }
    }

    static RuntimeStatus read(File gameDir, String expectedSession) {
        return parse(AtomicText.read(fileIn(gameDir)), expectedSession);
    }

    /** what to show for a file: the current session's state, an earlier session's marked as such, or "" */
    String stateOf(String kind, String rel) {
        String[] e = entries.get(kind + "|" + PluginPolicyFile.normalize(rel));
        if (e == null || freshness == Freshness.NONE)
            return "";
        String state = label(e[0]) + (e[1].isEmpty() ? "" : " (" + e[1] + ")");
        return freshness == Freshness.CURRENT ? state : "sesi sebelumnya: " + state;
    }

    static String label(String wire) {
        switch (wire) {
            case "loaded": return "Loaded";
            case "running": return "Running";
            case "failed": return "Failed";
            case "runtime_error": return "Runtime Error";
            case "ended": return "Selesai/berhenti sendiri";  // v1.1.0 (56) P04: started, then ended
            case "unsupported": return "Unsupported";
            case "allowed": return "Allowed (belum jalan)";
            case "disabled": return "Disabled";
            case "pending_approval": return "Menunggu izin";
            case "changed_since_approval": return "Berubah sejak diizinkan";
            case "safe_mode": return "Safe Mode";
            case "invalid_policy": return "plugins.conf rusak";
            case "skipped": return "Dilewati";
            case "unreadable": return "Tidak bisa dibaca";
            default: return wire.isEmpty() ? "Unknown" : wire;
        }
    }
}
