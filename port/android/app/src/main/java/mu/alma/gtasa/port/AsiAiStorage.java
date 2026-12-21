package mu.alma.gtasa.port;

import java.io.File;
import java.io.IOException;

/**
 * EOL (65) P03: App-private storage layout for optional AI models, downloads, metadata, cache, and reports.
 * One shared model file per model_id across all game installations; compatibility profiles and cache stay
 * separated per installationId. Deleting a model never deletes user ASI files, game data, saves, mods,
 * launcher settings, or deterministic compatibility profiles.
 * Pure Java for host unit tests.
 */
final class AsiAiStorage {
    static final String ROOT_DIR = "asi_ai";
    static final String MODELS_DIR = "models";
    static final String DOWNLOADS_DIR = "downloads";
    static final String METADATA_DIR = "metadata";
    static final String PROFILES_DIR = "profiles";
    static final String CACHE_DIR = "cache";
    static final String REPORTS_DIR = "reports";

    final File root;
    final File modelsDir;
    final File downloadsDir;
    final File metadataDir;
    final File profilesDir;
    final File cacheDir;
    final File reportsDir;

    AsiAiStorage(File filesDir) {
        this.root = new File(filesDir, ROOT_DIR);
        this.modelsDir = new File(root, MODELS_DIR);
        this.downloadsDir = new File(root, DOWNLOADS_DIR);
        this.metadataDir = new File(root, METADATA_DIR);
        this.profilesDir = new File(root, PROFILES_DIR);
        this.cacheDir = new File(root, CACHE_DIR);
        this.reportsDir = new File(root, REPORTS_DIR);
    }

    void ensureDirs() {
        mkdirSafe(root);
        mkdirSafe(modelsDir);
        mkdirSafe(downloadsDir);
        mkdirSafe(metadataDir);
        mkdirSafe(profilesDir);
        mkdirSafe(cacheDir);
        mkdirSafe(reportsDir);
    }

    private static void mkdirSafe(File dir) {
        if (!dir.isDirectory()) {
            dir.mkdirs();
        }
    }

    static String safeSegment(String raw) {
        if (raw == null || raw.isEmpty()) {
            return "default";
        }
        StringBuilder b = new StringBuilder(Math.min(raw.length(), 64));
        for (int i = 0; i < raw.length() && b.length() < 64; i++) {
            char c = raw.charAt(i);
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                    || c == '_' || c == '-' || c == '.') {
                b.append(c);
            } else {
                b.append('_');
            }
        }
        String out = b.toString();
        if (out.equals(".") || out.equals("..") || out.contains("..")) {
            return "default";
        }
        return out;
    }

    File modelFile(AsiAiCatalog.ModelSpec spec) {
        return new File(modelsDir, safeSegment(spec.filename));
    }

    File partialFile(AsiAiCatalog.ModelSpec spec) {
        return new File(downloadsDir, safeSegment(spec.modelId) + ".gguf.part");
    }

    File importTempFile(AsiAiCatalog.ModelSpec spec) {
        return new File(downloadsDir, safeSegment(spec.modelId) + ".import.part");
    }

    File downloadMetaFile(AsiAiCatalog.ModelSpec spec) {
        return new File(metadataDir, safeSegment(spec.modelId) + ".download.meta");
    }

    File installedMetaFile(AsiAiCatalog.ModelSpec spec) {
        return new File(metadataDir, safeSegment(spec.modelId) + ".installed.meta");
    }

    File lockFile(AsiAiCatalog.ModelSpec spec) {
        return new File(downloadsDir, safeSegment(spec.modelId) + ".lock");
    }

    File installationProfilesDir(String installationId) {
        File d = new File(profilesDir, safeSegment(installationId));
        mkdirSafe(d);
        return d;
    }

    File installationCacheDir(String installationId) {
        File d = new File(cacheDir, safeSegment(installationId));
        mkdirSafe(d);
        return d;
    }

    File installationReportsDir(String installationId) {
        File d = new File(reportsDir, safeSegment(installationId));
        mkdirSafe(d);
        return d;
    }

    boolean isModelInstalled(AsiAiCatalog.ModelSpec spec) {
        if (spec == null) {
            return false;
        }
        File f = modelFile(spec);
        return f.isFile() && f.length() == spec.expectedSize;
    }

    boolean hasEnoughSpace(long freeBytes, long requiredBytes) {
        return freeBytes >= requiredBytes && requiredBytes >= 0L;
    }

    /** Same-filesystem atomic install that never deletes an existing valid model before replacement succeeds. */
    boolean installAtomically(File stagedFile, File finalFile) {
        if (stagedFile == null || !stagedFile.isFile() || finalFile == null) {
            return false;
        }
        File parent = finalFile.getParentFile();
        if (parent != null) {
            mkdirSafe(parent);
        }
        if (!isInsideRoot(finalFile)) {
            return false;
        }
        if (stagedFile.renameTo(finalFile)) {
            return true;
        }
        File backup = new File(parent, finalFile.getName() + ".bak_replace");
        boolean hadOld = finalFile.exists();
        if (hadOld) {
            if (backup.exists()) {
                backup.delete();
            }
            if (!finalFile.renameTo(backup)) {
                return false;
            }
        }
        if (stagedFile.renameTo(finalFile)) {
            if (hadOld) {
                backup.delete();
            }
            return true;
        }
        // Restore previous valid model on failure
        if (hadOld && backup.exists()) {
            backup.renameTo(finalFile);
        }
        return false;
    }

    boolean isInsideRoot(File candidate) {
        try {
            String base = root.getCanonicalPath() + File.separator;
            String target = candidate.getCanonicalPath();
            return target.startsWith(base);
        } catch (IOException e) {
            return false;
        }
    }

    /** Removes only the AI model binary and its download/meta state; never touches profiles, mods, or saves. */
    boolean deleteModel(AsiAiCatalog.ModelSpec spec) {
        if (spec == null) {
            return false;
        }
        boolean ok = true;
        File[] files = {modelFile(spec), partialFile(spec), importTempFile(spec),
                downloadMetaFile(spec), installedMetaFile(spec)};
        for (File f : files) {
            if (f.exists() && !f.delete()) {
                ok = false;
            }
        }
        return ok;
    }

    void clearPartialDownload(AsiAiCatalog.ModelSpec spec) {
        if (spec == null) {
            return;
        }
        File p = partialFile(spec);
        if (p.exists()) {
            p.delete();
        }
        File m = downloadMetaFile(spec);
        if (m.exists()) {
            m.delete();
        }
    }

    long totalModelBytes() {
        return dirSize(modelsDir);
    }

    long totalDownloadBytes() {
        return dirSize(downloadsDir);
    }

    long totalCacheBytes() {
        return dirSize(cacheDir);
    }

    long totalReportsBytes() {
        return dirSize(reportsDir);
    }

    long totalAiBytes() {
        return dirSize(root);
    }

    void clearCache(String installationId) {
        if (installationId == null || installationId.isEmpty()) {
            deleteChildren(cacheDir);
        } else {
            deleteChildren(new File(cacheDir, safeSegment(installationId)));
        }
    }

    void clearReports() {
        deleteChildren(reportsDir);
    }

    private static long dirSize(File dir) {
        if (dir == null || !dir.isDirectory()) {
            return 0L;
        }
        long sum = 0L;
        File[] children = dir.listFiles();
        if (children == null) {
            return 0L;
        }
        for (File f : children) {
            if (f.isDirectory()) {
                sum += dirSize(f);
            } else if (f.isFile()) {
                sum += Math.max(0L, f.length());
            }
        }
        return sum;
    }

    private static void deleteChildren(File dir) {
        if (dir == null || !dir.isDirectory()) {
            return;
        }
        File[] children = dir.listFiles();
        if (children == null) {
            return;
        }
        for (File f : children) {
            if (f.isDirectory()) {
                deleteChildren(f);
            }
            f.delete();
        }
    }
}
