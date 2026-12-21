// PRODUCTION: SaveManager.java SessionTracker.java ModProfiles.java GameFolder.java ModInstallPlanner.java ModArchive.java ModManifest.java ModFiles.java MiniJson.java AtomicText.java LaunchConfiguration.java ModControls.java
package mu.alma.gtasa.port;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;
import java.util.zip.ZipEntry;
import java.util.zip.ZipOutputStream;

/** v1.1.0 (55) P08: Save Manager and Crash Recovery (REG-151..REG-158, REG-161, REG-162). */
public class SaveRecoveryTest {
    static File scratch;
    static final File REFERENCE_SAVE = new File("C:/Users/Administrator/Documents/GTA San Andreas User Files/GTASAsf2.b");

    static void write(File f, byte[] b) throws IOException {
        f.getParentFile().mkdirs();
        try (FileOutputStream out = new FileOutputStream(f)) {
            out.write(b);
        }
    }

    static void write(File f, String s) throws IOException {
        write(f, s.getBytes(StandardCharsets.ISO_8859_1));
    }

    static String text(File f) throws IOException {
        return new String(Files.readAllBytes(f.toPath()), StandardCharsets.ISO_8859_1);
    }

    /** a save as GenericSave writes one: BLOCK, version, the mission name, SYSTEMTIME, padding, the checksum */
    static byte[] save(String mission, int fill) {
        byte[] b = new byte[(int) SaveManager.SAVE_SIZE];
        Arrays.fill(b, (byte) fill);
        System.arraycopy("BLOCK".getBytes(StandardCharsets.US_ASCII), 0, b, 0, 5);
        b[5] = 0x35;
        b[6] = (byte) 0xda;
        byte[] name = mission.getBytes(StandardCharsets.ISO_8859_1);
        Arrays.fill(b, 9, 9 + 100, (byte) 0);
        System.arraycopy(name, 0, b, 9, name.length);
        int t = 5 + 0x11e;
        int[] st = {2026, 12, 6, 19, 21, 30, 5, 0};
        for (int i = 0; i < st.length; i++) {
            b[t + 2 * i] = (byte) st[i];
            b[t + 2 * i + 1] = (byte) (st[i] >> 8);
        }
        for (int block = 1; block < 28; block++)
            System.arraycopy("BLOCK".getBytes(StandardCharsets.US_ASCII), 0, b, 317 + (block - 1) * 1000, 5);
        long sum = 0;
        for (int i = 0; i < b.length - 4; i++)
            sum += b[i] & 0xff;
        for (int i = 0; i < 4; i++)
            b[b.length - 4 + i] = (byte) (sum >> (8 * i));
        return b;
    }

    static void deleteTree(File f) {
        File[] kids = f.listFiles();
        if (kids != null)
            for (File k : kids)
                deleteTree(k);
        f.delete();
    }

    static File game(String name) throws IOException {
        File g = new File(scratch, name);
        write(new File(g, "user/GTASAsf1.b"), save("Tamat", 1));
        write(new File(g, "user/GTASAsf3.b"), save("Big Smoke", 2));
        write(new File(g, "user/DYOM1.dat"), "dyom one");
        write(new File(g, "user/DYOM10.dat"), "dyom ten");
        write(new File(g, "user/hud_layout.ini"), "[hud]\nradar=1\n");
        write(new File(g, "user/gta_sa.set"), "settings");
        write(new File(g, "user/Gallery/pic.jpg"), "not a save");
        write(new File(g, "modloader/modloader.ini"), "[Folder.Config]\r\nProfile = Default\r\n");
        write(new File(g, "moonloader/hud.ini"), "[cfg]");
        write(new File(g, "moonloader/config/sein/opsi.ini"), "[x]");
        write(new File(g, "moonloader/hud.lua"), "script, not config");
        return g;
    }

    static LaunchConfiguration launch(String session, String inst) {
        return new LaunchConfiguration(session, inst, "/g", "Default", false, 55, 1);
    }

    public static void main(String[] args) throws Exception {
        scratch = Files.createTempDirectory("gtaind_p08_").toFile();
        try {
            run();
        } finally {
            deleteTree(scratch);
        }
        Check.finish("SaveRecovery");
    }

    static void run() throws Exception {
        Check.begin("categories are fixed lists of paths: nothing else is backed up, imported or restored", "REG-151");
        File g = game("g1");
        Check.eq(SaveManager.filesOf(g, SaveManager.Category.SAVES), Arrays.asList("user/GTASAsf1.b",
                "user/GTASAsf3.b"), "saves");
        Check.eq(SaveManager.filesOf(g, SaveManager.Category.DYOM), Arrays.asList("user/DYOM1.dat",
                "user/DYOM10.dat"), "DYOM");
        Check.eq(SaveManager.filesOf(g, SaveManager.Category.HUD), Collections.singletonList("user/hud_layout.ini"),
                "HUD");
        Check.eq(SaveManager.filesOf(g, SaveManager.Category.PROFILES),
                Collections.singletonList("modloader/modloader.ini"), "profiles");
        Check.eq(SaveManager.filesOf(g, SaveManager.Category.LUA), Arrays.asList("moonloader/config/sein/opsi.ini",
                "moonloader/hud.ini"), "Lua config, not scripts");
        Check.eq(SaveManager.filesOf(g, SaveManager.Category.SETTINGS), Collections.singletonList("user/gta_sa.set"),
                "settings");
        for (String bad : new String[]{"../user/GTASAsf1.b", "/user/GTASAsf1.b", "user\\GTASAsf1.b",
                "user/GTASAsf9.b", "user/./GTASAsf1.b", "user//GTASAsf1.b", "user/.gtaind/x", "user/GTASAsf1.b.bak",
                "user/DYOM100.dat", "moonloader/hud.lua", "moonloader/config/../../x.ini"})
            Check.that(!SaveManager.allowed(SaveManager.Category.SAVES, bad)
                    && !SaveManager.allowed(SaveManager.Category.DYOM, bad)
                    && !SaveManager.allowed(SaveManager.Category.LUA, bad), "refused: " + bad);
        Check.that(SaveManager.allowed(SaveManager.Category.SAVES, "USER/gtasasf8.B"), "case-insensitive");

        Check.begin("a save checks itself as CheckDataNotCorrupt does; the real reference save (read only)",
                "REG-152");
        SaveManager.SaveInfo s = SaveManager.inspectSave(save("Big Smoke", 7));
        Check.that(s.valid() && s.mission.equals("Big Smoke") && s.year == 2026 && s.month == 12 && s.day == 19 && s.hour == 21 && s.minute == 30,
                s.line());
        byte[] broken = save("X", 3);
        broken[1000] ^= 1;
        Check.that(!SaveManager.inspectSave(broken).checksumOk, "one byte changed: checksum fails");
        Check.that(!SaveManager.inspectSave(Arrays.copyOf(save("X", 3), 1000)).sizeOk, "short file");
        byte[] notTag = save("X", 3);
        notTag[0] = 'Z';
        Check.that(!SaveManager.inspectSave(notTag).tagOk, "no BLOCK tag");
        Check.that(SaveManager.inspectSave(new byte[0]).line().contains("ukuran"), "empty file explained");
        if (REFERENCE_SAVE.isFile()) {
            long before = REFERENCE_SAVE.lastModified();
            SaveManager.SaveInfo ref = SaveManager.inspectSave(REFERENCE_SAVE);
            Check.that(ref.valid() && ref.mission.equals("Sudah Tamat"), "GTASAsf2.b: " + ref.line());
            Check.that(REFERENCE_SAVE.lastModified() == before, "reference untouched");
        } else {
            System.out.println("SKIP reference save: not on this machine");
        }

        Check.begin("backup: copies checked, manifest last, unchanged skipped, partial folders never used", "REG-153");
        SaveManager.Result r = SaveManager.backup(g, "inst-a", SaveManager.Category.SAVES, "manual", false, 1000);
        Check.that(r.error == null && r.backup != null && r.backup.files.size() == 2, String.valueOf(r.error));
        Check.that(SaveManager.verify(SaveManager.read(r.backup.dir)) == null, "verifies");
        Check.eq(r.backup.dir.getParentFile().getParentFile().getName(), "inst-a", "under its installation");
        Check.that(SaveManager.backup(g, "inst-a", SaveManager.Category.SAVES, "auto", true, 2000).backup == null,
                "unchanged: not backed up again");
        File empty = new File(scratch, "empty");
        empty.mkdirs();
        SaveManager.Result none = SaveManager.backup(empty, "x", SaveManager.Category.SAVES, "manual", false, 1);
        Check.that(none.backup == null && none.error == null, "nothing to back up");
        File partial = new File(g, ".gtaind/backups/inst-a/saves/3000-manual.partial");
        write(new File(partial, "files/user/GTASAsf1.b"), "half");
        File noManifest = new File(g, ".gtaind/backups/inst-a/saves/3001-manual");
        write(new File(noManifest, "files/user/GTASAsf1.b"), "no manifest");
        List<SaveManager.Backup> all = SaveManager.list(g, "inst-a");
        SaveManager.Backup unfinished = null;
        for (SaveManager.Backup x : all)
            if (!x.usable())
                unfinished = x;
        Check.that(all.size() == 2 && unfinished != null && unfinished.dir.equals(noManifest),
                "partial hidden, unfinished shown");
        Check.that(SaveManager.restore(g, unfinished, "inst-a", false, null, 4000).error != null,
                "an unfinished backup is never restored");
        File copy = new File(r.backup.dir, "files/user/GTASAsf3.b");
        byte[] keep = Files.readAllBytes(copy.toPath());
        write(copy, "tampered");
        Check.that(SaveManager.verify(SaveManager.read(r.backup.dir)).contains("berubah"), "tampering detected");
        write(copy, keep);
        String evil = "{\"schema\": 1, \"installationId\": \"inst-a\", \"category\": \"saves\", \"kind\": \"manual\","
                + " \"createdAt\": 1, \"files\": [{\"path\": \"../../../outside.b\", \"sha256\": \""
                + "0000000000000000000000000000000000000000000000000000000000000000\", \"size\": 1}]}";
        Check.that(!SaveManager.parseManifest(null, evil).usable(), "a manifest naming a path outside: refused");
        Check.that(!SaveManager.parseManifest(null, evil.replace("../../../outside.b", "user/hud_layout.ini"))
                .usable(), "a path of another category: refused");
        Check.that(!SaveManager.parseManifest(null, "{not json").usable(), "broken JSON: refused");
        File target = new File(scratch, "copy-target.b");
        Check.that(!SaveManager.copyChecked(new File(g, "user/GTASAsf1.b"), target, r.backup.files.get(1).sha)
                && !target.exists(), "a copy not matching the expected hash: refused and removed");
        Check.that(SaveManager.copyChecked(new File(g, "user/GTASAsf1.b"), target, r.backup.files.get(0).sha)
                && target.isFile(), "a matching copy");
        target.delete();

        Check.begin("restore: checked, the current file backed up first, renamed over; a failure puts all back",
                "REG-154");
        write(new File(g, "user/GTASAsf1.b"), save("Lain", 9));
        write(new File(g, "user/GTASAsf3.b"), save("Slot tiga baru", 4));
        byte[] current3 = Files.readAllBytes(new File(g, "user/GTASAsf3.b").toPath());
        SaveManager.Backup b = SaveManager.read(r.backup.dir);
        SaveManager.Result rr = SaveManager.restore(g, b, "inst-a", false,
                Collections.singletonList("user/GTASAsf1.b"), 5000);
        Check.that(rr.error == null, String.valueOf(rr.error));
        Check.eq(SaveManager.inspectSave(new File(g, "user/GTASAsf1.b")).mission, "Tamat", "slot 1 back");
        Check.that(Arrays.equals(Files.readAllBytes(new File(g, "user/GTASAsf3.b").toPath()), current3),
                "slot 3 not chosen: untouched");
        Check.that(rr.backup != null && rr.backup.kind.equals("pre-restore"), "what it replaced was backed up");
        Check.that(text(new File(rr.backup.dir, "files/user/GTASAsf1.b")).contains("Lain"), "the replaced copy");
        Check.that(!new File(g, "user/GTASAsf1.b.gtaind-new").exists()
                && !new File(g, "user/GTASAsf1.b.gtaind-old").exists(), "no leftovers");
        File tampered = new File(b.dir, "files/user/GTASAsf3.b");
        byte[] good3 = Files.readAllBytes(tampered.toPath());
        byte[] bad3 = good3.clone();
        bad3[100] ^= 1;
        write(tampered, bad3);
        int before = SaveManager.list(g, "inst-a").size();
        byte[] slot1 = Files.readAllBytes(new File(g, "user/GTASAsf1.b").toPath());
        SaveManager.Result t3 = SaveManager.restore(g, b, "inst-a", false, null, 5500);
        Check.that(t3.error != null && t3.error.contains("berubah") && t3.backup == null
                && SaveManager.list(g, "inst-a").size() == before
                && Arrays.equals(Files.readAllBytes(new File(g, "user/GTASAsf1.b").toPath()), slot1),
                "a tampered backup: refused before anything is backed up or replaced");
        write(tampered, good3);
        Check.that(SaveManager.restore(g, b, "inst-b", false, null, 6000).error.contains("instalasi lain"),
                "another installation's: asks");
        Check.that(SaveManager.restore(g, b, "inst-b", true, null, 6001).error == null, "after consent");
        // a failure mid-way: the second target is a folder, so its rename fails; the first is put back
        File g2 = game("g2");
        SaveManager.Backup b2 = SaveManager.backup(g2, "i", SaveManager.Category.DYOM, "manual", false, 1).backup;
        write(new File(g2, "user/DYOM1.dat"), "changed one");
        new File(g2, "user/DYOM10.dat").delete();
        new File(g2, "user/DYOM10.dat").mkdirs();
        write(new File(g2, "user/DYOM10.dat/blocker"), "x");
        SaveManager.Result fail = SaveManager.restore(g2, b2, "i", false, null, 2);
        Check.that(fail.error != null, "failed");
        Check.eq(text(new File(g2, "user/DYOM1.dat")), "changed one", "the first file put back as it was");
        Check.that(new File(g2, "user/DYOM10.dat/blocker").isFile(), "nothing else touched");

        Check.begin("retention keeps the newest automatic backups; delete stays inside .gtaind/backups", "REG-155");
        File g3 = game("g3");
        for (int i = 0; i < 8; i++) {
            write(new File(g3, "user/hud_layout.ini"), "[hud]\nv=" + i + "\n");
            Check.that(SaveManager.backup(g3, "i", SaveManager.Category.HUD, "auto", true, 100 + i).backup != null,
                    "auto " + i);
        }
        SaveManager.backup(g3, "i", SaveManager.Category.HUD, "manual", false, 50);
        Check.eq(SaveManager.prune(g3, "i", SaveManager.Category.HUD, 3), 5, "five oldest automatic removed");
        List<SaveManager.Backup> left = SaveManager.list(g3, "i");
        Check.eq(left.size(), 4, "three automatic + the manual one");
        Check.that(left.get(left.size() - 1).kind.equals("manual"), "manual kept");
        SaveManager.Backup outsider = new SaveManager.Backup(new File(g3, "user"));
        Check.that(SaveManager.deleteBackup(g3, outsider) != null && new File(g3, "user/hud_layout.ini").isFile(),
                "a folder outside the backups is never deleted");
        Check.that(SaveManager.deleteBackup(g3, left.get(0)) == null && !left.get(0).dir.exists(), "delete");

        Check.begin("export/import: the ZIP is read as untrusted; an import remembers where it came from",
                "REG-156");
        ByteArrayOutputStream zip = new ByteArrayOutputStream();
        Check.that(SaveManager.export(b, zip) == null, "export");
        File g4 = game("g4");
        SaveManager.Result im = SaveManager.importZip(g4, "inst-c", new ByteArrayInputStream(zip.toByteArray()), 77);
        Check.that(im.error == null && im.backup.kind.equals("import") && im.backup.fromInstallation.equals("inst-a"),
                String.valueOf(im.error));
        Check.that(SaveManager.verify(SaveManager.read(im.backup.dir)) == null, "stored and verified");
        Check.that(SaveManager.restore(g4, SaveManager.read(im.backup.dir), "inst-c", false, null, 78).error
                .contains("instalasi lain"), "restoring it asks first");
        Check.that(SaveManager.importZip(g4, "x", new ByteArrayInputStream(zipOf("files/user/GTASAsf1.b", "x")), 1)
                .error.contains("manifest.json bukan yang pertama"), "no manifest first");
        String manifest = SaveManager.manifestJson(b);
        Check.that(SaveManager.importZip(g4, "x", new ByteArrayInputStream(zipOf("manifest.json", manifest,
                "files/../../evil.b", "x")), 2).error != null, "an entry outside its files");
        byte[] real1 = Files.readAllBytes(new File(b.dir, "files/user/GTASAsf1.b").toPath());
        real1[500] ^= 1;
        Check.that(SaveManager.importZip(g4, "x", new ByteArrayInputStream(zipOf("manifest.json", manifest,
                "files/user/GTASAsf1.b", new String(real1, StandardCharsets.ISO_8859_1))), 3).error
                .contains("hash file tidak cocok"), "same size, content not matching its hash");
        Check.that(SaveManager.importZip(g4, "x", new ByteArrayInputStream(zipOf("manifest.json", manifest)), 4)
                .error.contains("tidak lengkap"), "missing files");
        Check.that(SaveManager.importZip(g4, "x", new ByteArrayInputStream("not a zip".getBytes()), 5).error != null,
                "not a ZIP");
        String[] leftovers = new File(g4, ".gtaind/backups/x/saves").list();
        Check.that(leftovers == null || leftovers.length == 0, "a refused import leaves nothing");

        Check.begin("session verdicts from launch.json, session.json and the crash marker; never guessed", "REG-157");
        LaunchConfiguration l = launch("s1", "inst-a");
        Check.eq(SessionTracker.classify(l, null, null, true).outcome, SessionTracker.Outcome.RUNNING, "running");
        Check.eq(SessionTracker.classify(l, null, null, false).outcome, SessionTracker.Outcome.STARTUP_FAILURE,
                "no session.json");
        Check.eq(SessionTracker.classify(l, sess("old", "exit"), null, false).outcome,
                SessionTracker.Outcome.STARTUP_FAILURE, "an older session's file");
        Check.eq(SessionTracker.classify(l, sess("s1", "native-init"), null, false).outcome,
                SessionTracker.Outcome.STARTUP_FAILURE, "stopped before the menu");
        Check.eq(SessionTracker.classify(l, sess("s1", "exit"), null, false).outcome, SessionTracker.Outcome.NORMAL,
                "exit");
        Check.eq(SessionTracker.classify(l, sess("s1", "background"), null, false).outcome,
                SessionTracker.Outcome.ANDROID_KILL, "background");
        Check.eq(SessionTracker.classify(l, sess("s1", "in-game"), null, false).outcome,
                SessionTracker.Outcome.SUSPECTED, "in game, no exit, no marker");
        SessionTracker.Verdict v = SessionTracker.classify(l, sess("s1", "in-game"),
                "gtaind-crash 1\nsession=s1\nstage=in-game\nsignal=11\n", false);  // FormatMarker's bytes
        Check.that(v.outcome == SessionTracker.Outcome.CRASH && v.detail.equals("sinyal 11"), "the marker wins");
        Check.eq(SessionTracker.classify(l, sess("s1", "exit"), "gtaind-crash 1\nsession=other\nsignal=11\n", false)
                .outcome, SessionTracker.Outcome.NORMAL, "another session's marker is not this one's");
        Check.eq(SessionTracker.classify(l, "{broken", null, false).outcome, SessionTracker.Outcome.UNKNOWN, "broken");
        Check.eq(SessionTracker.classify(l, sess("s1", "warp"), null, false).outcome, SessionTracker.Outcome.UNKNOWN,
                "unknown stage");
        Check.that(SessionTracker.parseMarker("session=s1\n") == null, "a marker without its header");

        Check.begin("history once per session, repeated failures per installation, last known good profile",
                "REG-158");
        File g5 = game("g5");
        write(new File(g5, "modloader/modloader.ini"), "[Folder.Config]\r\nProfile = Bagus\r\n[Profiles.Bagus.Config]"
                + "\r\n; caf\u00e9\r\n");
        Check.that(SessionTracker.rememberLaunchProfile(g5, "a"), "launch profile kept");
        Check.that(SessionTracker.record(g5, launch("a", "i"), new SessionTracker.Verdict(SessionTracker.Outcome.NORMAL,
                "exit", ""), 1) != null, "recorded");
        Check.that(SessionTracker.record(g5, launch("a", "i"), new SessionTracker.Verdict(SessionTracker.Outcome.CRASH,
                "", ""), 2) == null, "once per session");
        Check.that(SessionTracker.hasLastGood(g5) && text(new File(g5, SessionTracker.LAST_GOOD)).contains("caf\u00e9"),
                "a normal session's profile is the last good one (bytes kept)");
        write(new File(g5, "modloader/modloader.ini"), "[Folder.Config]\r\nProfile = Rusak\r\n");
        SessionTracker.rememberLaunchProfile(g5, "b");
        SessionTracker.record(g5, launch("b", "i"), new SessionTracker.Verdict(SessionTracker.Outcome.CRASH, "", ""), 3);
        Check.that(!SessionTracker.repeatedFailures(g5, "i", 2), "one failure");
        File uncertain = new File(g5, "uncertain");
        for (int i = 0; i < 3; i++)
            SessionTracker.record(uncertain, launch("u" + i, "i"),
                    new SessionTracker.Verdict(SessionTracker.Outcome.SUSPECTED, "in-game", ""), i + 1);
        Check.that(SessionTracker.history(uncertain).size() == 3
                && !SessionTracker.repeatedFailures(uncertain, "i", 2), "no false popup on missing exits");
        for (int i = 0; i < 2; i++)
            SessionTracker.record(uncertain, launch("cr" + i, "i"),
                    new SessionTracker.Verdict(SessionTracker.Outcome.CRASH, "in-game", ""), i + 5);
        Check.that(SessionTracker.repeatedFailures(uncertain, "i", 2), "real crash loop still offers recovery");
        SessionTracker.record(g5, launch("c", "other"), new SessionTracker.Verdict(SessionTracker.Outcome.NORMAL, "",
                ""), 4);
        SessionTracker.record(g5, launch("d", "i"), new SessionTracker.Verdict(SessionTracker.Outcome.SUSPECTED, "",
                ""), 5);
        Check.that(SessionTracker.repeatedFailures(g5, "i", 2), "two in a row for this installation");
        Check.that(!SessionTracker.repeatedFailures(g5, "other", 1), "not the other one");
        Check.that(text(new File(g5, SessionTracker.LAST_GOOD)).contains("Bagus"), "a crash does not replace it");
        Check.that(SessionTracker.restoreLastGood(g5, 9) == null
                && ModProfiles.read(g5).contains("Profile = Bagus"), "restored");
        Check.that(!ModProfiles.backups(g5).isEmpty() && SaveManager.readAll(ModProfiles.backups(g5).get(0), 1 << 20)
                != null, "the broken one kept in the profile backups");
        write(new File(g5, "modloader/modloader.ini"), "[Folder.Config]\r\nProfile = Lain\r\n");
        SessionTracker.rememberLaunchProfile(g5, "safe");
        SessionTracker.forgetLaunchProfile(g5);
        SessionTracker.record(g5, launch("safe", "i"), new SessionTracker.Verdict(SessionTracker.Outcome.NORMAL, "",
                ""), 6);
        Check.that(text(new File(g5, SessionTracker.LAST_GOOD)).contains("Bagus")
                && !text(new File(g5, SessionTracker.LAST_GOOD)).contains("Lain"),
                "a Safe Mode session does not promote its profile");
        List<SessionTracker.Record> h = SessionTracker.history(g5);
        Check.that(h.size() == 5 && h.get(3).outcome == SessionTracker.Outcome.SUSPECTED, "history");
        for (int i = 0; i < SessionTracker.KEEP_LINES + 5; i++)
            SessionTracker.record(g5, launch("x" + i, "i"), new SessionTracker.Verdict(SessionTracker.Outcome.NORMAL,
                    "", ""), 10 + i);
        Check.eq(SessionTracker.history(g5).size(), SessionTracker.KEEP_LINES, "log bounded");
        String log = "==== 2026-12-19 GTA SA Port 1.1.0 (55) ====\nline\n*** CRASH: signal 11 code 1\n#00 x\n"
                + "*** CRASH END base 0x1\nafter\n";
        Check.eq(SessionTracker.crashReport(log), "==== 2026-12-19 GTA SA Port 1.1.0 (55) ====\n*** CRASH: signal 11 "
                + "code 1\n#00 x\n*** CRASH END base 0x1\n", "crash report");
        Check.that(SessionTracker.crashReport("no crash here\n") == null, "none");
        String diag = SessionTracker.diagnostic("model: X", SessionTracker.history(g5), "i", log, 40);
        Check.that(diag.contains("model: X") && diag.contains("*** CRASH: signal 11") && diag.contains("after"),
                "diagnostic log: header, crash, tail");
        Check.that(diag.indexOf("selesai normal") >= 0 && !diag.contains("\tother"), "only this installation");
        Check.that(diag.endsWith(log.substring(log.length() - 40)), "the log's end, bounded");

        Check.begin("automatic backups: off, every launch or daily; unchanged skipped; retention per category",
                "REG-161");
        Check.eq(SaveManager.autoMode(null), SaveManager.AUTO_LAUNCH, "default every launch");
        Check.eq(SaveManager.autoMode("weird"), SaveManager.AUTO_LAUNCH, "unknown value");
        Check.eq(SaveManager.keep(7), SaveManager.DEFAULT_KEEP, "keep outside the choices");
        Check.that(!SaveManager.autoDue(SaveManager.AUTO_OFF, 0, 5), "off");
        Check.that(SaveManager.autoDue(SaveManager.AUTO_LAUNCH, 100, 101), "every launch");
        long day = SaveManager.DAY_MS;
        Check.that(SaveManager.autoDue(SaveManager.AUTO_DAILY, 0, 5), "daily, none yet");
        Check.that(!SaveManager.autoDue(SaveManager.AUTO_DAILY, 1000, 1000 + day - 1), "daily, too soon");
        Check.that(SaveManager.autoDue(SaveManager.AUTO_DAILY, 1000, 1000 + day), "daily, a day on");
        Check.that(SaveManager.autoDue(SaveManager.AUTO_DAILY, 5000, 10), "clock set back: due");
        Check.begin("Mixed saves: verify selection, keep last good slot across rotation", "SAVE75-01");
        File mix = new File(scratch, "mixed");
        File mixedSlot1 = new File(mix, "user/GTASAsf1.b"), mixedSlot2 = new File(mix, "user/GTASAsf2.b");
        write(mixedSlot1, save("Start", 1));
        write(mixedSlot2, save("Keep", 2));
        SaveManager.autoBackup(mix, "i", SaveManager.AUTO_LAUNCH, 3, 1000);
        write(mixedSlot2, new byte[4]);
        for (int k = 1; k <= 6; k++) {
            write(mixedSlot1, save("Run " + k, k));
            SaveManager.autoBackup(mix, "i", SaveManager.AUTO_LAUNCH, 3, 1000 + k);
        }
        List<SaveManager.Backup> rotating = SaveManager.list(mix, "i");
        Check.eq(rotating.size(), 4, "keep 3 plus last good slot 2");
        SaveManager.Backup mixed = rotating.get(0);
        Check.that(SaveManager.verify(mixed) != null && SaveManager.verify(rotating.get(3)) == null, "old healthy");
        write(mixedSlot1, save("Changed", 9));
        Check.that(SaveManager.restore(mix, mixed, "i", false, null, 1100).error != null, "full restore rejects");
        Check.that(SaveManager.restore(mix, mixed, "i", false, Collections.singletonList("user/GTASAsf2.b"),
                1101).error != null, "bad slot rejected");
        Check.eq(SaveManager.inspectSave(mixedSlot1).mission, "Changed", "unchanged on failure");
        Check.that(SaveManager.restore(mix, mixed, "i", false, Collections.singletonList("user/GTASAsf1.b"),
                1102).error == null, "healthy slot alone restored");
        Check.eq(SaveManager.inspectSave(mixedSlot1).mission, "Run 6", "selected save restored");
        Check.eq(mixedSlot2.length(), 4L, "other slot untouched");
        write(mixedSlot2, save("Repaired", 8));
        SaveManager.autoBackup(mix, "i", SaveManager.AUTO_LAUNCH, 3, 1103);
        Check.eq(SaveManager.list(mix, "i").size(), 3, "normal retention resumes");

        Check.begin("A checksum cannot replace missing mandatory blocks", "SAVE75-02");
        byte[] hollow = new byte[202752];
        System.arraycopy("BLOCK".getBytes(StandardCharsets.US_ASCII), 0, hollow, 0, 5);
        int totalTag = 'B' + 'L' + 'O' + 'C' + 'K';
        hollow[hollow.length - 4] = (byte) totalTag;
        hollow[hollow.length - 3] = (byte) (totalTag >> 8);
        Check.that(SaveManager.inspectSave(hollow).checksumOk && !SaveManager.inspectSave(hollow).valid(),
                "single tag rejected with valid checksum");

        Check.begin("Normal retention after mixed-slot tests", "SAVE75-03");
        File g6 = game("g6");
        List<String> first = SaveManager.autoBackup(g6, "i", SaveManager.AUTO_LAUNCH, 3, 1000);
        Check.eq(first.size(), SaveManager.Category.values().length, "every category: " + first);
        Check.eq(SaveManager.lastAuto(g6, "i"), 1000L, "last automatic");
        Check.that(SaveManager.autoBackup(g6, "i", SaveManager.AUTO_LAUNCH, 3, 2000).isEmpty(), "unchanged: none");
        Check.that(SaveManager.autoBackup(g6, "i", SaveManager.AUTO_DAILY, 3, 3000).isEmpty(), "daily: not due");
        for (int i = 0; i < 6; i++) {
            write(new File(g6, "user/GTASAsf1.b"), save("Misi " + i, 10 + i));
            SaveManager.autoBackup(g6, "i", SaveManager.AUTO_LAUNCH, 3, 4000 + i);
        }
        int saves = 0, others = 0;
        for (SaveManager.Backup each : SaveManager.list(g6, "i"))
            if (each.category == SaveManager.Category.SAVES)
                saves++;
            else
                others++;
        Check.eq(saves, 3, "saves kept to 3");
        Check.eq(others, SaveManager.Category.values().length - 1, "the unchanged categories: their one backup");
        Check.that(SaveManager.autoBackup(g6, "i", SaveManager.AUTO_OFF, 3, 9000).isEmpty(), "off: nothing");

        Check.begin("launcher wiring: verdict and backup before PLAY, off the UI thread; nothing while the game runs",
                "REG-162");
        String gate = text(new File(System.getProperty("gtaind.javasrc", "port/android/app/src/main/java"),
                "mu/alma/gtasa/port/GateActivity.java")).replace("\r\n", "\n");
        String check = method(gate, "private void checkPluginsThenLaunch(");
        int work = check.indexOf("libraryWork.execute("), verdict = check.indexOf("recordLastSession(running)"),
                auto = check.indexOf("SaveManager.autoBackup("), scan = check.indexOf("PluginScanner.scan(");
        Check.that(work > 0 && work < verdict && verdict < auto && auto < scan, "verdict, then backup, then the scan");
        Check.that(check.indexOf("gameProcessRunning()") < work, "running asked on the UI thread");
        int ask = check.indexOf("askRecovery(verdict, lastGood, () -> checkPluginsThenLaunch(dir, active));");
        Check.that(check.contains("if (failing && !safeModeOnce) {") && ask > 0
                && check.indexOf("return;", ask) < check.indexOf("launchNow(dir, active);", ask),
                "repeated failures ask first, and nothing launches behind the dialog");
        String launchNow = method(gate, "private void launchNow(");
        Check.that(launchNow.contains("safeModeOnce, installedVersionCode(), now)")
                && launchNow.indexOf("safeModeOnce = false;") > launchNow.indexOf("LaunchConfiguration.create("),
                "Safe Mode: this launch only");
        Check.that(launchNow.contains("SessionTracker.forgetLaunchProfile(dir)")
                && launchNow.contains("SessionTracker.rememberLaunchProfile(dir, launch.sessionId)")
                && launchNow.indexOf("if (launch.safeMode)") < launchNow.indexOf("forgetLaunchProfile"),
                "the launch profile, not in Safe Mode");
        String saveWork = method(gate, "private void saveWork(");
        Check.that(saveWork.indexOf("gameProcessRunning()") > 0
                && saveWork.indexOf("gameProcessRunning()") < saveWork.indexOf("libraryWork.execute(")
                && saveWork.indexOf("work.get()") > saveWork.indexOf("libraryWork.execute("),
                "Save Manager changes: refused while running, done off the UI thread");
        for (String m : new String[]{"private void chooseRestoreFiles(", "private void confirmDeleteBackup(",
                "private void readBackupImport("}) {
            String body = method(gate, m);
            Check.that(body.contains("saveWork(") && !body.contains("libraryWork.execute("), m + " through saveWork");
        }
        String good = method(gate, "private void restoreLastGoodProfile(");
        Check.that(good.indexOf("gameProcessRunning()") > 0
                && good.indexOf("gameProcessRunning()") < good.indexOf("SessionTracker.restoreLastGood("), "last good");
        for (String m : new String[]{"private void loadSaveManager(", "private void loadCrashRecovery(",
                "private void writeDiagnosticExport(", "private void writeBackupExport(", "private void showCrashReport("}) {
            String body = method(gate, m);
            int w = body.indexOf("libraryWork.execute(");
            int io = Integer.MAX_VALUE;
            for (String x : new String[]{"SaveManager.list(", "SaveManager.filesOf(", "SaveManager.export(",
                    "SessionTracker.history(", "recordLastSession(", "LogPayload.readTail(", "openOutputStream("}) {
                int i = body.indexOf(x);
                if (i >= 0)
                    io = Math.min(io, i);
            }
            Check.that(w > 0 && io != Integer.MAX_VALUE && w < io, m + " I/O in libraryWork");
        }
        Check.that(gate.contains("openSaves.setOnClickListener(v -> openSaveManager());")
                && gate.contains("openRecovery.setOnClickListener(v -> openCrashRecovery());"), "SETTINGS buttons");
    }

    static String method(String src, String head) {
        int at = src.indexOf(head);
        int end = at < 0 ? -1 : src.indexOf("\n    }\n", at);
        return at < 0 || end < 0 ? "" : src.substring(at, end);
    }

    static String sess(String id, String stage) {
        // byte for byte session_stage.h's SessionJson (test_session_stage.cpp checks the native side)
        return "{\"schema\": 1, \"sessionId\": \"" + id + "\", \"installationId\": \"inst-a\", \"stage\": \""
                + stage + "\", \"time\": 5}\n";
    }

    static byte[] zipOf(String... nameAndText) throws IOException {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        try (ZipOutputStream zip = new ZipOutputStream(out)) {
            for (int i = 0; i < nameAndText.length; i += 2) {
                zip.putNextEntry(new ZipEntry(nameAndText[i]));
                zip.write(nameAndText[i + 1].getBytes(StandardCharsets.ISO_8859_1));
                zip.closeEntry();
            }
        }
        return out.toByteArray();
    }
}
