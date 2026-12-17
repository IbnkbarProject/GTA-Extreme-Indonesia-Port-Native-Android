package mu.alma.gtasa.port;

import android.content.Context;

/**
 * The community link, the donation QRIS image and the YouTube link, kept encrypted in libgtaind_vault.so (cpp/vault,
 * tools/gen_vault.py) and opened only for this application id under its own signing certificate. A re-signed,
 * renamed or edited APK gets null. v1.0.0: also the Telegram bot token and chat id port.log reports go to
 * (LogReporter). The launcher loads the library for its links; the game's process (":game") loads it only when the
 * player taps "Kirim port.log" in the in-game settings, never at start.
 */
final class LauncherVault {
    private static final boolean LOADED;

    static {
        boolean ok;
        try {
            System.loadLibrary("gtaind_vault");
            ok = true;
        } catch (Throwable t) {
            ok = false;
        }
        LOADED = ok;
    }

    private LauncherVault() {
    }

    // bound by the library's JNI_OnLoad (RegisterNatives)
    private static native String a(Context context);

    private static native byte[] b(Context context);

    private static native String c(Context context);

    private static native String d(Context context);

    private static native String e(Context context);

    /** The Telegram community link, or null if this APK is not the official one. */
    static String getCommunityUrl(Context context) {
        if (!LOADED)
            return null;
        try {
            return a(context.getApplicationContext());
        } catch (Throwable t) {
            return null;
        }
    }

    /** Phase 7E: the YouTube channel link, or null if this APK is not the official one. */
    static String getYoutubeUrl(Context context) {
        if (!LOADED)
            return null;
        try {
            return c(context.getApplicationContext());
        } catch (Throwable t) {
            return null;
        }
    }

    /**
     * v1.0.0: the report bot's token, or null if this APK is not the official one. Kept in a local variable by the
     * caller, sent only in the request to api.telegram.org, never logged, shown or stored.
     */
    static String getReportToken(Context context) {
        if (!LOADED)
            return null;
        try {
            return d(context.getApplicationContext());
        } catch (Throwable t) {
            return null;
        }
    }

    /** v1.0.0: the chat port.log reports go to, or null if this APK is not the official one. Never logged. */
    static String getReportChat(Context context) {
        if (!LOADED)
            return null;
        try {
            return e(context.getApplicationContext());
        } catch (Throwable t) {
            return null;
        }
    }

    /** The QRIS JPEG's bytes, exactly as published, or null if this APK is not the official one. */
    static byte[] getDonateQris(Context context) {
        if (!LOADED)
            return null;
        try {
            return b(context.getApplicationContext());
        } catch (Throwable t) {
            return null;
        }
    }
}
