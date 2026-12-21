package mu.alma.gtasa.port;

import java.io.File;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Map;

/**
 * v1.1.0 (55) P06: what an installed mod owns (REG-139): &lt;game&gt;/.gtaind/mods/&lt;id&gt;.json, one per mod.
 *
 * The file is never trusted. A manifest whose shape is wrong is not used; an entry whose path is not a clean,
 * game-relative path under CLEO/, moonloader/, modloader/ or scripts/ (or whose hash is not SHA-256) is dropped
 * and reported, and nothing is deleted because of it. Uninstall checks every file again (ModInstaller).
 */
final class ModManifest {
    static final int SCHEMA = 1;
    static final int MAX_FILES = 20000;
    static final String DIR = ".gtaind/mods";
    static final String[] ROOTS = {"cleo", "moonloader", "modloader", "scripts"};

    static final class FileRec {
        final String path, sha;
        final long size;

        FileRec(String path, String sha, long size) {
            this.path = path;
            this.sha = sha;
            this.size = size;
        }
    }

    /** a file this mod replaced, kept under .gtaind/backups/originals/&lt;backup&gt; */
    static final class Backup {
        final String path, backup, sha;

        Backup(String path, String backup, String sha) {
            this.path = path;
            this.backup = backup;
            this.sha = sha;
        }
    }

    String id = "", name = "", source = "", installationId = "";
    long installedAt;
    final List<FileRec> files = new ArrayList<FileRec>();
    final List<Backup> backups = new ArrayList<Backup>();
    /** what was dropped when the file was read */
    final List<String> problems = new ArrayList<String>();

    static File dir(File game) {
        return GameFolder.resolve(game, DIR);
    }

    static File fileOf(File game, String id) {
        return new File(dir(game), id + ".json");
    }

    static boolean validId(String id) {
        if (id == null || id.isEmpty() || id.length() > 64)
            return false;
        for (char c : id.toCharArray())
            if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'))
                return false;
        return true;
    }

    /** a manifest path: clean, unchanged by cleaning, under one of the roots */
    static boolean validPath(String path) {
        String[] why = {""};
        String c = ModInstallPlanner.clean(path, why);
        if (c == null || !c.equals(path) || c.indexOf('/') < 0)
            return false;
        String first = ModInstallPlanner.lower(c.substring(0, c.indexOf('/')));
        for (String r : ROOTS)
            if (r.equals(first))
                return true;
        return false;
    }

    /** null when the text is not a manifest of this id */
    @SuppressWarnings("unchecked")
    static ModManifest parse(String text, String expectedId) {
        Map<String, Object> o;
        try {
            o = MiniJson.object(text);
        } catch (IllegalArgumentException e) {
            return null;
        }
        if (MiniJson.num(o, "schema", -1) != SCHEMA)
            return null;
        ModManifest m = new ModManifest();
        m.id = MiniJson.str(o, "id", "");
        if (!validId(m.id) || (expectedId != null && !m.id.equals(expectedId)))
            return null;
        m.name = MiniJson.str(o, "name", m.id);
        m.source = MiniJson.str(o, "source", "");
        m.installationId = MiniJson.str(o, "installationId", "");
        m.installedAt = MiniJson.num(o, "installedAt", 0);
        Object files = o.get("files"), backups = o.get("backups");
        if (!(files instanceof List) || (backups != null && !(backups instanceof List)))
            return null;
        for (Object f : (List<Object>) files) {
            if (m.files.size() >= MAX_FILES) {
                m.problems.add("terlalu banyak entri");
                break;
            }
            if (!(f instanceof Map)) {
                m.problems.add("entri file rusak");
                continue;
            }
            Map<String, Object> r = (Map<String, Object>) f;
            String path = MiniJson.str(r, "path", ""), sha = MiniJson.str(r, "sha256", "");
            long size = MiniJson.num(r, "size", -1);
            if (!validPath(path) || !PluginPolicyFile.isHex64(sha) || size < 0) {
                m.problems.add("entri file tidak valid: " + clip(path));
                continue;
            }
            m.files.add(new FileRec(path, sha, size));
        }
        if (backups != null)
            for (Object b : (List<Object>) backups) {
                if (!(b instanceof Map)) {
                    m.problems.add("entri cadangan rusak");
                    continue;
                }
                Map<String, Object> r = (Map<String, Object>) b;
                String path = MiniJson.str(r, "path", ""), backup = MiniJson.str(r, "backup", "");
                String sha = MiniJson.str(r, "sha256", "");
                String[] why = {""};
                String cb = ModInstallPlanner.clean(backup, why);
                if (!validPath(path) || cb == null || !cb.equals(backup) || !PluginPolicyFile.isHex64(sha)) {
                    m.problems.add("entri cadangan tidak valid: " + clip(path));
                    continue;
                }
                m.backups.add(new Backup(path, backup, sha));
            }
        return m;
    }

    private static String clip(String s) {
        return s.length() > 80 ? s.substring(0, 80) + "\u2026" : s;
    }

    String toJson() {
        StringBuilder b = new StringBuilder();
        b.append("{\"schema\":").append(SCHEMA).append(",\"id\":").append(MiniJson.quote(id))
                .append(",\"name\":").append(MiniJson.quote(name)).append(",\"source\":").append(MiniJson.quote(source))
                .append(",\"installationId\":").append(MiniJson.quote(installationId))
                .append(",\"installedAt\":").append(installedAt).append(",\"files\":[");
        for (int i = 0; i < files.size(); i++) {
            FileRec f = files.get(i);
            b.append(i == 0 ? "\n" : ",\n").append("{\"path\":").append(MiniJson.quote(f.path))
                    .append(",\"sha256\":\"").append(f.sha).append("\",\"size\":").append(f.size).append('}');
        }
        b.append("],\"backups\":[");
        for (int i = 0; i < backups.size(); i++) {
            Backup k = backups.get(i);
            b.append(i == 0 ? "\n" : ",\n").append("{\"path\":").append(MiniJson.quote(k.path))
                    .append(",\"backup\":").append(MiniJson.quote(k.backup)).append(",\"sha256\":\"").append(k.sha)
                    .append("\"}");
        }
        return b.append("]}\n").toString();
    }

    boolean write(File game) {
        return validId(id) && AtomicText.write(fileOf(game, id), toJson());
    }

    /** every manifest that reads as one; problems gets a line for each that does not */
    static List<ModManifest> readAll(File game, List<String> problems) {
        List<ModManifest> out = new ArrayList<ModManifest>();
        File[] list = dir(game).listFiles();
        if (list == null)
            return out;
        List<File> sorted = new ArrayList<File>();
        Collections.addAll(sorted, list);
        Collections.sort(sorted);
        for (File f : sorted) {
            String n = f.getName();
            if (!f.isFile() || !n.endsWith(".json"))
                continue;
            String id = n.substring(0, n.length() - 5);
            ModManifest m = validId(id) ? parse(AtomicText.read(f), id) : null;
            if (m == null) {
                if (problems != null)
                    problems.add("manifest tidak terbaca: " + n + " (diabaikan, tidak ada file yang dihapus)");
                continue;
            }
            if (problems != null)
                for (String p : m.problems)
                    problems.add(m.name + ": " + p);
            out.add(m);
        }
        return out;
    }
}
