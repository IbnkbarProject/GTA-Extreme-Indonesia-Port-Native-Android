package mu.alma.gtasa.port;

import java.io.File;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Map;
import java.util.TreeMap;

/**
 * EOL (65) P13: Persistent compatibility cache & approved runtime profile store, isolated per installation.
 * Cache entries are invalidated automatically if ASI SHA-256, companion hashes, installationId, game data
 * identity, database version, schema version, engine API version, ABI, modelId, or modelRevision changes.
 * Approved runtime profiles live separately from the AI cache and keep working deterministically even after
 * the user deletes the AI model. Never modifies original mod files.
 * Pure Java for host unit tests.
 */
final class AsiCompatibilityCache {
    static final String RUNTIME_PROFILES_FILE = ".gtaind/asi_profiles.json";
    static final String ACTIVE_WIRE_FILE = "active_runtime.prof";
    static final String SESSION_PROFILES_FILE = ".gtaind/asi_session_profiles.txt";
    static final String HISTORY_FILE = "analysis_history.tsv";
    static final int MAX_HISTORY_LINES = 100;

    private final AsiAiStorage storage;

    AsiCompatibilityCache(AsiAiStorage storage) {
        this.storage = storage;
    }

    static String computeCacheKey(String installationId,
                                  String gameDataIdentity,
                                  String abi,
                                  String asiSha256,
                                  Map<String, String> companionHashes,
                                  String modelId,
                                  String modelRevision,
                                  String analysisConfigHash) {
        StringBuilder b = new StringBuilder();
        b.append("install=").append(nullSafe(installationId)).append('\n');
        b.append("gamedata=").append(nullSafe(gameDataIdentity)).append('\n');
        b.append("abi=").append(nullSafe(abi)).append('\n');
        b.append("db=").append(AsiCapabilitiesGen.DB_VERSION).append('\n');
        b.append("schema=").append(AsiProfileSpec.SCHEMA_VERSION).append('\n');
        b.append("api=").append(AsiCapabilitiesGen.ENGINE_API_VERSION).append('\n');
        b.append("asi=").append(nullSafe(asiSha256)).append('\n');
        b.append("model=").append(nullSafe(modelId)).append('@').append(nullSafe(modelRevision)).append('\n');
        b.append("cfg=").append(nullSafe(analysisConfigHash)).append('\n');
        if (companionHashes != null) {
            TreeMap<String, String> sorted = new TreeMap<String, String>(companionHashes);
            for (Map.Entry<String, String> e : sorted.entrySet()) {
                b.append("cmp=").append(PluginPolicyFile.normalize(e.getKey()))
                        .append(':').append(nullSafe(e.getValue())).append('\n');
            }
        }
        return AsiInspector.sha256(b.toString().getBytes(StandardCharsets.UTF_8));
    }

    static String gameDataIdentity(File gameDir) {
        if (gameDir == null) {
            return "";
        }
        try {
            String canon = gameDir.getCanonicalPath();
            File gtaDat = new File(new File(gameDir, "data"), "gta.dat");
            if (!gtaDat.isFile()) {
                gtaDat = new File(new File(gameDir, "DATA"), "GTA.DAT");
            }
            long len = gtaDat.isFile() ? gtaDat.length() : -1L;
            return canon + "|gta.dat:" + len;
        } catch (Exception e) {
            return gameDir.getAbsolutePath();
        }
    }

    private File cacheFile(String installationId, String cacheKey) {
        return new File(storage.installationCacheDir(installationId),
                AsiAiStorage.safeSegment(cacheKey) + ".json");
    }

    boolean putCached(String installationId, String cacheKey, AsiProfileSpec spec) {
        if (cacheKey == null || cacheKey.isEmpty() || spec == null) {
            return false;
        }
        storage.ensureDirs();
        boolean ok = AtomicText.write(cacheFile(installationId, cacheKey), spec.toJson());
        if (ok) {
            appendHistory(installationId, spec);
        }
        return ok;
    }

    AsiProfileSpec getCached(String installationId, String cacheKey) {
        if (cacheKey == null || cacheKey.isEmpty()) {
            return null;
        }
        File f = cacheFile(installationId, cacheKey);
        if (!f.isFile()) {
            return null;
        }
        AsiProfileSpec spec = AsiProfileSpec.fromJson(AtomicText.read(f));
        if (spec == null || !installationId.equals(spec.installationId)) {
            return null;
        }
        return spec;
    }

    // ---- Approved runtime profiles (stored per game installation, independent of AI model files) ----

    static File approvedProfilesFile(File gameDir) {
        return new File(gameDir, RUNTIME_PROFILES_FILE);
    }

    @SuppressWarnings("unchecked")
    List<AsiProfileSpec> loadApprovedProfiles(File gameDir, String installationId) {
        List<AsiProfileSpec> out = new ArrayList<AsiProfileSpec>();
        if (gameDir == null) {
            return out;
        }
        String text = AtomicText.read(approvedProfilesFile(gameDir));
        if (text == null || text.isEmpty()) {
            return out;
        }
        for (String block : text.split("\n---PROFILE---\n")) {
            String trimmed = block.trim();
            if (trimmed.isEmpty()) continue;
            AsiProfileSpec spec = AsiProfileSpec.fromJson(trimmed);
            if (spec == null) continue;
            // Strictly isolate profiles per installation
            if (installationId != null && !installationId.isEmpty()
                    && !installationId.equals(spec.installationId)) {
                continue;
            }
            out.add(spec);
        }
        return out;
    }

    boolean saveApprovedProfiles(File gameDir, List<AsiProfileSpec> profiles) {
        if (gameDir == null) {
            return false;
        }
        StringBuilder b = new StringBuilder();
        for (int i = 0; i < profiles.size(); i++) {
            if (i > 0) b.append("\n---PROFILE---\n");
            b.append(profiles.get(i).toJson());
        }
        return AtomicText.write(approvedProfilesFile(gameDir), b.toString());
    }

    boolean upsertApprovedProfile(File gameDir, String installationId, AsiProfileSpec spec) {
        if (gameDir == null || spec == null) {
            return false;
        }
        spec.installationId = installationId == null ? "" : installationId;
        List<AsiProfileSpec> all = loadApprovedProfiles(gameDir, installationId);
        List<AsiProfileSpec> next = new ArrayList<AsiProfileSpec>();
        for (AsiProfileSpec existing : all) {
            if (!existing.profileId.equals(spec.profileId)) {
                next.add(existing);
            }
        }
        next.add(spec);
        return saveApprovedProfiles(gameDir, next);
    }

    boolean removeApprovedProfile(File gameDir, String installationId, String profileId) {
        if (gameDir == null || profileId == null) {
            return false;
        }
        List<AsiProfileSpec> all = loadApprovedProfiles(gameDir, installationId);
        List<AsiProfileSpec> next = new ArrayList<AsiProfileSpec>();
        boolean removed = false;
        for (AsiProfileSpec existing : all) {
            if (existing.profileId.equals(profileId)) {
                removed = true;
            } else {
                next.add(existing);
            }
        }
        return removed && saveApprovedProfiles(gameDir, next);
    }

    boolean disableLastApprovedProfile(File gameDir, String installationId) {
        List<AsiProfileSpec> all = loadApprovedProfiles(gameDir, installationId);
        for (int i = all.size() - 1; i >= 0; i--) {
            if (all.get(i).approved) {
                all.get(i).approved = false;
                all.get(i).status = AsiProfileSpec.Status.PROFILE_VALID;
                return saveApprovedProfiles(gameDir, all);
            }
        }
        return false;
    }

    /**
     * Validates that an approved profile still matches the real ASI file and every companion config on disk.
     * Prevents stale or cross-installation profiles from executing.
     */
    static boolean isStillValidOnDisk(File gameDir, String installationId, AsiProfileSpec spec) {
        if (gameDir == null || spec == null || !spec.approved || spec.bindings.isEmpty()) {
            return false;
        }
        if (installationId != null && !installationId.isEmpty()
                && !installationId.equals(spec.installationId)) {
            return false;
        }
        if ("adapter".equals(spec.origin)) {
            return false; // official hash-pinned adapters run through their dedicated switches
        }
        File pluginFile = new File(gameDir, spec.pluginRelPath);
        if (!pluginFile.isFile()) {
            return false;
        }
        String currentAsiSha = AsiModelDownloader.computeSha256Streaming(pluginFile);
        if (currentAsiSha.isEmpty() || !currentAsiSha.equalsIgnoreCase(spec.pluginSha256)) {
            return false;
        }
        for (Map.Entry<String, String> e : spec.companionHashes.entrySet()) {
            File cfg = new File(gameDir, e.getKey());
            if (!cfg.isFile()) {
                return false;
            }
            String actualSha = AsiModelDownloader.computeSha256Streaming(cfg);
            if (actualSha.isEmpty() || !actualSha.equalsIgnoreCase(e.getValue())) {
                return false;
            }
        }
        return true;
    }

    /**
     * Writes the compact native wire file read by asi_compat_engine.cpp on game start.
     * Returns the absolute file path, or "" if no approved valid profiles apply (e.g. Safe Mode).
     */
    String writeActiveRuntimeWire(File gameDir, String installationId, boolean safeMode, boolean disableProfiles,
                                  PluginPolicyFile policy) {
        File wireFile = new File(storage.installationProfilesDir(installationId), ACTIVE_WIRE_FILE);
        if (safeMode || disableProfiles || gameDir == null) {
            if (wireFile.exists()) wireFile.delete();
            return "";
        }
        List<AsiProfileSpec> all = loadApprovedProfiles(gameDir, installationId);
        StringBuilder wire = new StringBuilder();
        StringBuilder sessionList = new StringBuilder();
        int activeCount = 0;
        for (AsiProfileSpec spec : all) {
            if (!spec.approved) continue;
            if (policy != null && policy.disabled.contains(PluginPolicyFile.normalize(spec.pluginRelPath))) {
                continue;
            }
            if (!isStillValidOnDisk(gameDir, installationId, spec)) {
                continue;
            }
            String block = spec.toNativeWireBlock();
            if (!block.contains("\nbind ")) continue;
            wire.append(block);
            sessionList.append(spec.profileId).append('\t').append(spec.pluginRelPath).append('\n');
            activeCount++;
        }
        if (activeCount == 0) {
            if (wireFile.exists()) wireFile.delete();
            new File(gameDir, SESSION_PROFILES_FILE).delete();
            return "";
        }
        if (!AtomicText.write(wireFile, wire.toString())) {
            return "";
        }
        AtomicText.write(new File(gameDir, SESSION_PROFILES_FILE), sessionList.toString());
        return wireFile.getAbsolutePath();
    }

    static List<String> readLastSessionProfiles(File gameDir) {
        List<String> out = new ArrayList<String>();
        if (gameDir == null) return out;
        String text = AtomicText.read(new File(gameDir, SESSION_PROFILES_FILE));
        if (text == null || text.isEmpty()) return out;
        for (String line : text.split("\n")) {
            String trimmed = line.trim();
            if (!trimmed.isEmpty()) out.add(trimmed);
        }
        return out;
    }

    // ---- Analysis history ----

    private void appendHistory(String installationId, AsiProfileSpec spec) {
        File hist = new File(storage.installationReportsDir(installationId), HISTORY_FILE);
        String existing = AtomicText.read(hist);
        List<String> lines = new ArrayList<String>();
        if (existing != null && !existing.isEmpty()) {
            Collections.addAll(lines, existing.split("\n"));
        }
        String row = spec.createdAtMs + "\t" + clean(spec.pluginRelPath) + "\t"
                + clean(spec.origin) + "\t" + spec.bindings.size() + "\t" + spec.status.name();
        lines.add(row);
        StringBuilder b = new StringBuilder();
        int start = Math.max(0, lines.size() - MAX_HISTORY_LINES);
        for (int i = start; i < lines.size(); i++) {
            if (!lines.get(i).trim().isEmpty()) {
                b.append(lines.get(i)).append('\n');
            }
        }
        AtomicText.write(hist, b.toString());
    }

    List<String> readHistory(String installationId) {
        File hist = new File(storage.installationReportsDir(installationId), HISTORY_FILE);
        String text = AtomicText.read(hist);
        List<String> out = new ArrayList<String>();
        if (text == null || text.isEmpty()) return out;
        for (String line : text.split("\n")) {
            if (!line.trim().isEmpty()) out.add(line);
        }
        Collections.reverse(out);
        return out;
    }

    private static String nullSafe(String s) {
        return s == null ? "" : s;
    }

    private static String clean(String s) {
        return s == null ? "" : s.replace('\t', ' ').replace('\n', ' ').replace('\r', ' ');
    }
}
