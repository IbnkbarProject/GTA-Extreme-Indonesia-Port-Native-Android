package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;

/**
 * v1.1.0 (55) P08: how the last session of an installation ended, from three witnesses, none of them guessed:
 * the launcher's launch.json (that a session started, its id), the game's .gtaind/session.json (the last stage it
 * reached: native-init, menu, in-game, background, exit; session_stage.h) and .gtaind/crash.marker (the crash
 * handler's, written in the signal handler). The verdicts are written to .gtaind/sessions.log, one line a session.
 * Pure java.io: host-tested. Nothing here deletes the player's files.
 */
final class SessionTracker {
    static final String SESSION = ".gtaind/session.json";
    static final String MARKER = ".gtaind/crash.marker";
    static final String LOG = ".gtaind/sessions.log";
    static final String LAUNCH_PROFILE = ".gtaind/profiles/launch.ini";
    static final String LAUNCH_SESSION = ".gtaind/profiles/launch.session";
    static final String LAST_GOOD = ".gtaind/profiles/last_good.ini";
    static final int KEEP_LINES = 200;

    enum Outcome {
        NORMAL("normal"),             // the game reached its exit
        CRASH("crash"),               // the crash handler wrote its marker for this session
        STARTUP_FAILURE("startup"),   // the session never reached the menu
        SUSPECTED("suspected"),       // it ended in the foreground with no exit and no crash report
        ANDROID_KILL("android-kill"), // it ended in the background (Android reclaims backgrounded apps)
        UNKNOWN("unknown"),           // the witnesses disagree or cannot be read
        RUNNING("running");           // the game process is still alive: nothing to say yet

        final String id;

        Outcome(String id) {
            this.id = id;
        }

        static Outcome byId(String id) {
            for (Outcome o : values())
                if (o.id.equals(id))
                    return o;
            return UNKNOWN;
        }

        boolean failure() {
            return this == CRASH || this == STARTUP_FAILURE || this == SUSPECTED;
        }

        String label() {
            switch (this) {
                case NORMAL: return "selesai normal";
                case CRASH: return "crash (tercatat penangan crash)";
                case STARTUP_FAILURE: return "gagal memulai";
                case SUSPECTED: return "sesi berakhir tanpa laporan crash";
                case ANDROID_KILL: return "ditutup Android saat di latar belakang";
                case RUNNING: return "masih berjalan";
                default: return "tidak diketahui";
            }
        }
    }

    /** A verdict and what it rests on. */
    static final class Verdict {
        final Outcome outcome;
        final String stage, detail;

        Verdict(Outcome outcome, String stage, String detail) {
            this.outcome = outcome;
            this.stage = stage == null ? "" : stage;
            this.detail = detail == null ? "" : detail;
        }
    }

    private SessionTracker() {
    }

    /** "key=value" lines of the crash marker (session, stage, signal), or null when it is not one */
    static Map<String, String> parseMarker(String text) {
        if (text == null || !text.startsWith("gtaind-crash 1\n") || text.length() > 4096)
            return null;
        Map<String, String> out = new java.util.HashMap<String, String>();
        for (String line : text.split("\n")) {
            int eq = line.indexOf('=');
            if (eq > 0)
                out.put(line.substring(0, eq), line.substring(eq + 1));
        }
        return out;
    }

    /**
     * The verdict on the launch's session. session: session.json's text (null when missing); marker: crash.marker's
     * (null when missing); running: the game process is alive.
     */
    static Verdict classify(LaunchConfiguration launch, String session, String marker, boolean running) {
        if (launch == null)
            return new Verdict(Outcome.UNKNOWN, "", "tidak ada catatan peluncuran");
        if (running)
            return new Verdict(Outcome.RUNNING, "", "");
        Map<String, String> crash = parseMarker(marker);
        if (crash != null && launch.sessionId.equals(crash.get("session")))
            return new Verdict(Outcome.CRASH, crash.get("stage"), "sinyal " + crash.get("signal"));
        Map<String, Object> s = null;
        if (session != null) {
            try {
                s = MiniJson.object(session);
            } catch (IllegalArgumentException e) {
                return new Verdict(Outcome.UNKNOWN, "", "session.json rusak");
            }
        }
        if (s == null || !launch.sessionId.equals(MiniJson.str(s, "sessionId", "")))
            return new Verdict(Outcome.STARTUP_FAILURE, "launch", "engine game tidak sampai berjalan");
        String stage = MiniJson.str(s, "stage", "");
        switch (stage) {
            case "exit":
                return new Verdict(Outcome.NORMAL, stage, "");
            case "background":
                return new Verdict(Outcome.ANDROID_KILL, stage, "");
            case "in-game":
            case "menu":
                return new Verdict(Outcome.SUSPECTED, stage, "berhenti saat di layar tanpa laporan crash");
            case "native-init":
                return new Verdict(Outcome.STARTUP_FAILURE, stage, "berhenti sebelum menu");
            default:
                return new Verdict(Outcome.UNKNOWN, stage, "tahap tidak dikenal");
        }
    }

    /** One line of sessions.log. */
    static final class Record {
        final long time;
        final String sessionId, installationId, stage, detail;
        final Outcome outcome;

        Record(long time, String sessionId, String installationId, Outcome outcome, String stage, String detail) {
            this.time = time;
            this.sessionId = sessionId;
            this.installationId = installationId;
            this.outcome = outcome;
            this.stage = stage;
            this.detail = detail;
        }

        String line() {
            return time + "\t" + clean(sessionId) + "\t" + clean(installationId) + "\t" + outcome.id + "\t"
                    + clean(stage) + "\t" + clean(detail);
        }

        static Record parse(String line) {
            String[] f = line.split("\t", -1);
            if (f.length != 6)
                return null;
            try {
                return new Record(Long.parseLong(f[0]), f[1], f[2], Outcome.byId(f[3]), f[4], f[5]);
            } catch (NumberFormatException e) {
                return null;
            }
        }
    }

    private static String clean(String s) {
        return s == null ? "" : s.replace('\t', ' ').replace('\n', ' ').replace('\r', ' ');
    }

    /** sessions.log, oldest first (bad lines skipped) */
    static List<Record> history(File game) {
        List<Record> out = new ArrayList<Record>();
        String text = AtomicText.read(new File(game, LOG));
        if (text == null)
            return out;
        for (String line : text.split("\n")) {
            Record r = Record.parse(line);
            if (r != null)
                out.add(r);
        }
        return out;
    }

    /**
     * The launch's verdict written once (a session already in the log is left as it is) and the log kept to its
     * last KEEP_LINES lines. Returns the verdict recorded now, null when there was nothing new to record.
     */
    static Record record(File game, LaunchConfiguration launch, Verdict v, long now) {
        if (launch == null || v.outcome == Outcome.RUNNING)
            return null;
        List<Record> all = history(game);
        for (Record r : all)
            if (r.sessionId.equals(launch.sessionId))
                return null;
        Record r = new Record(now, launch.sessionId, launch.installationId, v.outcome, v.stage, v.detail);
        all.add(r);
        StringBuilder text = new StringBuilder();
        for (int i = Math.max(0, all.size() - KEEP_LINES); i < all.size(); i++)
            text.append(all.get(i).line()).append('\n');
        if (!AtomicText.write(new File(game, LOG), text.toString()))
            return null;
        // a session that ran its course makes its profile the last known good one (the profile it started with:
        // launch.ini is that session's only when launch.session names it)
        if ((v.outcome == Outcome.NORMAL || v.outcome == Outcome.ANDROID_KILL)
                && launch.sessionId.equals(AtomicText.read(new File(game, LAUNCH_SESSION)))) {
            File launched = new File(game, LAUNCH_PROFILE);
            byte[] profile = launched.isFile() && launched.length() <= ModProfiles.MAX_FILE
                    ? SaveManager.readAll(launched, ModProfiles.MAX_FILE) : null;
            if (profile != null)
                writeLatin1(new File(game, LAST_GOOD), new String(profile, StandardCharsets.ISO_8859_1));
        }
        return r;
    }

    /** Unreported foreground exits alone cannot prove a crash loop. Keep them in history. */
    static boolean repeatedFailures(File game, String installationId, int n) {
        List<Record> all = history(game);
        int seen = 0;
        boolean confirmed = false;
        for (int i = all.size() - 1; i >= 0 && seen < n; i--) {
            Record r = all.get(i);
            if (!r.installationId.equals(installationId == null ? "" : installationId))
                continue;
            if (!r.outcome.failure())
                return false;
            if (r.outcome == Outcome.CRASH || r.outcome == Outcome.STARTUP_FAILURE)
                confirmed = true;
            seen++;
        }
        return confirmed && seen >= n;
    }

    /**
     * modloader.ini as this launch starts it, with the session it belongs to: promoted to the last known good one
     * when that session ends well. The launcher records the previous session's verdict before calling this.
     */
    static boolean rememberLaunchProfile(File game, String sessionId) {
        String text = ModProfiles.read(game);
        new File(game, LAUNCH_SESSION).delete();
        if (text == null || sessionId == null || sessionId.isEmpty())
            return false;
        return writeLatin1(new File(game, LAUNCH_PROFILE), text)
                && AtomicText.write(new File(game, LAUNCH_SESSION), sessionId);
    }

    /** a launch whose profile proves nothing (Safe Mode): no session will promote launch.ini */
    static void forgetLaunchProfile(File game) {
        new File(game, LAUNCH_SESSION).delete();
    }

    static boolean hasLastGood(File game) {
        return new File(game, LAST_GOOD).isFile();
    }

    /** the last known good modloader.ini back (the current one kept in the profile backups first) */
    static String restoreLastGood(File game, long now) {
        File f = new File(game, LAST_GOOD);
        byte[] b = f.isFile() && f.length() <= ModProfiles.MAX_FILE ? SaveManager.readAll(f, ModProfiles.MAX_FILE)
                : null;
        if (b == null)
            return "belum ada profil yang terakhir berjalan baik";
        return ModProfiles.write(game, new String(b, StandardCharsets.ISO_8859_1), now);
    }

    private static boolean writeLatin1(File f, String text) {
        File parent = f.getParentFile();
        if (parent != null && !parent.isDirectory() && !parent.mkdirs())
            return false;
        File temporary = new File(parent, f.getName() + ".tmp");
        try (FileOutputStream out = new FileOutputStream(temporary)) {
            out.write(text.getBytes(StandardCharsets.ISO_8859_1));
        } catch (IOException | SecurityException e) {
            temporary.delete();
            return false;
        }
        if (!temporary.renameTo(f) && !(f.delete() && temporary.renameTo(f))) {
            temporary.delete();
            return false;
        }
        return true;
    }

    /**
     * The diagnostic log the player exports: the device lines, the installation's last sessions (newest first, at
     * most 20), the last crash report and the end of port.log (at most maxLog characters).
     */
    static String diagnostic(String header, List<Record> history, String installationId, String log, int maxLog) {
        StringBuilder out = new StringBuilder();
        out.append("GTA Extreme Indonesia - log diagnostik\n").append(header == null ? "" : header).append('\n');
        out.append("== sesi terakhir ==\n");
        int shown = 0;
        for (int i = history.size() - 1; i >= 0 && shown < 20; i--) {
            Record r = history.get(i);
            if (installationId != null && !r.installationId.equals(installationId))
                continue;
            out.append(r.time).append("  ").append(r.outcome.label())
                    .append(r.stage.isEmpty() ? "" : "  (tahap " + r.stage + ")")
                    .append(r.detail.isEmpty() ? "" : "  " + r.detail).append('\n');
            shown++;
        }
        if (shown == 0)
            out.append("(belum ada)\n");
        String crash = crashReport(log);
        out.append("== laporan crash terakhir ==\n").append(crash == null ? "(tidak ada)\n" : crash);
        out.append("== akhir port.log ==\n");
        if (log == null)
            out.append("(port.log tidak ada)\n");
        else
            out.append(log.length() > maxLog ? log.substring(log.length() - maxLog) : log);
        return out.toString();
    }

    /**
     * The last crash report of a port.log's tail: from its last "*** CRASH:" line to "*** CRASH END" (or the end),
     * with the session's first line ("==== ... ====") above it when there is one. null without a crash.
     */
    static String crashReport(String log) {
        if (log == null)
            return null;
        int at = log.lastIndexOf("*** CRASH:");
        if (at < 0)
            return null;
        int end = log.indexOf("*** CRASH END", at);
        end = end < 0 ? log.length() : Math.min(log.length(), log.indexOf('\n', end) < 0 ? log.length()
                : log.indexOf('\n', end) + 1);
        int session = log.lastIndexOf("\n==== ", at);
        if (session < 0 && log.startsWith("==== "))
            session = -1;
        else if (session >= 0)
            session++;
        else
            session = -2;
        String head = "";
        if (session != -2) {
            int from = Math.max(0, session), lineEnd = log.indexOf('\n', from);
            head = log.substring(from, lineEnd < 0 || lineEnd >= at ? at : lineEnd + 1);
        }
        return head + log.substring(at, end);
    }
}
