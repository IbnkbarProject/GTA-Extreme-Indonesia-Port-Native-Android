package mu.alma.gtasa.port;

import java.net.URI;
import java.util.Locale;

/**
 * EOL (65) P01/P02: Local versioned catalog of optional offline AI models for ASI compatibility analysis.
 * Mode 1 (TANPA AI) is the default for all users and new installations (0 MB extra).
 * Pure Java (no Android imports) for host unit tests.
 */
final class AsiAiCatalog {
    static final int CATALOG_VERSION = 1;
    static final int RUNTIME_MIN_VERSION = 1;

    static final String MODE_NONE = "none";
    static final String MODE_LITE = "lite";
    static final String MODE_PRO = "pro";

    static final long MIB = 1024L * 1024L;
    static final long GIB = 1024L * 1024L * 1024L;
    static final long INSTALL_HEADROOM_BYTES = 64L * MIB;

    static class ModelSpec {
        final String modelId;
        final String mode;
        final String displayName;
        final String publisher;
        final String architecture;
        final String quantization;
        final String repository;
        final String pinnedRevision;
        final String filename;
        final long expectedSize;
        final String sha256;
        final String license;
        final String supportedAbi;
        final int runtimeMinVersion;
        final long recommendedMemoryBytes;
        final long minAvailRamBytes;
        final int contextLimit;
        final String description;

        ModelSpec(String modelId, String mode, String displayName, String publisher, String architecture,
                  String quantization, String repository, String pinnedRevision, String filename, long expectedSize,
                  String sha256, String license, String supportedAbi, int runtimeMinVersion,
                  long recommendedMemoryBytes, long minAvailRamBytes, int contextLimit, String description) {
            this.modelId = modelId;
            this.mode = mode;
            this.displayName = displayName;
            this.publisher = publisher;
            this.architecture = architecture;
            this.quantization = quantization;
            this.repository = repository;
            this.pinnedRevision = pinnedRevision;
            this.filename = filename;
            this.expectedSize = expectedSize;
            this.sha256 = sha256.toLowerCase(Locale.ROOT);
            this.license = license;
            this.supportedAbi = supportedAbi;
            this.runtimeMinVersion = runtimeMinVersion;
            this.recommendedMemoryBytes = recommendedMemoryBytes;
            this.minAvailRamBytes = minAvailRamBytes;
            this.contextLimit = contextLimit;
            this.description = description;
        }

        String downloadUrl() {
            return "https://huggingface.co/" + repository + "/resolve/" + pinnedRevision + "/" + filename;
        }

        String sizeLabel() {
            if (expectedSize >= GIB) {
                return String.format(Locale.US, "%.2f GiB", expectedSize / (double) GIB);
            }
            return String.format(Locale.US, "%.0f MiB", expectedSize / (double) MIB);
        }

        long requiredFreeStorageBytes(long existingPartialBytes) {
            long validPart = existingPartialBytes > 0 && existingPartialBytes < expectedSize ? existingPartialBytes : 0L;
            return (expectedSize - validPart) + INSTALL_HEADROOM_BYTES;
        }
    }

    /** Verified against Hugging Face API and HEAD redirect metadata on 2026-12-20. */
    static final ModelSpec MODEL_LITE = new ModelSpec(
            "qwen2.5-coder-1.5b-q4km",
            MODE_LITE,
            "Qwen2.5-Coder 1.5B (AI Lite)",
            "Qwen",
            "qwen2",
            "Q4_K_M",
            "Qwen/Qwen2.5-Coder-1.5B-Instruct-GGUF",
            "f86cb2c1fa58255f8052cc32aeede1b7482d4361",
            "qwen2.5-coder-1.5b-instruct-q4_k_m.gguf",
            1117320768L,
            "cc324af070c2ecbfd324a30884d2f951a7ff756aba85cb811a6ec436933bb046",
            "Apache-2.0",
            "arm64-v8a",
            RUNTIME_MIN_VERSION,
            4L * GIB,
            1536L * MIB,
            2048,
            "Analisis mod ringan dengan penggunaan memori lebih rendah."
    );

    /** Verified against Hugging Face API and HEAD redirect metadata on 2026-12-20. */
    static final ModelSpec MODEL_PRO = new ModelSpec(
            "qwen3-4b-q4km",
            MODE_PRO,
            "Qwen3 4B (AI Pro)",
            "Qwen",
            "qwen3",
            "Q4_K_M",
            "Qwen/Qwen3-4B-GGUF",
            "bc640142c66e1fdd12af0bd68f40445458f3869b",
            "Qwen3-4B-Q4_K_M.gguf",
            2497280256L,
            "7485fe6f11af29433bc51cab58009521f205840f5b4ae3a32fa7f92e8534fdf5",
            "Apache-2.0",
            "arm64-v8a",
            RUNTIME_MIN_VERSION,
            8L * GIB,
            3200L * MIB,
            4096,
            "Analisis konfigurasi dan pemetaan fitur yang lebih kompleks."
    );

    static final ModelSpec[] ALL = {MODEL_LITE, MODEL_PRO};

    static final class Recommendation {
        final String recommendedMode;
        final boolean liteEligible;
        final boolean proEligible;
        final String reason;

        Recommendation(String recommendedMode, boolean liteEligible, boolean proEligible, String reason) {
            this.recommendedMode = recommendedMode;
            this.liteEligible = liteEligible;
            this.proEligible = proEligible;
            this.reason = reason;
        }
    }

    private AsiAiCatalog() {
    }

    static ModelSpec byId(String modelId) {
        if (modelId == null) {
            return null;
        }
        for (ModelSpec spec : ALL) {
            if (spec.modelId.equals(modelId)) {
                return spec;
            }
        }
        return null;
    }

    static ModelSpec byMode(String mode) {
        if (MODE_LITE.equals(mode)) {
            return MODEL_LITE;
        }
        if (MODE_PRO.equals(mode)) {
            return MODEL_PRO;
        }
        return null;
    }

    static String normalizeMode(String mode) {
        if (MODE_LITE.equals(mode) || MODE_PRO.equals(mode)) {
            return mode;
        }
        return MODE_NONE;
    }

    static boolean isSupportedAbi(String abi) {
        return "arm64-v8a".equals(abi);
    }

    static boolean isAllowedHost(String host) {
        if (host == null || host.isEmpty()) {
            return false;
        }
        String h = host.toLowerCase(Locale.ROOT);
        if (h.endsWith(".")) {
            h = h.substring(0, h.length() - 1);
        }
        return h.equals("huggingface.co")
                || h.endsWith(".huggingface.co")
                || h.endsWith(".hf.co");
    }

    static boolean isAllowedUrl(String url) {
        if (url == null || url.isEmpty() || url.length() > 4096) {
            return false;
        }
        try {
            URI uri = URI.create(url.trim());
            if (!"https".equalsIgnoreCase(uri.getScheme())) {
                return false;
            }
            if (uri.getRawUserInfo() != null) {
                return false;
            }
            int port = uri.getPort();
            if (port != -1 && port != 443) {
                return false;
            }
            return isAllowedHost(uri.getHost());
        } catch (IllegalArgumentException e) {
            return false;
        }
    }

    /**
     * Device eligibility & recommendation based on ABI, currently available RAM, total RAM, and free storage.
     * Never relies on total RAM alone and never fabricates accuracy claims.
     */
    static Recommendation recommend(boolean abi64, long availRamBytes, long totalRamBytes, long freeStorageBytes) {
        if (!abi64) {
            return new Recommendation(MODE_NONE, false, false,
                    "Perangkat ARMv7 (32-bit): runtime AI offline hanya mendukung ARM64. "
                            + "Compatibility engine dasar, database fungsi, dan game tetap berjalan penuh.");
        }
        long liteStorage = MODEL_LITE.requiredFreeStorageBytes(0L);
        long proStorage = MODEL_PRO.requiredFreeStorageBytes(0L);
        boolean liteMemOk = availRamBytes >= MODEL_LITE.minAvailRamBytes;
        boolean proMemOk = availRamBytes >= MODEL_PRO.minAvailRamBytes && totalRamBytes >= 6L * GIB;
        boolean liteStoreOk = freeStorageBytes >= liteStorage;
        boolean proStoreOk = freeStorageBytes >= proStorage;

        boolean liteEligible = liteMemOk && liteStoreOk;
        boolean proEligible = proMemOk && proStoreOk;

        if (proEligible) {
            return new Recommendation(MODE_PRO, true, true,
                    "RAM tersedia dan penyimpanan mencukupi untuk AI Pro maupun AI Lite.");
        }
        if (liteEligible) {
            String whyNotPro = !proMemOk ? "RAM tersedia belum ideal untuk AI Pro"
                    : "ruang penyimpanan belum cukup untuk AI Pro (" + formatBytes(proStorage) + ")";
            return new Recommendation(MODE_LITE, true, false,
                    "Direkomendasikan AI Lite (" + whyNotPro + ").");
        }
        StringBuilder why = new StringBuilder("Disarankan Mode Tanpa AI: ");
        if (!liteMemOk) {
            why.append("RAM tersedia rendah (").append(formatBytes(availRamBytes))
                    .append(", butuh min. ").append(formatBytes(MODEL_LITE.minAvailRamBytes)).append(")");
        }
        if (!liteStoreOk) {
            if (!liteMemOk) {
                why.append(" dan ");
            }
            why.append("ruang penyimpanan kurang (").append(formatBytes(freeStorageBytes))
                    .append(", butuh min. ").append(formatBytes(liteStorage)).append(")");
        }
        why.append(". Fitur dasar tetap aktif tanpa AI.");
        return new Recommendation(MODE_NONE, false, false, why.toString());
    }

    static String formatBytes(long bytes) {
        if (bytes < 0) {
            return "-";
        }
        if (bytes >= GIB) {
            return String.format(Locale.US, "%.2f GiB", bytes / (double) GIB);
        }
        if (bytes >= MIB) {
            return String.format(Locale.US, "%.1f MiB", bytes / (double) MIB);
        }
        if (bytes >= 1024L) {
            return String.format(Locale.US, "%.0f KiB", bytes / 1024.0);
        }
        return bytes + " B";
    }
}
