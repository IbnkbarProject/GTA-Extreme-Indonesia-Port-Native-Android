package mu.alma.gtasa.port;

/**
 * Which storage permissions the launcher needs for the game folder, by Android version. Pure Java, so the host tests
 * check every API level:
 * <ul>
 * <li>Android 11 (API 30) on: "All files access" (MANAGE_EXTERNAL_STORAGE) alone.</li>
 * <li>Android 7 to 10 (API 24-29): READ_EXTERNAL_STORAGE and WRITE_EXTERNAL_STORAGE both. Android 10 has no
 * MANAGE_EXTERNAL_STORAGE; its legacy storage (requestLegacyExternalStorage) writes with WRITE only, and 7D asked for
 * READ alone, so limit_adjuster.ini failed with EACCES and the game kept its stock streaming budget.</li>
 * </ul>
 */
final class StorageAccess {
    static final String READ = "android.permission.READ_EXTERNAL_STORAGE";
    static final String WRITE = "android.permission.WRITE_EXTERNAL_STORAGE";

    /** Whether the game folder can be read and written, from what the system reports. */
    static boolean granted(int sdk, boolean externalStorageManager, boolean read, boolean write) {
        if (sdk >= 30)
            return externalStorageManager;
        return read && write;
    }

    /** The runtime permissions to ask for below API 30 (empty from 30: that is a settings screen, not a dialog). */
    static String[] requested(int sdk) {
        if (sdk >= 30)
            return new String[0];
        return new String[]{READ, WRITE};
    }

    private StorageAccess() {
    }
}
