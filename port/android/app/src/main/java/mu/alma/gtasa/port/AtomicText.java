package mu.alma.gtasa.port;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;

/**
 * v1.1.0 (55): a small text file written whole or not at all: a temporary file, fsync, then a rename over the old
 * one, whose previous copy is kept as name.bak first (the reader falls back to it when the file is torn or missing).
 * Reads are bounded. Pure java.io: host-tested.
 */
final class AtomicText {
    static final int MAX_BYTES = 4 << 20;

    /** The file's text, or null (missing, unreadable, past MAX_BYTES). */
    static String read(File file) {
        if (file == null || !file.isFile() || file.length() > MAX_BYTES)
            return null;
        try (InputStream in = new FileInputStream(file)) {
            ByteArrayOutputStream all = new ByteArrayOutputStream();
            byte[] buffer = new byte[8192];
            int n;
            while ((n = in.read(buffer)) > 0) {
                all.write(buffer, 0, n);
                if (all.size() > MAX_BYTES)
                    return null;
            }
            return new String(all.toByteArray(), StandardCharsets.UTF_8);
        } catch (IOException | SecurityException e) {
            return null;
        }
    }

    static File backupOf(File file) {
        return new File(file.getParentFile(), file.getName() + ".bak");
    }

    /** Writes text; false (the old file and its .bak whole) when anything fails. */
    static boolean write(File file, String text) {
        if (file == null || text == null)
            return false;
        byte[] bytes = text.getBytes(StandardCharsets.UTF_8);
        if (bytes.length > MAX_BYTES)
            return false;
        File folder = file.getParentFile();
        if (folder != null && !folder.isDirectory() && !folder.mkdirs())
            return false;
        File temporary = new File(folder, file.getName() + ".tmp");
        boolean ok = false;
        try {
            try (FileOutputStream out = new FileOutputStream(temporary)) {
                out.write(bytes);
                out.flush();
                try {
                    out.getFD().sync();
                } catch (IOException ignored) {
                    // some storage has no sync; the rename still keeps the old copy whole
                }
            }
            if (file.isFile()) {
                File backup = backupOf(file);
                if (backup.exists() && !backup.delete())
                    return false;
                if (!file.renameTo(backup))
                    return false;
            }
            ok = temporary.renameTo(file);
            if (!ok) {
                // put the old copy back where it was
                File backup = backupOf(file);
                if (backup.isFile() && !file.exists())
                    //noinspection ResultOfMethodCallIgnored
                    backup.renameTo(file);
            }
            return ok;
        } catch (IOException | SecurityException e) {
            return false;
        } finally {
            if (!ok)
                //noinspection ResultOfMethodCallIgnored
                temporary.delete();
        }
    }

    private AtomicText() {
    }
}
