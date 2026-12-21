package mu.alma.gtasa.port;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.TreeMap;

/**
 * EOL (65) P07/P08/P12: Structured compatibility profile produced by the deterministic rule engine
 * (and optionally assisted by local AI). Strictly separates file detection, validation, user approval,
 * native application, and verified runtime proof.
 * Pure Java for host unit tests.
 */
final class AsiProfileSpec {
    static final int SCHEMA_VERSION = 1;

    enum Status {
        DETECTED("Terdeteksi"),
        SCANNED("Dipindai"),
        AI_AVAILABLE("AI Tersedia"),
        AI_ANALYZING("Menganalisis dengan AI"),
        AI_SUGGESTED("Saran AI (belum divalidasi)"),
        PROFILE_VALID("Profil Valid"),
        PROFILE_APPROVED("Profil Disetujui"),
        PROFILE_APPLIED("Profil Diterapkan"),
        RUNTIME_CONFIRMED("Terkonfirmasi Runtime"),
        PARTIAL("Tersedia Sebagian"),
        UNSUPPORTED("Belum Didukung"),
        FAILED("Gagal"),
        PENDING_DEVICE_TEST("Perlu Verifikasi HP");

        final String label;

        Status(String label) {
            this.label = label;
        }
    }

    static final class FeatureBinding {
        final String capabilityId;
        final String handlerId;
        final String evidenceId;
        final String sourceFile;
        final String mapping;
        final String resolvedValue; // deterministically computed from real config, NEVER raw AI value

        FeatureBinding(String capabilityId, String handlerId, String evidenceId, String sourceFile,
                       String mapping, String resolvedValue) {
            this.capabilityId = capabilityId;
            this.handlerId = handlerId;
            this.evidenceId = evidenceId;
            this.sourceFile = sourceFile;
            this.mapping = mapping;
            this.resolvedValue = resolvedValue;
        }
    }

    String profileId = "";
    String installationId = "";
    String pluginRelPath = "";
    String pluginSha256 = "";
    String pluginFormat = "";
    String origin = "deterministic"; // "adapter" | "deterministic" | "ai_assisted"
    String modelId = "";
    String modelRevision = "";
    String category = "UNKNOWN";
    boolean configOnly = true;
    boolean approved;
    Status status = Status.DETECTED;
    String statusReason = "";
    long createdAtMs;
    final Map<String, String> companionHashes = new TreeMap<String, String>();
    final List<FeatureBinding> bindings = new ArrayList<FeatureBinding>();
    final List<String> unsupportedFeatures = new ArrayList<String>();
    final List<String> warnings = new ArrayList<String>();

    String displayKindLabel() {
        if ("adapter".equals(origin)) {
            return "Adapter Native";
        }
        return configOnly ? "Profil Konfigurasi" : "Profil Kompatibilitas";
    }

    /** Compact deterministic wire format consumed by port/linux/platform/asi_compat_engine.h. */
    String toNativeWireBlock() {
        StringBuilder b = new StringBuilder();
        b.append("profile ").append(cleanWire(profileId)).append('\n');
        b.append("plugin ").append(cleanWire(pluginRelPath)).append('\n');
        b.append("origin ").append(cleanWire(origin)).append('\n');
        for (FeatureBinding fb : bindings) {
            if (fb.handlerId == null || fb.handlerId.isEmpty() || "NONE".equals(fb.handlerId)) {
                continue;
            }
            b.append("bind ").append(cleanWire(fb.capabilityId))
                    .append(' ').append(cleanWire(fb.handlerId))
                    .append(' ').append(cleanWire(fb.resolvedValue))
                    .append('\n');
        }
        b.append("end\n");
        return b.toString();
    }

    String toJson() {
        StringBuilder b = new StringBuilder();
        b.append("{\"schema\": ").append(SCHEMA_VERSION)
                .append(", \"profileId\": ").append(MiniJson.quote(profileId))
                .append(", \"installationId\": ").append(MiniJson.quote(installationId))
                .append(", \"pluginRelPath\": ").append(MiniJson.quote(pluginRelPath))
                .append(", \"pluginSha256\": ").append(MiniJson.quote(pluginSha256))
                .append(", \"pluginFormat\": ").append(MiniJson.quote(pluginFormat))
                .append(", \"origin\": ").append(MiniJson.quote(origin))
                .append(", \"modelId\": ").append(MiniJson.quote(modelId))
                .append(", \"modelRevision\": ").append(MiniJson.quote(modelRevision))
                .append(", \"category\": ").append(MiniJson.quote(category))
                .append(", \"configOnly\": ").append(configOnly)
                .append(", \"approved\": ").append(approved)
                .append(", \"status\": ").append(MiniJson.quote(status.name()))
                .append(", \"statusReason\": ").append(MiniJson.quote(statusReason))
                .append(", \"createdAtMs\": ").append(createdAtMs)
                .append(", \"companionHashes\": {");
        boolean first = true;
        for (Map.Entry<String, String> e : companionHashes.entrySet()) {
            if (!first) b.append(", ");
            b.append(MiniJson.quote(e.getKey())).append(": ").append(MiniJson.quote(e.getValue()));
            first = false;
        }
        b.append("}, \"bindings\": [");
        for (int i = 0; i < bindings.size(); i++) {
            FeatureBinding fb = bindings.get(i);
            if (i > 0) b.append(", ");
            b.append("{\"capabilityId\": ").append(MiniJson.quote(fb.capabilityId))
                    .append(", \"handlerId\": ").append(MiniJson.quote(fb.handlerId))
                    .append(", \"evidenceId\": ").append(MiniJson.quote(fb.evidenceId))
                    .append(", \"sourceFile\": ").append(MiniJson.quote(fb.sourceFile))
                    .append(", \"mapping\": ").append(MiniJson.quote(fb.mapping))
                    .append(", \"resolvedValue\": ").append(MiniJson.quote(fb.resolvedValue))
                    .append('}');
        }
        b.append("], \"unsupportedFeatures\": [");
        for (int i = 0; i < unsupportedFeatures.size(); i++) {
            if (i > 0) b.append(", ");
            b.append(MiniJson.quote(unsupportedFeatures.get(i)));
        }
        b.append("], \"warnings\": [");
        for (int i = 0; i < warnings.size(); i++) {
            if (i > 0) b.append(", ");
            b.append(MiniJson.quote(warnings.get(i)));
        }
        b.append("]}\n");
        return b.toString();
    }

    @SuppressWarnings("unchecked")
    static AsiProfileSpec fromJson(String json) {
        if (json == null || json.isEmpty()) {
            return null;
        }
        try {
            Map<String, Object> m = MiniJson.object(json);
            if (MiniJson.num(m, "schema", -1L) != SCHEMA_VERSION) {
                return null;
            }
            AsiProfileSpec p = new AsiProfileSpec();
            p.profileId = MiniJson.str(m, "profileId", "");
            p.installationId = MiniJson.str(m, "installationId", "");
            p.pluginRelPath = MiniJson.str(m, "pluginRelPath", "");
            p.pluginSha256 = MiniJson.str(m, "pluginSha256", "");
            p.pluginFormat = MiniJson.str(m, "pluginFormat", "");
            p.origin = MiniJson.str(m, "origin", "deterministic");
            p.modelId = MiniJson.str(m, "modelId", "");
            p.modelRevision = MiniJson.str(m, "modelRevision", "");
            p.category = MiniJson.str(m, "category", "UNKNOWN");
            p.configOnly = MiniJson.bool(m, "configOnly", true);
            p.approved = MiniJson.bool(m, "approved", false);
            p.statusReason = MiniJson.str(m, "statusReason", "");
            p.createdAtMs = MiniJson.num(m, "createdAtMs", 0L);
            String stName = MiniJson.str(m, "status", Status.DETECTED.name());
            try {
                p.status = Status.valueOf(stName);
            } catch (IllegalArgumentException ignored) {
                p.status = Status.DETECTED;
            }
            Object ch = m.get("companionHashes");
            if (ch instanceof Map) {
                for (Map.Entry<Object, Object> e : ((Map<Object, Object>) ch).entrySet()) {
                    if (e.getKey() instanceof String && e.getValue() instanceof String) {
                        p.companionHashes.put((String) e.getKey(), (String) e.getValue());
                    }
                }
            }
            Object bl = m.get("bindings");
            if (bl instanceof List) {
                for (Object o : (List<Object>) bl) {
                    if (!(o instanceof Map)) continue;
                    Map<String, Object> bm = (Map<String, Object>) o;
                    p.bindings.add(new FeatureBinding(
                            MiniJson.str(bm, "capabilityId", ""),
                            MiniJson.str(bm, "handlerId", ""),
                            MiniJson.str(bm, "evidenceId", ""),
                            MiniJson.str(bm, "sourceFile", ""),
                            MiniJson.str(bm, "mapping", ""),
                            MiniJson.str(bm, "resolvedValue", "")));
                }
            }
            Object uf = m.get("unsupportedFeatures");
            if (uf instanceof List) {
                for (Object o : (List<Object>) uf) {
                    if (o instanceof String) p.unsupportedFeatures.add((String) o);
                }
            }
            Object wl = m.get("warnings");
            if (wl instanceof List) {
                for (Object o : (List<Object>) wl) {
                    if (o instanceof String) p.warnings.add((String) o);
                }
            }
            if (p.profileId.isEmpty() || p.pluginRelPath.isEmpty()) {
                return null;
            }
            return p;
        } catch (IllegalArgumentException e) {
            return null;
        }
    }

    /**
     * Resolves the honest UI runtime state strictly from RuntimeStatus for the current launch session.
     * Never returns RUNTIME_CONFIRMED without matching current-session proof.
     */
    static Status resolveRuntimeStatus(AsiProfileSpec profile, RuntimeStatus runtime) {
        if (profile == null) {
            return Status.FAILED;
        }
        if (profile.bindings.isEmpty()) {
            return Status.UNSUPPORTED;
        }
        if (!profile.approved) {
            return profile.unsupportedFeatures.isEmpty() ? Status.PROFILE_VALID : Status.PARTIAL;
        }
        if (runtime != null && runtime.freshness == RuntimeStatus.Freshness.CURRENT) {
            String[] entry = runtime.entries.get("asi_profile|" + PluginPolicyFile.normalize(profile.profileId));
            if (entry != null) {
                String wire = entry[0];
                if ("running".equals(wire) || "confirmed".equals(wire)) {
                    return Status.RUNTIME_CONFIRMED;
                }
                if ("applied".equals(wire) || "loaded".equals(wire)) {
                    return Status.PROFILE_APPLIED;
                }
                if ("failed".equals(wire) || "runtime_error".equals(wire)) {
                    return Status.FAILED;
                }
            }
        }
        return Status.PENDING_DEVICE_TEST;
    }

    static String cleanWire(String s) {
        if (s == null) {
            return "";
        }
        StringBuilder b = new StringBuilder(Math.min(s.length(), 128));
        for (int i = 0; i < s.length() && b.length() < 128; i++) {
            char c = s.charAt(i);
            if (c < 0x20 || c > 0x7E || c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                b.append('_');
            } else {
                b.append(c);
            }
        }
        return b.toString();
    }

    static String makeProfileId(String installationId, String pluginRelPath) {
        String raw = (installationId == null ? "" : installationId) + "|"
                + PluginPolicyFile.normalize(pluginRelPath);
        String h = AsiInspector.sha256(raw.getBytes(java.nio.charset.StandardCharsets.UTF_8));
        return "prof_" + (h.length() >= 16 ? h.substring(0, 16) : raw.toLowerCase(Locale.ROOT));
    }
}
