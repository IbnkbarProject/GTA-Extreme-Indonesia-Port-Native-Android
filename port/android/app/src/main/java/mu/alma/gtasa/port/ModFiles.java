package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Locale;

/** v1.1.0 (55) P06: the installer's file helpers. Hashes are always read from the file (no cache). */
final class ModFiles {
    private ModFiles() {
    }

    /** SHA-256 of the file as it is now, or null when it is not a readable file */
    static String sha256(File f) {
        if (f == null || !f.isFile())
            return null;
        try (InputStream in = new FileInputStream(f)) {
            MessageDigest md = MessageDigest.getInstance("SHA-256");
            byte[] buffer = new byte[65536];
            int n;
            while ((n = in.read(buffer)) > 0)
                md.update(buffer, 0, n);
            byte[] d = md.digest();
            StringBuilder b = new StringBuilder(64);
            for (byte x : d)
                b.append(String.format(Locale.ROOT, "%02x", x & 0xFF));
            return b.toString();
        } catch (IOException | SecurityException | NoSuchAlgorithmException e) {
            return null;
        }
    }

    static String size(long bytes) {
        if (bytes < 1024)
            return bytes + " B";
        if (bytes < 1024L * 1024)
            return String.format(Locale.ROOT, "%.1f KB", bytes / 1024.0);
        if (bytes < 1024L * 1024 * 1024)
            return String.format(Locale.ROOT, "%.1f MB", bytes / (1024.0 * 1024));
        return String.format(Locale.ROOT, "%.2f GB", bytes / (1024.0 * 1024 * 1024));
    }

    /** rename, or (another volume) copy + verify + delete; the destination must not exist */
    static boolean move(File from, File to, String sha) {
        if (to.exists())
            return false;
        if (from.renameTo(to))
            return true;
        try (InputStream in = new FileInputStream(from); OutputStream out = new FileOutputStream(to)) {
            byte[] buffer = new byte[65536];
            int n;
            while ((n = in.read(buffer)) > 0)
                out.write(buffer, 0, n);
            out.flush();
            if (out instanceof FileOutputStream)
                ((FileOutputStream) out).getFD().sync();
        } catch (IOException | SecurityException e) {
            to.delete();
            return false;
        }
        if (sha != null && !sha.equals(sha256(to))) {
            to.delete();
            return false;
        }
        return from.delete();
    }

    /** removes now-empty folders from dir upward, never stop itself or anything above it */
    static void pruneEmpty(File dir, File stop) {
        File d = dir;
        String stopPath = stop.getAbsolutePath();
        while (d != null && !d.getAbsolutePath().equals(stopPath)
                && d.getAbsolutePath().startsWith(stopPath + File.separator)) {
            String[] left = d.list();
            if (left == null || left.length > 0 || !d.delete())
                return;
            d = d.getParentFile();
        }
    }
}
