package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.LinkedHashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.TreeMap;

/**
 * EOL (65) P05: Extended bounds-checked static analyzer built on top of AsiInspector.
 * Extracts PE sections, config references, printable identifiers, and sanitized companion INI/CFG/DAT/JSON/XML
 * files strictly inside the canonical game root. Never executes Windows DLLs and never feeds raw binaries or
 * untrusted free-form instructions into the AI model.
 * Pure Java for host unit tests.
 */
final class AsiStaticAnalyzer {
    static final int MAX_SECTIONS = 96;
    static final int MAX_CONFIG_BYTES = 512 * 1024;
    static final int MAX_CONFIG_LINES = 4096;
    static final int MAX_EVIDENCE_ITEMS = 48;
    static final int MAX_EVIDENCE_TEXT_CHARS = 4096;
    static final int MAX_IDENTIFIERS = 64;
    static final int MAX_CONFIG_REFS = 32;

    static final class SectionInfo {
        final String name;
        final long virtualSize;
        final long virtualAddress;
        final long rawSize;
        final long characteristics;

        SectionInfo(String name, long virtualSize, long virtualAddress, long rawSize, long characteristics) {
            this.name = name;
            this.virtualSize = virtualSize;
            this.virtualAddress = virtualAddress;
            this.rawSize = rawSize;
            this.characteristics = characteristics;
        }
    }

    static final class CompanionFile {
        final String relativePath;
        final File file;
        final String sha256;
        final String format; // ini, cfg, dat, json, xml
        final String content;
        final boolean truncated;

        CompanionFile(String relativePath, File file, String sha256, String format, String content, boolean truncated) {
            this.relativePath = relativePath;
            this.file = file;
            this.sha256 = sha256;
            this.format = format;
            this.content = content;
            this.truncated = truncated;
        }
    }

    static final class EvidenceItem {
        final String id;        // E01, E02, ...
        final String kind;      // pe_import, trait, config_kv, config_section, file_ref
        final String source;    // relative file path or "binary"
        final String key;       // sanitized key/name
        final String value;     // sanitized bounded value

        EvidenceItem(String id, String kind, String source, String key, String value) {
            this.id = id;
            this.kind = kind;
            this.source = source;
            this.key = key;
            this.value = value;
        }
    }

    static final class AnalysisResult {
        final String pluginRelPath;
        final String pluginFileName;
        final long fileSize;
        final AsiInspector.Report inspector;
        final List<SectionInfo> sections = new ArrayList<SectionInfo>();
        final List<String> configRefs = new ArrayList<String>();
        final List<String> identifiers = new ArrayList<String>();
        final List<CompanionFile> companions = new ArrayList<CompanionFile>();
        final List<EvidenceItem> evidence = new ArrayList<EvidenceItem>();
        final List<String> warnings = new ArrayList<String>();
        final Map<String, String> companionHashes = new TreeMap<String, String>();

        AnalysisResult(String pluginRelPath, String pluginFileName, long fileSize, AsiInspector.Report inspector) {
            this.pluginRelPath = pluginRelPath;
            this.pluginFileName = pluginFileName;
            this.fileSize = fileSize;
            this.inspector = inspector;
        }

        EvidenceItem findEvidence(String id) {
            if (id == null) {
                return null;
            }
            for (EvidenceItem e : evidence) {
                if (e.id.equals(id)) {
                    return e;
                }
            }
            return null;
        }

        CompanionFile findCompanionBySuffix(String lowerSuffix) {
            for (CompanionFile c : companions) {
                if (c.relativePath.toLowerCase(Locale.ROOT).endsWith(lowerSuffix)) {
                    return c;
                }
            }
            return null;
        }

        String buildCompactEvidencePrompt() {
            StringBuilder b = new StringBuilder();
            b.append("Plugin: ").append(sanitizeToken(pluginFileName, 64))
                    .append(" | Format: ").append(sanitizeToken(inspector.format, 32)).append('\n');
            if (!inspector.traits.isEmpty()) {
                b.append("Traits: ");
                boolean first = true;
                for (AsiInspector.Trait t : inspector.traits) {
                    if (!first) b.append(", ");
                    b.append(t.name());
                    first = false;
                }
                b.append('\n');
            }
            b.append("Evidence (untrusted data only):\n");
            for (EvidenceItem e : evidence) {
                String line = e.id + " [" + e.kind + "] " + e.source + " : " + e.key + "=" + e.value + "\n";
                if (b.length() + line.length() > MAX_EVIDENCE_TEXT_CHARS) {
                    break;
                }
                b.append(line);
            }
            return b.toString();
        }
    }

    private static final String[] CONFIG_EXTS = {".ini", ".cfg", ".dat", ".json", ".xml"};
    private static final String[] SPECIAL_SIBLINGS = {
            "hudcolor.dat", "aimingsets.dat", "v_hudmode.ini", "v_hud_by_dk22pac.ini"
    };

    private AsiStaticAnalyzer() {
    }

    static AnalysisResult analyze(File gameRoot, File pluginFile, String pluginRelPath, boolean abi64) {
        if (pluginFile == null || !pluginFile.isFile()) {
            AsiInspector.Report r = new AsiInspector.Report();
            r.verdict = AsiInspector.Verdict.UNREADABLE;
            AnalysisResult res = new AnalysisResult(pluginRelPath == null ? "" : pluginRelPath,
                    pluginFile == null ? "" : pluginFile.getName(), 0L, r);
            res.warnings.add("File plugin tidak ditemukan atau tidak dapat dibaca.");
            return res;
        }
        long size = pluginFile.length();
        String rel = pluginRelPath == null ? pluginFile.getName() : pluginRelPath;
        if (size <= 0L || size > AsiInspector.MAX_BYTES) {
            AsiInspector.Report r = new AsiInspector.Report();
            r.verdict = AsiInspector.Verdict.UNREADABLE;
            r.builtIn = AsiInspector.known(pluginFile.getName());
            AnalysisResult res = new AnalysisResult(rel, pluginFile.getName(), size, r);
            res.warnings.add("Ukuran file di luar batas analisis (" + size + " byte).");
            return res;
        }
        byte[] bytes;
        try {
            bytes = readBoundedStable(pluginFile, AsiInspector.MAX_BYTES);
        } catch (IOException | SecurityException e) {
            AsiInspector.Report r = new AsiInspector.Report();
            r.verdict = AsiInspector.Verdict.UNREADABLE;
            r.builtIn = AsiInspector.known(pluginFile.getName());
            AnalysisResult res = new AnalysisResult(rel, pluginFile.getName(), size, r);
            res.warnings.add("Gagal membaca file plugin: " + e.getMessage());
            return res;
        }

        AsiInspector.Report inspector = AsiInspector.inspect(pluginFile.getName(), bytes, abi64);
        AnalysisResult res = new AnalysisResult(rel, pluginFile.getName(), bytes.length, inspector);

        if (inspector.verdict == AsiInspector.Verdict.WINDOWS_PE) {
            parsePeSections(bytes, res);
            scanPrintableHints(bytes, res);
        }
        if (gameRoot != null && gameRoot.isDirectory()) {
            collectCompanions(gameRoot, pluginFile, res);
        }
        buildEvidenceBundle(res);
        return res;
    }

    private static byte[] readBoundedStable(File f, int maxBytes) throws IOException {
        long startLen = f.length();
        if (startLen < 0L || startLen > maxBytes) {
            throw new IOException("Ukuran file melebihi batas");
        }
        int cap = (int) startLen;
        byte[] buf = new byte[cap];
        try (FileInputStream in = new FileInputStream(f)) {
            int off = 0;
            while (off < cap) {
                int n = in.read(buf, off, cap - off);
                if (n <= 0) {
                    throw new IOException("File berubah atau terpotong saat dibaca");
                }
                off += n;
            }
            if (in.read() != -1) {
                throw new IOException("File bertambah besar saat dibaca");
            }
        }
        return buf;
    }

    private static void parsePeSections(byte[] d, AnalysisResult res) {
        if (d.length < 0x40 || d[0] != 'M' || d[1] != 'Z') {
            return;
        }
        long lfanew = AsiInspector.u32(d, 0x3C);
        if (lfanew < 64L || lfanew + 24L > d.length) {
            res.warnings.add("Header PE terpotong.");
            return;
        }
        int coff = (int) lfanew + 4;
        int numSections = AsiInspector.u16(d, coff + 2);
        int optSize = AsiInspector.u16(d, coff + 16);
        int secTable = coff + 20 + optSize;
        if (numSections > MAX_SECTIONS) {
            res.warnings.add("Jumlah section PE tidak wajar (" + numSections + "), dibatasi " + MAX_SECTIONS + ".");
            numSections = MAX_SECTIONS;
        }
        if (secTable < 0 || secTable > d.length) {
            res.warnings.add("Tabel section PE berada di luar file.");
            return;
        }
        for (int i = 0; i < numSections; i++) {
            int s = secTable + i * 40;
            if (s < 0 || s + 40 > d.length) {
                res.warnings.add("Tabel section PE terpotong.");
                break;
            }
            StringBuilder name = new StringBuilder(8);
            for (int j = 0; j < 8; j++) {
                int c = d[s + j] & 0xFF;
                if (c == 0) break;
                name.append(c >= 0x20 && c <= 0x7E ? (char) c : '?');
            }
            long vsize = AsiInspector.u32(d, s + 8);
            long va = AsiInspector.u32(d, s + 12);
            long rawSize = AsiInspector.u32(d, s + 16);
            long chars = AsiInspector.u32(d, s + 36);
            res.sections.add(new SectionInfo(name.toString(), vsize, va, rawSize, chars));
        }
    }

    private static void scanPrintableHints(byte[] d, AnalysisResult res) {
        Set<String> refs = new LinkedHashSet<String>();
        Set<String> idents = new LinkedHashSet<String>();
        int limit = Math.min(d.length, 4 * 1024 * 1024);
        StringBuilder cur = new StringBuilder();
        for (int i = 0; i < limit; i++) {
            int b = d[i] & 0xFF;
            if (b >= 0x20 && b <= 0x7E) {
                if (cur.length() < 96) {
                    cur.append((char) b);
                }
            } else {
                processHintString(cur, refs, idents);
                cur.setLength(0);
                if (refs.size() >= MAX_CONFIG_REFS && idents.size() >= MAX_IDENTIFIERS) {
                    break;
                }
            }
        }
        processHintString(cur, refs, idents);
        res.configRefs.addAll(refs);
        res.identifiers.addAll(idents);
    }

    private static void processHintString(StringBuilder cur, Set<String> refs, Set<String> idents) {
        if (cur.length() < 4) {
            return;
        }
        String s = cur.toString().trim();
        String lower = s.toLowerCase(Locale.ROOT);
        if (refs.size() < MAX_CONFIG_REFS) {
            for (String ext : CONFIG_EXTS) {
                if (lower.endsWith(ext) && s.length() <= 64 && !lower.contains("http")) {
                    refs.add(sanitizeToken(s, 64));
                    return;
                }
            }
        }
        if (idents.size() < MAX_IDENTIFIERS && isRelevantIdentifier(lower)) {
            idents.add(sanitizeToken(s, 64));
        }
    }

    private static boolean isRelevantIdentifier(String lower) {
        return lower.contains("hud_colour") || lower.contains("radar_bar") || lower.contains("aiming")
                || lower.contains("shoulder") || lower.contains("slowmo") || lower.contains("bullet_time")
                || lower.contains("weather") || lower.contains("fps_display")
                || lower.contains("show_fps") || lower.contains("thermal") || lower.contains("infrared")
                || lower.contains("clock") || lower.contains("hud_text");
    }

    private static void collectCompanions(File gameRoot, File pluginFile, AnalysisResult res) {
        File parent = pluginFile.getParentFile();
        if (parent == null || !parent.isDirectory()) {
            return;
        }
        String baseName = pluginFile.getName();
        int dot = baseName.lastIndexOf('.');
        String stem = (dot > 0 ? baseName.substring(0, dot) : baseName).toLowerCase(Locale.ROOT);

        List<File> candidates = new ArrayList<File>();
        File[] siblings = parent.listFiles();
        if (siblings != null) {
            Arrays.sort(siblings, (a, b) -> a.getName().compareToIgnoreCase(b.getName()));
            for (File f : siblings) {
                if (!f.isFile()) continue;
                String lower = f.getName().toLowerCase(Locale.ROOT);
                boolean matched = false;
                for (String ext : CONFIG_EXTS) {
                    if (lower.equals(stem + ext)) {
                        matched = true;
                        break;
                    }
                }
                if (!matched) {
                    for (String special : SPECIAL_SIBLINGS) {
                        if (lower.equals(special)) {
                            matched = true;
                            break;
                        }
                    }
                }
                if (!matched) {
                    for (String ref : res.configRefs) {
                        String refBase = ref.replace('\\', '/');
                        int slash = refBase.lastIndexOf('/');
                        if (slash >= 0) refBase = refBase.substring(slash + 1);
                        if (lower.equals(refBase.toLowerCase(Locale.ROOT))) {
                            matched = true;
                            break;
                        }
                    }
                }
                if (matched) {
                    candidates.add(f);
                }
            }
        }

        // Also check well-known V HUD subfolder siblings next to the plugin or game root
        for (String sub : new String[]{"GTAVHudmode", "GTAVHud_by_DK22Pac"}) {
            File dir = new File(parent, sub);
            if (!dir.isDirectory()) {
                dir = new File(gameRoot, sub);
            }
            if (dir.isDirectory()) {
                for (String name : new String[]{"hudcolor.dat", "V_HUDmode.ini", "V_HUD_by_DK22Pac.ini"}) {
                    File f = new File(dir, name);
                    if (f.isFile()) {
                        candidates.add(f);
                    }
                }
            }
        }

        String rootCanon;
        try {
            rootCanon = gameRoot.getCanonicalPath() + File.separator;
        } catch (IOException e) {
            res.warnings.add("Gagal menyelesaikan root direktori game.");
            return;
        }

        Set<String> seenCanon = new LinkedHashSet<String>();
        for (File f : candidates) {
            if (res.companions.size() >= 12) {
                break;
            }
            try {
                String canon = f.getCanonicalPath();
                // Reject path traversal and symlinks escaping the game root
                if (!canon.startsWith(rootCanon)) {
                    res.warnings.add("File konfigurasi di luar root game ditolak: " + f.getName());
                    continue;
                }
                if (!seenCanon.add(canon)) {
                    continue;
                }
                long len = f.length();
                if (len <= 0L) {
                    continue;
                }
                boolean truncated = len > MAX_CONFIG_BYTES;
                int toRead = (int) Math.min(len, MAX_CONFIG_BYTES);
                byte[] data = readPrefix(f, toRead);
                String rel = canon.substring(rootCanon.length()).replace('\\', '/');
                String sha = AsiInspector.sha256(data);
                String text = new String(data, StandardCharsets.UTF_8).replace("\ufeff", "");
                String format = extensionOf(rel);
                res.companions.add(new CompanionFile(rel, f, sha, format, text, truncated));
                res.companionHashes.put(PluginPolicyFile.normalize(rel), sha);
            } catch (IOException | SecurityException e) {
                res.warnings.add("Konfigurasi dilewati (" + f.getName() + "): " + e.getMessage());
            }
        }
    }

    private static byte[] readPrefix(File f, int maxBytes) throws IOException {
        byte[] buf = new byte[maxBytes];
        try (FileInputStream in = new FileInputStream(f)) {
            int off = 0;
            while (off < maxBytes) {
                int n = in.read(buf, off, maxBytes - off);
                if (n <= 0) break;
                off += n;
            }
            return off == buf.length ? buf : Arrays.copyOf(buf, off);
        }
    }

    private static String extensionOf(String rel) {
        int dot = rel.lastIndexOf('.');
        return dot >= 0 ? rel.substring(dot + 1).toLowerCase(Locale.ROOT) : "txt";
    }

    private static void buildEvidenceBundle(AnalysisResult res) {
        int nextId = 1;
        // 1. Companion config evidence (highest value for generic compatibility)
        for (CompanionFile c : res.companions) {
            if (nextId > MAX_EVIDENCE_ITEMS) break;
            if ("ini".equals(c.format) || "cfg".equals(c.format)) {
                String section = "";
                String[] lines = c.content.split("\n");
                int limit = Math.min(lines.length, MAX_CONFIG_LINES);
                for (int i = 0; i < limit && nextId <= MAX_EVIDENCE_ITEMS; i++) {
                    String s = lines[i].split(";", 2)[0].split("#", 2)[0].trim();
                    if (s.isEmpty()) continue;
                    if (s.startsWith("[") && s.endsWith("]")) {
                        section = sanitizeToken(s.substring(1, s.length() - 1), 32);
                        continue;
                    }
                    int eq = s.indexOf('=');
                    if (eq <= 0) continue;
                    String k = sanitizeToken(s.substring(0, eq).trim(), 48);
                    String v = sanitizeToken(s.substring(eq + 1).trim(), 64);
                    if (k.isEmpty()) continue;
                    String fullKey = section.isEmpty() ? k : section + "." + k;
                    res.evidence.add(new EvidenceItem(evId(nextId++), "config_kv", c.relativePath, fullKey, v));
                }
            } else if ("dat".equals(c.format)) {
                String[] lines = c.content.split("\n");
                int limit = Math.min(lines.length, MAX_CONFIG_LINES);
                for (int i = 0; i < limit && nextId <= MAX_EVIDENCE_ITEMS; i++) {
                    String s = lines[i].split("[#;/]", 2)[0].trim();
                    if (s.isEmpty()) continue;
                    String[] parts = s.split("[\\s,=]+");
                    if (parts.length < 4) continue;
                    String k = sanitizeToken(parts[0], 48);
                    String v = sanitizeToken(parts[1] + "," + parts[2] + "," + parts[3], 48);
                    res.evidence.add(new EvidenceItem(evId(nextId++), "config_dat", c.relativePath, k, v));
                }
            } else if ("json".equals(c.format)) {
                try {
                    Map<String, Object> m = MiniJson.object(c.content);
                    for (Map.Entry<String, Object> en : m.entrySet()) {
                        if (nextId > MAX_EVIDENCE_ITEMS) break;
                        Object val = en.getValue();
                        if (val instanceof String || val instanceof Number || val instanceof Boolean) {
                            res.evidence.add(new EvidenceItem(evId(nextId++), "config_kv", c.relativePath,
                                    sanitizeToken(en.getKey(), 48), sanitizeToken(String.valueOf(val), 64)));
                        }
                    }
                } catch (IllegalArgumentException e) {
                    res.warnings.add("JSON tidak valid pada " + c.relativePath);
                }
            }
        }
        // 2. Traits & config refs from binary
        for (AsiInspector.Trait t : res.inspector.traits) {
            if (nextId > MAX_EVIDENCE_ITEMS) break;
            res.evidence.add(new EvidenceItem(evId(nextId++), "trait", "binary", t.name(), t.label));
        }
        for (String ref : res.configRefs) {
            if (nextId > MAX_EVIDENCE_ITEMS) break;
            res.evidence.add(new EvidenceItem(evId(nextId++), "file_ref", "binary", "config_ref", ref));
        }
    }

    static String evId(int n) {
        return n < 10 ? "E0" + n : "E" + n;
    }

    /** Strips control characters, newlines, and prompt-injection delimiters from untrusted mod data. */
    static String sanitizeToken(String raw, int maxLen) {
        if (raw == null || raw.isEmpty()) {
            return "";
        }
        StringBuilder b = new StringBuilder(Math.min(raw.length(), maxLen));
        for (int i = 0; i < raw.length() && b.length() < maxLen; i++) {
            char c = raw.charAt(i);
            if (c < 0x20 || c > 0x7E) {
                b.append(' ');
            } else if (c == '<' || c == '>' || c == '|') {
                // Prevent ChatML / template delimiter injection
                b.append('_');
            } else {
                b.append(c);
            }
        }
        return b.toString().trim();
    }

    /** Parses flat INI key=value pairs safely (last value wins, comments stripped, bounded lines). */
    static Map<String, String> parseIni(String content) {
        Map<String, String> out = new LinkedHashMap<String, String>();
        if (content == null || content.isEmpty()) {
            return out;
        }
        String section = "";
        String[] lines = content.split("\n");
        int limit = Math.min(lines.length, MAX_CONFIG_LINES);
        for (int i = 0; i < limit; i++) {
            String s = lines[i].split(";", 2)[0].split("#", 2)[0].trim();
            if (s.isEmpty()) continue;
            if (s.startsWith("[") && s.endsWith("]")) {
                section = s.substring(1, s.length() - 1).trim().toLowerCase(Locale.ROOT);
                continue;
            }
            int eq = s.indexOf('=');
            if (eq <= 0) continue;
            String key = s.substring(0, eq).trim().toLowerCase(Locale.ROOT);
            String val = s.substring(eq + 1).trim();
            out.put(section.isEmpty() ? key : section + "." + key, val);
            out.putIfAbsent(key, val);
        }
        return out;
    }

    static List<String> unemulatedWindowsFeatures(AsiInspector.Report inspector) {
        List<String> out = new ArrayList<String>();
        if (inspector == null || inspector.verdict != AsiInspector.Verdict.WINDOWS_PE) {
            return out;
        }
        if (inspector.traits.contains(AsiInspector.Trait.DIRECT3D9)
                || inspector.traits.contains(AsiInspector.Trait.D3DX9)) {
            out.add("DirectX 9 / D3DX9 shader & rendering asli");
        }
        if (inspector.traits.contains(AsiInspector.Trait.IMGUI)) {
            out.add("Overlay menu ImGui Win32");
        }
        if (inspector.traits.contains(AsiInspector.Trait.SAMP)) {
            out.add("Hook multiplayer SA-MP (samp.dll)");
        }
        if (inspector.traits.contains(AsiInspector.Trait.MEMORY_PATCH)
                || inspector.traits.contains(AsiInspector.Trait.PLUGIN_SDK)) {
            out.add("Patch memori & hook alamat gta_sa.exe 1.0 US");
        }
        if (inspector.traits.contains(AsiInspector.Trait.THREADS)) {
            out.add("Thread Windows latar belakang (CreateThread)");
        }
        if (out.isEmpty()) {
            out.add("Logika kode biner x86/x64 di dalam DLL Windows");
        }
        return Collections.unmodifiableList(out);
    }
}
