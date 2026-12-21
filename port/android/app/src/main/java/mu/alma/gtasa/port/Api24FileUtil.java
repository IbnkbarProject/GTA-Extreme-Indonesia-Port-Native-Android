package mu.alma.gtasa.port;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.HashSet;
import java.util.Set;

/**
 * EOL 73 P03: Pure java.io file utilities compatible with minSdk 24 (Android 7.0+) without java.nio.file.
 * Replaces unguarded Files.readAllBytes / Files.isSymbolicLink calls in GateActivity and PcAsiTransfer.
 */
final class Api24FileUtil {
    private Api24FileUtil() {
    }

    /**
     * Detects symlinks across API 24+: uses ModInstallPlanner.Links (which guards java.nio.file for API 26+)
     * AND canonical-path comparison against parent canonical directory for API 24/25.
     */
    static boolean isSymbolicLink(File file) {
        if (file == null)
            return false;
        if (ModInstallPlanner.Links.is(file))
            return true;
        try {
            File parent = file.getParentFile();
            if (parent == null)
                return false;
            File canonicalInParent = new File(parent.getCanonicalFile(), file.getName());
            return !canonicalInParent.getCanonicalFile().equals(canonicalInParent.getAbsoluteFile());
        } catch (IOException | SecurityException e) {
            // Treat unreadable / uncanonicalizable entries conservatively as unsafe links
            return true;
        }
    }

    /**
     * Reads at most maxBytes from a regular non-symlink file using streaming java.io (never unbounded).
     * Returns null if missing, symlink, directory, unreadable, or larger than maxBytes.
     */
    static byte[] readBoundedBytes(File file, int maxBytes) {
        if (file == null || maxBytes <= 0 || !file.isFile() || isSymbolicLink(file))
            return null;
        long declared = file.length();
        if (declared < 0 || declared > maxBytes)
            return null;
        ByteArrayOutputStream out = new ByteArrayOutputStream((int) Math.min(declared, 4096));
        byte[] buf = new byte[Math.min(maxBytes, 4096)];
        try (FileInputStream in = new FileInputStream(file)) {
            int total = 0;
            int n;
            while ((n = in.read(buf)) != -1) {
                total += n;
                if (total > maxBytes)
                    return null;
                out.write(buf, 0, n);
            }
            return out.toByteArray();
        } catch (IOException | SecurityException e) {
            return null;
        }
    }

    static String readBoundedUtf8(File file, int maxBytes) {
        byte[] bytes = readBoundedBytes(file, maxBytes);
        return bytes == null ? null : new String(bytes, StandardCharsets.UTF_8);
    }

    /**
     * Counts bytes and file count under root off the UI thread.
     * Enforces maxFiles, maxDepth, symlink skipping, root boundary checks, and canonical directory cycle detection.
     * Returns long[]{totalBytes, entryCount}.
     */
    static long[] folderSize(File root, int maxFiles, int maxDepth) {
        long[] total = {0L, 0L};
        if (root == null || maxFiles <= 0 || maxDepth < 0 || !root.isDirectory() || isSymbolicLink(root))
            return total;
        String rootCanon;
        try {
            rootCanon = root.getCanonicalPath();
        } catch (IOException | SecurityException e) {
            return total;
        }
        Set<String> visitedDirs = new HashSet<String>();
        visitedDirs.add(rootCanon);
        walkSize(root, rootCanon, visitedDirs, total, 0, maxFiles, maxDepth);
        return total;
    }

    private static void walkSize(File dir, String rootCanon, Set<String> visitedDirs, long[] total, int depth,
            int maxFiles, int maxDepth) {
        if (total[1] >= maxFiles || depth > maxDepth)
            return;
        File[] entries = dir.listFiles();
        if (entries == null)
            return;
        for (File e : entries) {
            if (total[1]++ >= maxFiles)
                return;
            if (isSymbolicLink(e))
                continue;
            if (e.isDirectory()) {
                String canon;
                try {
                    canon = e.getCanonicalPath();
                } catch (IOException | SecurityException ex) {
                    continue;
                }
                if (!isUnderRoot(canon, rootCanon) || !visitedDirs.add(canon))
                    continue;
                walkSize(e, rootCanon, visitedDirs, total, depth + 1, maxFiles, maxDepth);
            } else if (e.isFile()) {
                long len = e.length();
                if (len > 0)
                    total[0] += len;
            }
        }
    }

    private static boolean isUnderRoot(String canon, String rootCanon) {
        if (canon.equals(rootCanon))
            return true;
        String prefix = rootCanon.endsWith(File.separator) ? rootCanon : rootCanon + File.separator;
        return canon.startsWith(prefix);
    }
}
