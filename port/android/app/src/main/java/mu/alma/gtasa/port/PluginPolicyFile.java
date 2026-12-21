package mu.alma.gtasa.port;

import java.io.File;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.TreeMap;
import java.util.TreeSet;

/**
 * v1.1.0 (55) P05: the launcher's side of plugin_policy.h: <game>/.gtaind/plugins.conf, read and decided exactly as
 * the loaders do (the same fixture, tests/fixtures/plugin_policy_cases.txt, runs against both), and written whole
 * (AtomicText). Pure: host-tested.
 */
final class PluginPolicyFile {
    static final String HEADER = "gtaind-plugins 1";
    static final String DIR = ".gtaind", NAME = "plugins.conf";
    static final int MAX_ENTRIES = 4096, MAX_PATH = 1024;

    enum Decision {
        LOAD("allowed"), DISABLED("disabled"), PENDING("pending_approval"), CHANGED("changed_since_approval"),
        SAFE_MODE("safe_mode"), INVALID_POLICY("invalid_policy"), UNREADABLE("unreadable");

        final String wire;

        Decision(String wire) {
            this.wire = wire;
        }
    }

    boolean present, valid, safeMode;
    int ignoredLines;
    /** path -> approved hashes (normally one) */
    final TreeMap<String, TreeSet<String>> approved = new TreeMap<String, TreeSet<String>>();
    final TreeSet<String> disabled = new TreeSet<String>();

    static File fileIn(File gameDir) {
        return new File(new File(gameDir, DIR), NAME);
    }

    /** "./CLEO\\x.cs" -> "cleo/x.cs"; ".." anywhere -> "" (as NormalizeRel) */
    static String normalize(String path) {
        if (path == null)
            return "";
        List<String> parts = new ArrayList<String>();
        for (String part : path.replace('\\', '/').split("/", -1)) {
            if (part.isEmpty() || part.equals("."))
                continue;
            if (part.equals(".."))
                return "";
            parts.add(asciiLower(part));
        }
        String out = String.join("/", parts);
        return out.length() > MAX_PATH ? "" : out;
    }

    // the loaders lower A-Z only (no locale rules)
    static String asciiLower(String s) {
        StringBuilder b = new StringBuilder(s.length());
        for (int i = 0; i < s.length(); i++) {
            char c = s.charAt(i);
            b.append(c >= 'A' && c <= 'Z' ? (char) (c - 'A' + 'a') : c);
        }
        return b.toString();
    }

    static boolean isHex64(String s) {
        if (s.length() != 64)
            return false;
        for (int i = 0; i < 64; i++) {
            char c = s.charAt(i);
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
                return false;
        }
        return true;
    }

    private static String trim(String s) {
        int a = 0, b = s.length();
        while (a < b && (s.charAt(a) == ' ' || s.charAt(a) == '\t' || s.charAt(a) == '\r'))
            a++;
        while (b > a && (s.charAt(b - 1) == ' ' || s.charAt(b - 1) == '\t' || s.charAt(b - 1) == '\r'))
            b--;
        return s.substring(a, b);
    }

    /** text: the file's content, or null when there is no file */
    static PluginPolicyFile parse(String text) {
        PluginPolicyFile p = new PluginPolicyFile();
        p.present = text != null;
        if (text == null)
            return p;
        String[] lines = text.split("\n", -1);
        if (lines.length == 0 || !trim(lines[0]).equals(HEADER))
            return p;
        p.valid = true;
        int approvals = 0;
        for (int i = 1; i < lines.length; i++) {
            String line = trim(lines[i]);
            if (line.isEmpty() || line.startsWith("#"))
                continue;
            if (line.startsWith("approve ")) {
                String rest = trim(line.substring(8));
                int space = rest.indexOf(' ');
                String sha = asciiLower(space < 0 ? rest : rest.substring(0, space));
                String path = space < 0 ? "" : normalize(trim(rest.substring(space + 1)));
                if (!isHex64(sha) || path.isEmpty() || approvals >= MAX_ENTRIES) {
                    p.ignoredLines++;
                    continue;
                }
                approvals++;
                p.approved.computeIfAbsent(path, k -> new TreeSet<String>()).add(sha);
            } else if (line.startsWith("disable ")) {
                String path = normalize(trim(line.substring(8)));
                if (path.isEmpty() || p.disabled.size() >= MAX_ENTRIES) {
                    p.ignoredLines++;
                    continue;
                }
                p.disabled.add(path);
            } else {
                p.ignoredLines++;
            }
        }
        return p;
    }

    static PluginPolicyFile read(File gameDir) {
        File f = fileIn(gameDir);
        return parse(f.isFile() ? AtomicText.read(f) : null);
    }

    /** sha: the file's hash, or null when it could not be read */
    Decision decide(String rel, String sha) {
        if (safeMode)
            return Decision.SAFE_MODE;
        if (!present)
            return Decision.LOAD;
        if (!valid)
            return Decision.INVALID_POLICY;
        String path = normalize(rel);
        if (disabled.contains(path))
            return Decision.DISABLED;
        if (sha == null)
            return Decision.UNREADABLE;
        TreeSet<String> hashes = approved.get(path);
        if (hashes == null)
            return Decision.PENDING;
        return hashes.contains(sha) ? Decision.LOAD : Decision.CHANGED;
    }

    /** approves these bytes of the file (any older approval of the path is replaced) */
    void approve(String rel, String sha) {
        String path = normalize(rel);
        if (path.isEmpty() || sha == null || !isHex64(sha))
            return;
        TreeSet<String> one = new TreeSet<String>();
        one.add(sha);
        approved.put(path, one);
        present = true;
        valid = true;
    }

    void setDisabled(String rel, boolean off) {
        String path = normalize(rel);
        if (path.isEmpty())
            return;
        if (off)
            disabled.add(path);
        else
            disabled.remove(path);
        present = true;
        valid = true;
    }

    String toText() {
        StringBuilder out = new StringBuilder(HEADER).append('\n');
        out.append("# GTA IND launcher Plugin Manager: approve <sha256> <path> | disable <path>\n");
        for (String path : approved.keySet())
            for (String sha : approved.get(path))
                out.append("approve ").append(sha).append(' ').append(path).append('\n');
        for (String path : disabled)
            out.append("disable ").append(path).append('\n');
        return out.toString();
    }

    boolean write(File gameDir) {
        return AtomicText.write(fileIn(gameDir), toText());
    }

    List<String> approvedPaths() {
        return Collections.unmodifiableList(new ArrayList<String>(approved.keySet()));
    }

    static String describe(Decision d) {
        switch (d) {
            case LOAD: return "Diizinkan";
            case DISABLED: return "Nonaktif";
            case PENDING: return "Menunggu izin";
            case CHANGED: return "Berubah sejak diizinkan";
            case SAFE_MODE: return "Safe Mode";
            case INVALID_POLICY: return "plugins.conf rusak";
            default: return "Tidak bisa dibaca";
        }
    }
}
