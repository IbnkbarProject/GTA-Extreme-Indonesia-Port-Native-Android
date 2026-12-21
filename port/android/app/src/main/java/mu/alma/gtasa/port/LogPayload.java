package mu.alma.gtasa.port;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;
import java.util.Locale;
import java.util.Map;

/**
 * v1.0.0: the pure half of LogReporter (no Android classes, so the host tests drive it): the tail of port.log, the
 * diagnostic header, the file name, the caption, the multipart body of Telegram's sendDocument, the cooldown, and the
 * fixed sentences a failure is shown as (never an exception's own text, which can carry the request's URL).
 */
final class LogPayload {

    /** The most of port.log sent: its last 512 KB (the crash is at the end). */
    static final int MAX_LOG_BYTES = 512 * 1024;
    /** One report per this many milliseconds, per device (LauncherSettings.KEY_REPORT_LAST). */
    static final long COOLDOWN_MS = 30_000L;
    /** Telegram's caption limit. */
    static final int MAX_CAPTION = 1024;
    static final int CONNECT_TIMEOUT_MS = 15_000, READ_TIMEOUT_MS = 30_000;

    /** What the player is told. */
    static final String OK = "port.log terkirim ke developer. Terima kasih!";
    static final String ERR_NO_LOG = "port.log tidak ditemukan. Jalankan game sekali dulu.";
    static final String ERR_NOT_OFFICIAL = "Kirim log hanya tersedia di APK resmi. Pakai Salin Log.";
    static final String ERR_NETWORK = "Gagal mengirim: tidak ada koneksi internet. Coba lagi, atau pakai Salin Log.";
    static final String ERR_SERVER = "Gagal mengirim: server menolak (%d). Coba lagi nanti, atau pakai Salin Log.";
    static final String ERR_OTHER = "Gagal mengirim log. Coba lagi, atau pakai Salin Log.";

    private LogPayload() {
    }

    // ---- the request, pure -------------------------------------------------------

    /**
     * The last max bytes of data, starting after a line break when the cut falls inside a line (so the file starts
     * on a whole line), with a note that the start was cut.
     */
    static byte[] tail(byte[] data, int max) {
        if (data.length <= max)
            return data;
        int start = data.length - max;
        int nl = start;
        while (nl < data.length && nl - start < 4096 && data[nl] != '\n')
            nl++;
        if (nl < data.length && data[nl] == '\n')
            start = nl + 1;
        byte[] note = ("[... " + start + " byte awal dipotong: dikirim " + (data.length - start)
                + " byte terakhir ...]\n").getBytes(StandardCharsets.UTF_8);
        byte[] out = new byte[note.length + data.length - start];
        System.arraycopy(note, 0, out, 0, note.length);
        System.arraycopy(data, start, out, note.length, data.length - start);
        return out;
    }

    /** The diagnostic header at the top of the sent file: "key: value" lines, then a rule. */
    static String header(Map<String, String> info) {
        StringBuilder out = new StringBuilder("=== GTA Extreme Indonesia — laporan port.log ===\n");
        for (Map.Entry<String, String> e : info.entrySet())
            out.append(e.getKey()).append(": ").append(oneLine(e.getValue())).append('\n');
        out.append("=================================================\n\n");
        return out.toString();
    }

    /** port_<model>_v<versionCode>.log, the model kept to letters, digits, dot, dash and underscore. */
    static String fileName(String model, int versionCode) {
        String clean = model == null ? "" : model.trim().replaceAll("[^A-Za-z0-9._-]+", "_");
        clean = clean.replaceAll("_+", "_").replaceAll("^_|_$", "");
        if (clean.isEmpty())
            clean = "unknown";
        if (clean.length() > 40)
            clean = clean.substring(0, 40);
        return "port_" + clean + "_v" + versionCode + ".log";
    }

    /** The message under the file: the device, the version, and the player's own words (at most MAX_CAPTION). */
    static String caption(String complaint, String model, String android, String versionName, int versionCode) {
        StringBuilder out = new StringBuilder();
        out.append("EOL".equals(versionName) ? "GTA IND " : "GTA IND v").append(versionName).append(" (").append(versionCode).append(") · ")
                .append(model == null ? "?" : model).append(" · Android ").append(android == null ? "?" : android);
        String words = complaint == null ? "" : complaint.trim();
        if (!words.isEmpty())
            out.append("\n\nKeluhan: ").append(words);
        String text = out.toString();
        if (text.length() > MAX_CAPTION)
            text = text.substring(0, MAX_CAPTION - 1) + "\u2026";
        return text;
    }

    /** The multipart/form-data body of sendDocument: chat_id, caption and the document. */
    static byte[] multipart(String boundary, String chatId, String caption, String fileName, byte[] file) {
        ByteArrayOutputStream out = new ByteArrayOutputStream(file.length + 1024);
        String dash = "--" + boundary + "\r\n";
        write(out, dash + "Content-Disposition: form-data; name=\"chat_id\"\r\n\r\n" + chatId + "\r\n");
        write(out, dash + "Content-Disposition: form-data; name=\"caption\"\r\n"
                + "Content-Type: text/plain; charset=utf-8\r\n\r\n" + caption + "\r\n");
        write(out, dash + "Content-Disposition: form-data; name=\"document\"; filename=\"" + fileName + "\"\r\n"
                + "Content-Type: text/plain; charset=utf-8\r\n\r\n");
        out.write(file, 0, file.length);
        write(out, "\r\n--" + boundary + "--\r\n");
        return out.toByteArray();
    }

    private static void write(ByteArrayOutputStream out, String text) {
        byte[] b = text.getBytes(StandardCharsets.UTF_8);
        out.write(b, 0, b.length);
    }

    /** Milliseconds until the next report is allowed (0: now). A clock set back does not lock it. */
    static long cooldownLeft(long now, long last) {
        if (last <= 0 || now < last)
            return 0;
        long left = COOLDOWN_MS - (now - last);
        return left > 0 ? left : 0;
    }

    /**
     * The sentence for a failure: never the exception's own text (an HttpsURLConnection error carries the URL, and
     * with it the token), only one of the fixed sentences. httpCode: the server's answer, or 0 for none.
     */
    static String sanitize(Throwable error, int httpCode) {
        if (httpCode >= 400)
            return String.format(Locale.ROOT, ERR_SERVER, httpCode);
        if (error instanceof java.net.UnknownHostException || error instanceof java.net.SocketTimeoutException
                || error instanceof java.net.ConnectException || error instanceof java.net.NoRouteToHostException)
            return ERR_NETWORK;
        return ERR_OTHER;
    }

    private static String oneLine(String value) {
        return value == null ? "" : value.replace('\r', ' ').replace('\n', ' ');
    }

    /** The file's last max bytes (without reading the whole of a large log), or null. */
    static byte[] readTail(File file, int max) {
        if (file == null || !file.isFile())
            return null;
        try (RandomAccessFile in = new RandomAccessFile(file, "r")) {
            long length = in.length();
            // a little more than max, so tail() can start on a whole line
            long from = Math.max(0L, length - max - 4096L);
            byte[] data = new byte[(int) (length - from)];
            in.seek(from);
            in.readFully(data);
            return tail(data, max);
        } catch (IOException e) {
            return null;
        }
    }

    /** A whole small file (the host tests read the sent body back with it). */
    static byte[] readAll(File file) throws IOException {
        try (InputStream in = new FileInputStream(file)) {
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            byte[] buffer = new byte[8192];
            int n;
            while ((n = in.read(buffer)) > 0)
                out.write(buffer, 0, n);
            return out.toByteArray();
        }
    }
}
