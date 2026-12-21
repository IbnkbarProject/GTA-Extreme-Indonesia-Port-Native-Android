package mu.alma.gtasa.port;

/**
 * v1.1.0 (55) P06: libgtaind_archive.so (archive_jni.cpp over mod_archive.cpp and libarchive): ZIP, RAR, RAR5, 7z.
 * Loaded on first use, in the launcher's process only. Results are text (see archive_jni.cpp); {@link
 * NativeModArchive} reads them. One operation at a time: {@link #cancel} and {@link #progress} are shared.
 */
final class ModArchiveNative {
    private static boolean loaded;
    private static Throwable loadError;

    private ModArchiveNative() {
    }

    /** true when the library could be loaded; otherwise the installer reports it and installs nothing */
    static synchronized boolean available() {
        if (!loaded && loadError == null) {
            try {
                System.loadLibrary("gtaind_archive");
                loaded = true;
            } catch (Throwable t) {
                loadError = t;
            }
        }
        return loaded;
    }

    static native String list(String path, long maxEntries);

    static native String extract(String path, int[] indexes, String[] destinations, long maxEntryBytes,
            long maxTotalBytes);

    static native byte[] read(String path, int index, int max);

    static native void cancel(boolean on);

    static native long progress();
}
