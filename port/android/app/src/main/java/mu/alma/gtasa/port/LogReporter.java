package mu.alma.gtasa.port;

import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.LinkedHashMap;
import java.util.Locale;
import java.util.Map;

/**
 * v1.0.0: sends port.log to the developer's Telegram chat (sendDocument), from the launcher's ABOUT and log buttons
 * and the in-game settings. The bot token and chat id come from the vault (LauncherVault.getReportToken/Chat), only
 * when the player taps send: they live in local variables, go out only in the request to api.telegram.org, and are
 * never logged, shown or stored. An error the player sees is one of a few fixed sentences (LogPayload.sanitize()),
 * so no URL or token can reach the screen, the clipboard or the log.
 *
 * The request building (the tail of the log, the diagnostic header, the file name, the caption, the multipart body,
 * the cooldown, the sanitizing) is LogPayload, plain Java the host tests drive; this class is the Android half.
 */
final class LogReporter {

    interface Callback {
        /** On the thread that called send()'s handler: ok, and the sentence to show. */
        void done(boolean ok, String message);
    }

    private LogReporter() {
    }

    // ---- reading the log ----------------------------------------------------------

    // ---- sending (Android) -----------------------------------------------------------

    /** The diagnostic header's facts on this device. */
    static Map<String, String> deviceInfo(android.content.Context context, File log) {
        Map<String, String> info = new LinkedHashMap<String, String>();
        int code = 0;
        String name = "?";
        try {
            android.content.pm.PackageInfo p = context.getPackageManager().getPackageInfo(context.getPackageName(), 0);
            code = p.versionCode;
            name = p.versionName;
        } catch (Exception ignored) {
        }
        info.put("Versi", name + " (" + code + ")");
        info.put("Perangkat", android.os.Build.MANUFACTURER + " " + android.os.Build.MODEL
                + " (" + android.os.Build.DEVICE + ")");
        info.put("Android", android.os.Build.VERSION.RELEASE + " (API " + android.os.Build.VERSION.SDK_INT + ")");
        info.put("ABI", android.text.TextUtils.join(",", android.os.Build.SUPPORTED_ABIS));
        info.put("Board/Hardware", android.os.Build.BOARD + " / " + android.os.Build.HARDWARE);
        android.app.ActivityManager am = (android.app.ActivityManager) context.getSystemService(
                android.content.Context.ACTIVITY_SERVICE);
        if (am != null) {
            android.app.ActivityManager.MemoryInfo mem = new android.app.ActivityManager.MemoryInfo();
            am.getMemoryInfo(mem);
            info.put("RAM", (mem.totalMem >> 20) + " MB total, " + (mem.availMem >> 20) + " MB bebas");
        }
        android.util.DisplayMetrics dm = context.getResources().getDisplayMetrics();
        info.put("Layar", dm.widthPixels + "x" + dm.heightPixels + " @" + dm.densityDpi + "dpi");
        info.put("Proses", GameActivity.inGameProcess() ? "game" : "launcher");
        info.put("port.log", log.length() + " byte, diubah " + new java.text.SimpleDateFormat(
                "yyyy-MM-dd HH:mm:ss", Locale.ROOT).format(new java.util.Date(log.lastModified())));
        info.put("Waktu kirim", new java.text.SimpleDateFormat("yyyy-MM-dd HH:mm:ss Z", Locale.ROOT)
                .format(new java.util.Date()));
        return info;
    }

    /**
     * Sends log with the player's complaint on a background thread; callback runs on the main thread. The cooldown
     * is checked and stamped here (one tap, one report).
     */
    static void send(final android.content.Context context, final File log, final String complaint,
                     final Callback callback) {
        final android.content.Context app = context.getApplicationContext();
        final android.os.Handler main = new android.os.Handler(android.os.Looper.getMainLooper());
        final android.content.SharedPreferences prefs = app.getSharedPreferences(LauncherSettings.PREFS,
                android.content.Context.MODE_PRIVATE);
        long left = LogPayload.cooldownLeft(System.currentTimeMillis(),
                prefs.getLong(LauncherSettings.KEY_REPORT_LAST, 0));
        if (left > 0) {
            callback.done(false, "Tunggu " + ((left + 999) / 1000) + " detik sebelum mengirim lagi.");
            return;
        }
        if (log == null || !log.isFile() || log.length() == 0) {
            callback.done(false, LogPayload.ERR_NO_LOG);
            return;
        }
        prefs.edit().putLong(LauncherSettings.KEY_REPORT_LAST, System.currentTimeMillis()).apply();
        Thread thread = new Thread(() -> {
            boolean ok = false;
            String message;
            int http = 0;
            try {
                String token = LauncherVault.getReportToken(app);
                String chat = LauncherVault.getReportChat(app);
                if (token == null || chat == null || token.isEmpty() || chat.isEmpty()) {
                    message = LogPayload.ERR_NOT_OFFICIAL;
                } else {
                    byte[] body = LogPayload.readTail(log, LogPayload.MAX_LOG_BYTES);
                    if (body == null) {
                        message = LogPayload.ERR_NO_LOG;
                    } else {
                        Map<String, String> info = deviceInfo(app, log);
                        int code = 0;
                        String name = "?";
                        try {
                            android.content.pm.PackageInfo p = app.getPackageManager().getPackageInfo(
                                    app.getPackageName(), 0);
                            code = p.versionCode;
                            name = p.versionName;
                        } catch (Exception ignored) {
                        }
                        byte[] head = LogPayload.header(info).getBytes(StandardCharsets.UTF_8);
                        byte[] file = new byte[head.length + body.length];
                        System.arraycopy(head, 0, file, 0, head.length);
                        System.arraycopy(body, 0, file, head.length, body.length);
                        String boundary = "gtaind" + Long.toHexString(System.nanoTime())
                                + Long.toHexString(Double.doubleToLongBits(Math.random()));
                        byte[] request = LogPayload.multipart(boundary, chat,
                                LogPayload.caption(complaint,
                                        android.os.Build.MANUFACTURER + " " + android.os.Build.MODEL,
                                        android.os.Build.VERSION.RELEASE, name, code),
                                LogPayload.fileName(android.os.Build.MODEL, code), file);
                        http = post(token, boundary, request);
                        token = null;
                        ok = http >= 200 && http < 300;
                        message = ok ? LogPayload.OK : LogPayload.sanitize(null, http);
                    }
                }
            } catch (Throwable t) {
                message = LogPayload.sanitize(t, http);
            }
            // the cause, never its text: an exception's message can carry the request's URL
            android.util.Log.i("GtaIndPort", "log report: " + (ok ? "sent" : "not sent") + (http > 0 ? " (HTTP "
                    + http + ")" : ""));
            final boolean done = ok;
            final String shown = message;
            main.post(() -> callback.done(done, shown));
        }, "log-report");
        thread.setDaemon(true);
        thread.start();
    }

    /** POSTs the body to sendDocument; the HTTP status. The URL (with the token) is built here and kept here. */
    private static int post(String token, String boundary, byte[] body) throws IOException {
        java.net.URL url = new java.net.URL("https://api.telegram.org/bot" + token + "/sendDocument");
        javax.net.ssl.HttpsURLConnection http = (javax.net.ssl.HttpsURLConnection) url.openConnection();
        try {
            http.setConnectTimeout(LogPayload.CONNECT_TIMEOUT_MS);
            http.setReadTimeout(LogPayload.READ_TIMEOUT_MS);
            http.setDoOutput(true);
            http.setUseCaches(false);
            http.setRequestMethod("POST");
            http.setRequestProperty("Content-Type", "multipart/form-data; boundary=" + boundary);
            http.setFixedLengthStreamingMode(body.length);
            try (OutputStream out = http.getOutputStream()) {
                out.write(body);
            }
            int code = http.getResponseCode();
            // drain the answer (not shown: it echoes the chat)
            try (InputStream in = code < 400 ? http.getInputStream() : http.getErrorStream()) {
                if (in != null) {
                    byte[] skip = new byte[4096];
                    while (in.read(skip) > 0) {
                    }
                }
            } catch (IOException ignored) {
            }
            return code;
        } finally {
            http.disconnect();
        }
    }

    /** Where port.log is: the game folder's (the launcher's current one), else the default folder. */
    static File logFile(File gameDir) {
        File log = gameDir != null ? new File(gameDir, "port.log") : null;
        if (log != null && log.isFile())
            return log;
        return new File(LauncherSettings.DEFAULT_DIR, "port.log");
    }

}
