package mu.alma.gtasa.port;

import android.content.SharedPreferences;

import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.Locale;

/**
 * v1.0.1: asks GitHub, at most once every CHECK_EVERY_MS, whether a newer release of the port is out. Its tag_name
 * is compared with the installed versionName numerically (MAJOR.MINOR.PATCH, a leading 'v' and a pre-release or build
 * suffix ignored); a newer one's html_url is shown only when it is a release page of the port's own repository
 * (RELEASES_PREFIX). Offline, a timeout, an HTTP error, GitHub's rate limit or a reply it can't read all end the
 * same way: nothing is shown and nothing is logged to the user. The network runs on a thread of its own; the answer
 * comes back through Listener on that thread (the caller posts it to its UI thread).
 *
 * Version, Release.of and isNewer are plain Java, tested on the host.
 */
final class UpdateChecker {
    static final String API_URL =
            "https://api.github.com/repos/IbnkbarProject/GTA-Extreme-Indonesia-Port-Native-Android/releases/latest";
    static final String RELEASES_PREFIX =
            "https://github.com/IbnkbarProject/GTA-Extreme-Indonesia-Port-Native-Android/releases/";
    static final int CONNECT_TIMEOUT_MS = 4000;
    static final int READ_TIMEOUT_MS = 4000;
    static final long CHECK_EVERY_MS = 6L * 60 * 60 * 1000;
    /** The reply read at most: GitHub's release JSON with its notes is a few KB. */
    static final int MAX_REPLY_BYTES = 256 * 1024;

    static final String KEY_LAST_CHECK = "update_last_check_ms";
    static final String KEY_DISMISSED = "update_dismissed_tag";

    private UpdateChecker() {
    }

    /** MAJOR.MINOR.PATCH, each 0..99999. */
    static final class Version {
        final int major, minor, patch;
        final int code;

        Version(int major, int minor, int patch) {
            this(major, minor, patch, 0);
        }

        Version(int major, int minor, int patch, int code) {
            this.code = code;
            this.major = major;
            this.minor = minor;
            this.patch = patch;
        }

        /**
         * "1.0.1", "v1.0.1", "V1.0.1", "1.0.1-beta", "1.0.1+47", and "1.0" (patch 0); null for anything else (empty,
         * letters among the numbers, a fourth part, a negative or too long number).
         */
        static Version parse(String text) {
            if (text == null)
                return null;
            String s = text.trim();
            if (s.startsWith("v") || s.startsWith("V"))
                s = s.substring(1);
            // Final release sorts after the numeric series. Keep the optional Android build code.
            if (s.equalsIgnoreCase("EOL") || s.matches("(?i)EOL\\+[0-9]{1,10}")) {
                try {
                    return new Version(100000, 0, 0, s.length() == 3 ? 0 : Integer.parseInt(s.substring(4)));
                } catch (NumberFormatException overflow) { return null; }
            }
            int cut = s.length();
            for (int i = 0; i < s.length(); i++) {
                char c = s.charAt(i);
                if (c == '-' || c == '+') {
                    cut = i;
                    break;
                }
            }
            int build = 0;
            if (cut < s.length() && s.charAt(cut) == '+') {
                String suffix = s.substring(cut + 1);
                if (suffix.matches("[0-9]{1,10}")) {
                    try { build = Integer.parseInt(suffix); }
                    catch (NumberFormatException ignored) { return null; }
                }
            }
            s = s.substring(0, cut);
            String[] parts = s.split("\\.", -1);
            if (parts.length < 2 || parts.length > 3)
                return null;
            int[] n = new int[3];
            for (int i = 0; i < parts.length; i++) {
                String p = parts[i];
                if (p.isEmpty() || p.length() > 5)
                    return null;
                for (int j = 0; j < p.length(); j++) {
                    if (p.charAt(j) < '0' || p.charAt(j) > '9')
                        return null;
                }
                n[i] = Integer.parseInt(p);
            }
            return new Version(n[0], n[1], n[2], build);
        }

        int compareTo(Version other) {
            if (major != other.major)
                return major < other.major ? -1 : 1;
            if (minor != other.minor)
                return minor < other.minor ? -1 : 1;
            if (patch != other.patch)
                return patch < other.patch ? -1 : 1;
            if (code > 0 && other.code > 0 && code != other.code)
                return code < other.code ? -1 : 1;
            return 0;
        }

        @Override
        public String toString() {
            if (major == 100000) return "EOL" + (code > 0 ? "+" + code : "");
            return major + "." + minor + "." + patch + (code > 0 ? "+" + code : "");
        }

        String label() { return major == 100000 ? toString() : "v" + toString(); }
    }

    /** A release the reply named: its version and its page. */
    static final class Release {
        final Version version;
        final String url;

        private Release(Version version, String url) {
            this.version = version;
            this.url = url;
        }

        /** null unless the tag is a version and the page one of the port's release pages. */
        static Release of(String tag, String url) {
            Version version = Version.parse(tag);
            if (version == null || !allowedUrl(url))
                return null;
            return new Release(version, url);
        }
    }

    /**
     * The port's own release pages only: https, github.com, the repository's /releases/ path, and nothing a browser
     * would read otherwise (no whitespace, quotes, angle brackets, backslashes or "..").
     */
    static boolean allowedUrl(String url) {
        if (url == null || url.length() > 512 || !url.startsWith(RELEASES_PREFIX) || url.contains(".."))
            return false;
        for (int i = 0; i < url.length(); i++) {
            char c = url.charAt(i);
            if (c <= ' ' || c >= 0x7F || c == '"' || c == '\'' || c == '<' || c == '>' || c == '\\' || c == '`')
                return false;
        }
        return true;
    }

    /** The release in GitHub's reply, or null. */
    static Release parse(String json) {
        try {
            JSONObject object = new JSONObject(json);
            if (object.optBoolean("draft", false) || object.optBoolean("prerelease", false))
                return null;
            return Release.of(object.optString("tag_name", null), object.optString("html_url", null));
        } catch (Exception e) {
            return null;
        }
    }

    /** The release, when it is newer than the installed version (a version that doesn't parse: never). */
    static Release newer(Release release, String installed) {
        Version mine = Version.parse(installed);
        if (release == null || mine == null)
            return null;
        return release.version.compareTo(mine) > 0 ? release : null;
    }

    /** True when the last check is CHECK_EVERY_MS ago or more (or in the future: a clock that was set back). */
    static boolean due(long lastCheckMs, long nowMs) {
        return lastCheckMs <= 0 || nowMs < lastCheckMs || nowMs - lastCheckMs >= CHECK_EVERY_MS;
    }

    interface Listener {
        /** release: the newer release, or null for none or for any failure. */
        void done(Release release);
    }

    /**
     * Checks on a thread of its own. force: the ABOUT tab's button, past the throttle (the 6-hour mark is written
     * either way, so a check is never more than one a tap).
     */
    static void check(final SharedPreferences prefs, final String installed, final boolean force,
            final Listener listener) {
        long now = System.currentTimeMillis();
        if (!force && !due(prefs.getLong(KEY_LAST_CHECK, 0), now))
            return;
        prefs.edit().putLong(KEY_LAST_CHECK, now).apply();
        Thread thread = new Thread(new Runnable() {
            @Override
            public void run() {
                Release found = null;
                try {
                    found = newer(parse(fetch(installed)), installed);
                } catch (Throwable ignored) {
                    found = null;
                }
                if (listener != null)
                    listener.done(found);
            }
        }, "UpdateChecker");
        thread.setDaemon(true);
        thread.start();
    }

    /** The reply's body, or null for any failure. */
    private static String fetch(String installed) {
        HttpURLConnection http = null;
        try {
            http = (HttpURLConnection) new URL(API_URL).openConnection();
            http.setConnectTimeout(CONNECT_TIMEOUT_MS);
            http.setReadTimeout(READ_TIMEOUT_MS);
            http.setInstanceFollowRedirects(false);
            http.setUseCaches(false);
            http.setRequestProperty("User-Agent",
                    "GTA-Extreme-Indonesia-Android/" + (installed != null ? installed : "?"));
            http.setRequestProperty("Accept", "application/vnd.github+json");
            if (http.getResponseCode() != 200)
                return null;
            InputStream in = http.getInputStream();
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            byte[] buffer = new byte[8192];
            for (int n; (n = in.read(buffer)) > 0; ) {
                out.write(buffer, 0, n);
                if (out.size() > MAX_REPLY_BYTES)
                    return null;
            }
            in.close();
            return new String(out.toByteArray(), "UTF-8");
        } catch (Throwable e) {
            return null;
        } finally {
            if (http != null)
                http.disconnect();
        }
    }

    /** The banner's text. */
    static String bannerText(Release release) {
        return String.format(Locale.ROOT, "Update %s tersedia \u2022 Ketuk untuk download", release.version.label());
    }
}
