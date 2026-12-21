package mu.alma.gtasa.port;

import java.io.File;
import java.io.IOException;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Map;
import java.util.UUID;

/**
 * v1.1.0 (55) P04: the Game Library's list of game folders (installations.json in the launcher's own files):
 * schemaVersion, the active installation and, for each, a stable id, its canonical path, a name, a cover, favourite,
 * last played and play time, and its mod profile. Written whole or not at all (AtomicText, with installations.json.bak);
 * a torn or corrupt file falls back to the .bak, then to a fresh list from the old single game folder (KEY_DIR), and
 * says so (recovered). Removing an installation takes it off the list only: nothing on the storage is touched.
 * Pure java.io: host-tested.
 */
final class GameInstallationRegistry {
    static final int SCHEMA = 1;
    static final String FILE = "installations.json";
    static final int MAX_INSTALLATIONS = 64;
    static final int MAX_NAME = 40;

    static final class Installation {
        final String id;
        String path, name, cover, profile;
        boolean favorite;
        long addedAt, lastPlayed, playTimeMs;

        Installation(String id, String path, String name) {
            this.id = id;
            this.path = path;
            this.name = name;
            this.cover = "";
            this.profile = "";
        }
    }

    /** How a load went (the launcher shows a recovered or reset list once). */
    enum Loaded { FILE, BACKUP, MIGRATED, EMPTY }

    final List<Installation> installations = new ArrayList<Installation>();
    String activeId = "";
    Loaded loaded = Loaded.EMPTY;

    interface Ids {
        String next();
    }

    static final Ids RANDOM_IDS = () -> UUID.randomUUID().toString();

    /** A folder's canonical path (symlinks and .. resolved), or its absolute one when that fails. */
    static String canonical(String path) {
        if (path == null || path.trim().isEmpty())
            return "";
        File f = new File(path.trim());
        try {
            return f.getCanonicalPath();
        } catch (IOException | SecurityException e) {
            return f.getAbsolutePath();
        }
    }

    static String cleanName(String name, String path) {
        String n = name == null ? "" : name.replace('\n', ' ').replace('\r', ' ').trim();
        if (n.isEmpty()) {
            String base = new File(path == null ? "" : path).getName();
            n = base.isEmpty() ? "Game" : base;
        }
        return n.length() > MAX_NAME ? n.substring(0, MAX_NAME) : n;
    }

    // ---- load and save ------------------------------------------------------------------------------------------

    /**
     * The list in folder/installations.json, else its .bak, else one installation for legacyDir (the old launcher's
     * single game folder, when it is set), active.
     */
    static GameInstallationRegistry load(File folder, String legacyDir, Ids ids) {
        File file = new File(folder, FILE);
        GameInstallationRegistry r = parse(AtomicText.read(file));
        if (r != null) {
            r.loaded = Loaded.FILE;
            return r;
        }
        r = parse(AtomicText.read(AtomicText.backupOf(file)));
        if (r != null) {
            r.loaded = Loaded.BACKUP;
            return r;
        }
        r = new GameInstallationRegistry();
        if (legacyDir != null && !legacyDir.trim().isEmpty()) {
            Installation first = r.add(legacyDir, "GTA Extreme Indonesia", ids, 0L);
            if (first != null)
                r.activeId = first.id;
            r.loaded = Loaded.MIGRATED;
        }
        return r;
    }

    boolean save(File folder) {
        return AtomicText.write(new File(folder, FILE), toJson());
    }

    /** The list a text holds, or null when it is not a valid one (never half a list). */
    @SuppressWarnings("unchecked")
    static GameInstallationRegistry parse(String text) {
        if (text == null)
            return null;
        try {
            Map<String, Object> root = MiniJson.object(text);
            long schema = MiniJson.num(root, "schemaVersion", -1);
            if (schema < 1 || schema > SCHEMA)
                return null;
            Object list = root.get("installations");
            if (!(list instanceof List))
                return null;
            GameInstallationRegistry r = new GameInstallationRegistry();
            for (Object o : (List<Object>) list) {
                if (!(o instanceof Map))
                    return null;
                Map<String, Object> m = (Map<String, Object>) o;
                String id = MiniJson.str(m, "id", ""), path = MiniJson.str(m, "path", "");
                if (id.isEmpty() || path.isEmpty() || r.find(id) != null || r.installations.size() >= MAX_INSTALLATIONS)
                    return null;
                Installation in = new Installation(id, path, cleanName(MiniJson.str(m, "name", ""), path));
                in.cover = MiniJson.str(m, "cover", "");
                in.profile = MiniJson.str(m, "profile", "");
                in.favorite = MiniJson.bool(m, "favorite", false);
                in.addedAt = Math.max(0, MiniJson.num(m, "addedAt", 0));
                in.lastPlayed = Math.max(0, MiniJson.num(m, "lastPlayed", 0));
                in.playTimeMs = Math.max(0, MiniJson.num(m, "playTimeMs", 0));
                r.installations.add(in);
            }
            String active = MiniJson.str(root, "activeId", "");
            r.activeId = r.find(active) != null ? active : "";
            return r;
        } catch (IllegalArgumentException e) {
            return null;
        }
    }

    String toJson() {
        StringBuilder out = new StringBuilder();
        out.append("{\n  \"schemaVersion\": ").append(SCHEMA).append(",\n  \"activeId\": ")
                .append(MiniJson.quote(activeId)).append(",\n  \"installations\": [");
        for (int i = 0; i < installations.size(); i++) {
            Installation in = installations.get(i);
            out.append(i == 0 ? "\n" : ",\n").append("    {\"id\": ").append(MiniJson.quote(in.id))
                    .append(", \"path\": ").append(MiniJson.quote(in.path))
                    .append(", \"name\": ").append(MiniJson.quote(in.name))
                    .append(", \"cover\": ").append(MiniJson.quote(in.cover))
                    .append(", \"profile\": ").append(MiniJson.quote(in.profile))
                    .append(", \"favorite\": ").append(in.favorite)
                    .append(", \"addedAt\": ").append(in.addedAt)
                    .append(", \"lastPlayed\": ").append(in.lastPlayed)
                    .append(", \"playTimeMs\": ").append(in.playTimeMs).append('}');
        }
        return out.append(installations.isEmpty() ? "]\n}\n" : "\n  ]\n}\n").toString();
    }

    // ---- the list -----------------------------------------------------------------------------------------------

    Installation find(String id) {
        if (id == null)
            return null;
        for (Installation in : installations)
            if (in.id.equals(id))
                return in;
        return null;
    }

    Installation byPath(String path) {
        String c = canonical(path);
        for (Installation in : installations)
            if (in.path.equals(c))
                return in;
        return null;
    }

    Installation active() {
        return find(activeId);
    }

    /** A folder added (canonical path), or the one already there for it; null for an empty path or a full list. */
    Installation add(String path, String name, Ids ids, long now) {
        String c = canonical(path);
        if (c.isEmpty())
            return null;
        Installation there = byPath(c);
        if (there != null)
            return there;
        if (installations.size() >= MAX_INSTALLATIONS)
            return null;
        String id;
        do {
            id = ids.next();
        } while (id == null || id.isEmpty() || find(id) != null);
        Installation in = new Installation(id, c, cleanName(name, c));
        in.addedAt = now;
        installations.add(in);
        if (activeId.isEmpty())
            activeId = in.id;
        return in;
    }

    /** Off the list only (the folder stays as it is); the active one moves to the next favourite or the first. */
    boolean remove(String id) {
        Installation in = find(id);
        if (in == null)
            return false;
        installations.remove(in);
        if (id.equals(activeId)) {
            activeId = "";
            for (Installation o : installations)
                if (o.favorite) {
                    activeId = o.id;
                    break;
                }
            if (activeId.isEmpty() && !installations.isEmpty())
                activeId = installations.get(0).id;
        }
        return true;
    }

    boolean setActive(String id) {
        if (find(id) == null)
            return false;
        activeId = id;
        return true;
    }

    /** A folder found again elsewhere (Locate Missing): same id, profile and history, a new path. */
    boolean relocate(String id, String newPath) {
        Installation in = find(id);
        String c = canonical(newPath);
        if (in == null || c.isEmpty())
            return false;
        Installation other = byPath(c);
        if (other != null && other != in)
            return false;
        in.path = c;
        return true;
    }

    /** A launch: the time it started. */
    void markLaunched(String id, long now) {
        Installation in = find(id);
        if (in != null)
            in.lastPlayed = now;
    }

    /** Play time added when the game came back: at most 12 h a session (a phone left on overnight is not play). */
    void addPlayTime(String id, long ms) {
        Installation in = find(id);
        if (in != null && ms > 0)
            in.playTimeMs += Math.min(ms, 12L * 3600 * 1000);
    }

    /** Favourites first, then the most recently played, then the name. */
    List<Installation> sorted() {
        List<Installation> out = new ArrayList<Installation>(installations);
        Collections.sort(out, (a, b) -> {
            if (a.favorite != b.favorite)
                return a.favorite ? -1 : 1;
            if (a.lastPlayed != b.lastPlayed)
                return a.lastPlayed > b.lastPlayed ? -1 : 1;
            return a.name.compareToIgnoreCase(b.name);
        });
        return out;
    }
}
