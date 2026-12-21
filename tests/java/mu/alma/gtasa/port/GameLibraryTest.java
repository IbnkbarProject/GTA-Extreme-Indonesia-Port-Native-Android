// PRODUCTION: MiniJson.java AtomicText.java GameInstallationRegistry.java InstallationStatus.java LaunchConfiguration.java GameFolder.java ModControls.java
package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.List;
import java.util.Map;

/**
 * REG-116..120 Game Library and multi-installation (P04): the launcher's own JSON, atomic files with a .bak,
 * installations.json (migration from KEY_DIR, recovery, canonical paths, remove = list only), the compatibility
 * status from the files the engine opens, and the launch configuration as the game process's only game folder.
 */
public final class GameLibraryTest {
    static File scratch;

    static File dir(String name) {
        File d = new File(scratch, name);
        d.mkdirs();
        return d;
    }

    static void touch(File root, String path) throws IOException {
        File f = new File(root, path);
        f.getParentFile().mkdirs();
        try (FileOutputStream out = new FileOutputStream(f)) {
            out.write(1);
        }
    }

    static void write(File f, String text) throws IOException {
        f.getParentFile().mkdirs();
        try (FileOutputStream out = new FileOutputStream(f)) {
            out.write(text.getBytes(StandardCharsets.UTF_8));
        }
    }

    static String src(String name) throws IOException {
        return new String(Files.readAllBytes(Paths.get(System.getProperty("gtaind.javasrc",
                "port/android/app/src/main/java"), "mu/alma/gtasa/port/" + name)), "UTF-8").replace("\r\n", "\n");
    }

    static boolean rejects(String json) {
        try {
            MiniJson.parse(json);
            return false;
        } catch (IllegalArgumentException e) {
            return true;
        }
    }

    static GameInstallationRegistry.Ids counter(final String prefix) {
        final int[] n = {0};
        return () -> prefix + (++n[0]);
    }

    public static void main(String[] args) throws Exception {
        scratch = Files.createTempDirectory("gtaind_p04_").toFile();
        try {
            run();
        } finally {
            deleteTree(scratch);
        }
        Check.finish("GameLibrary");
    }

    static void run() throws Exception {

        // ---- MiniJson -------------------------------------------------------------------------------------------
        Check.begin("launcher JSON: values, escapes, bounds, malformed input", "REG-120");
        Map<String, Object> m = MiniJson.object(" {\"a\": 1, \"b\": -2.5, \"c\": \"x\\\"y\\\\z\\n\\u0041\", "
                + "\"d\": [true, false, null, {}], \"e\": {\"f\": []}} ");
        Check.eq(m.get("a"), 1L, "integer is a Long");
        Check.eq(m.get("b"), -2.5, "fraction is a Double");
        Check.eq(m.get("c"), "x\"y\\z\nA", "escapes and \\u");
        Check.eq(((List<?>) m.get("d")).size(), 4, "array of 4");
        Check.that(((List<?>) m.get("d")).get(2) == null, "null in an array");
        Check.eq(MiniJson.str(m, "a", "fb"), "fb", "mistyped field -> fallback");
        Check.eq(MiniJson.num(m, "missing", 7), 7L, "missing number -> fallback");
        Check.eq(MiniJson.bool(m, "c", true), true, "mistyped bool -> fallback");
        Check.that(rejects("{\"a\": 1} x"), "trailing text");
        Check.that(rejects("{\"a\": \"abc"), "unterminated string");
        Check.that(rejects("{\"a\" 1}"), "missing colon");
        Check.that(rejects("{\"a\": 1,}"), "trailing comma");
        Check.that(rejects("{a: 1}"), "unquoted key");
        Check.that(rejects("[\"\\q\"]"), "bad escape");
        Check.that(rejects("[\"\\u12\"]"), "short \\u");
        Check.that(rejects("[1e999]"), "infinite number");
        Check.that(rejects("[\"a\nb\"]"), "raw control character");
        Check.that(rejects(""), "empty text");
        Check.that(rejects(null), "null text");
        StringBuilder deep = new StringBuilder();
        for (int i = 0; i < 40; i++)
            deep.append('[');
        for (int i = 0; i < 40; i++)
            deep.append(']');
        Check.that(rejects(deep.toString()), "nesting past MAX_DEPTH");
        StringBuilder ok = new StringBuilder();
        for (int i = 0; i < 30; i++)
            ok.append('[');
        for (int i = 0; i < 30; i++)
            ok.append(']');
        Check.that(!rejects(ok.toString()), "nesting under MAX_DEPTH");
        String nasty = "q\"b\\s/\n\r\t\u0001\u2028 é 日本";
        Check.eq(MiniJson.object("{\"k\": " + MiniJson.quote(nasty) + "}").get("k"), nasty, "quote round trip");
        Check.that(!MiniJson.quote(nasty).contains("\n") && !MiniJson.quote(nasty).contains("\u2028"),
                "quoted text has no raw line breaks");
        Check.eq(MiniJson.quote(null), "null", "quote(null)");

        // ---- AtomicText -----------------------------------------------------------------------------------------
        Check.begin("whole-or-nothing files with a .bak", "REG-116");
        File folder = dir("atomic");
        File f = new File(folder, "x.json");
        Check.that(AtomicText.read(f) == null, "missing file reads null");
        Check.that(AtomicText.write(f, "one"), "first write");
        Check.eq(AtomicText.read(f), "one", "first content");
        Check.that(!AtomicText.backupOf(f).exists(), "no .bak after the first write");
        Check.that(AtomicText.write(f, "two"), "second write");
        Check.eq(AtomicText.read(f), "two", "second content");
        Check.eq(AtomicText.read(AtomicText.backupOf(f)), "one", ".bak holds the previous copy");
        Check.that(!new File(folder, "x.json.tmp").exists(), "no temporary file left");
        StringBuilder huge = new StringBuilder();
        while (huge.length() <= AtomicText.MAX_BYTES)
            huge.append("0123456789abcdef0123456789abcdef");
        Check.that(!AtomicText.write(f, huge.toString()), "past MAX_BYTES refused");
        Check.eq(AtomicText.read(f), "two", "refused write leaves the file whole");
        Check.eq(AtomicText.read(AtomicText.backupOf(f)), "one", "refused write leaves the .bak whole");
        Check.that(AtomicText.write(new File(dir("atomic"), "sub/deeper/y.json"), "z"), "missing folders made");
        Check.that(!AtomicText.write(null, "a") && !AtomicText.write(f, null), "null file or text refused");

        // ---- registry -------------------------------------------------------------------------------------------
        Check.begin("installations.json: migration, round trip, recovery", "REG-116");
        File gameA = dir("games/GTA EI"), gameB = dir("games/clean SA");
        File lib = dir("lib1");
        GameInstallationRegistry r = GameInstallationRegistry.load(lib, gameA.getPath(), counter("id-"));
        Check.eq(r.loaded, GameInstallationRegistry.Loaded.MIGRATED, "v1.0.4 KEY_DIR migrated");
        Check.eq(r.installations.size(), 1, "one installation");
        Check.eq(r.activeId, "id-1", "the migrated one is active");
        Check.eq(r.active().path, gameA.getCanonicalPath(), "canonical path");
        Check.eq(r.active().name, "GTA Extreme Indonesia", "default name");
        Check.eq(GameInstallationRegistry.load(dir("lib-empty"), "", counter("e")).loaded,
                GameInstallationRegistry.Loaded.EMPTY, "no KEY_DIR: empty, nothing invented");
        Check.eq(GameInstallationRegistry.load(dir("lib-empty2"), null, counter("e")).installations.size(), 0,
                "null KEY_DIR: empty");
        GameInstallationRegistry.Installation b = r.add(gameB.getPath(), "Clean \"SA\"\nv1", counter("b-"), 1000);
        b.favorite = true;
        b.cover = "/x/cover.jpg";
        b.profile = "Hard";
        r.markLaunched(b.id, 5000);
        r.addPlayTime(b.id, 90000);
        Check.that(r.save(lib), "saved");
        GameInstallationRegistry back = GameInstallationRegistry.load(lib, "/ignored", counter("n"));
        Check.eq(back.loaded, GameInstallationRegistry.Loaded.FILE, "read from the file");
        Check.eq(back.installations.size(), 2, "both kept");
        Check.eq(back.activeId, "id-1", "active kept");
        GameInstallationRegistry.Installation b2 = back.find(b.id);
        Check.eq(b2.name, "Clean \"SA\" v1", "name cleaned and round-tripped");
        Check.that(b2.favorite, "favourite");
        Check.eq(b2.cover, "/x/cover.jpg", "cover");
        Check.eq(b2.profile, "Hard", "profile");
        Check.eq(b2.lastPlayed, 5000L, "last played");
        Check.eq(b2.playTimeMs, 90000L, "play time");
        Check.eq(b2.addedAt, 1000L, "added at");
        Check.eq(b2.path, gameB.getCanonicalPath(), "path");
        // a second save makes the .bak; then the main file is torn
        Check.that(back.save(lib), "saved again (.bak now holds the first)");
        File main = new File(lib, GameInstallationRegistry.FILE);
        write(main, "{\"schemaVersion\": 1, \"activeId\": \"id-1\", \"installations\": [{\"id\": ");
        GameInstallationRegistry rec = GameInstallationRegistry.load(lib, "/legacy", counter("n"));
        Check.eq(rec.loaded, GameInstallationRegistry.Loaded.BACKUP, "torn file -> .bak");
        Check.eq(rec.installations.size(), 2, ".bak list whole");
        write(AtomicText.backupOf(main), "garbage");
        GameInstallationRegistry fresh = GameInstallationRegistry.load(lib, gameA.getPath(), counter("n"));
        Check.eq(fresh.loaded, GameInstallationRegistry.Loaded.MIGRATED, "both torn -> fresh from KEY_DIR");
        Check.eq(fresh.installations.size(), 1, "fresh list has the KEY_DIR folder");
        Check.that(gameA.isDirectory() && gameB.isDirectory(), "recovery never touches game folders");

        Check.begin("installations.json: invalid lists are never half-read", "REG-116");
        Check.that(GameInstallationRegistry.parse("{\"schemaVersion\": 2, \"installations\": []}") == null,
                "newer schema refused");
        Check.that(GameInstallationRegistry.parse("{\"installations\": []}") == null, "no schema refused");
        Check.that(GameInstallationRegistry.parse("{\"schemaVersion\": 1}") == null, "no list refused");
        Check.that(GameInstallationRegistry.parse("{\"schemaVersion\": 1, \"installations\": [{\"id\": \"a\", "
                + "\"path\": \"/p\"}, {\"id\": \"a\", \"path\": \"/q\"}]}") == null, "duplicate ids refused");
        Check.that(GameInstallationRegistry.parse("{\"schemaVersion\": 1, \"installations\": [{\"id\": \"\", "
                + "\"path\": \"/p\"}]}") == null, "empty id refused");
        Check.that(GameInstallationRegistry.parse("{\"schemaVersion\": 1, \"installations\": [{\"id\": \"a\"}]}")
                == null, "no path refused");
        Check.that(GameInstallationRegistry.parse("{\"schemaVersion\": 1, \"installations\": [3]}") == null,
                "non-object entry refused");
        GameInstallationRegistry dangling = GameInstallationRegistry.parse("{\"schemaVersion\": 1, \"activeId\": "
                + "\"gone\", \"installations\": [{\"id\": \"a\", \"path\": \"/p\", \"playTimeMs\": -5}]}");
        Check.that(dangling != null, "valid list read");
        Check.eq(dangling.activeId, "", "active id that is not on the list dropped");
        Check.eq(dangling.find("a").playTimeMs, 0L, "negative play time clamped");

        Check.begin("library operations", "REG-116,REG-119");
        GameInstallationRegistry ops = new GameInstallationRegistry();
        File c = dir("games/c"), d = dir("games/d"), e = dir("games/e");
        GameInstallationRegistry.Installation ic = ops.add(c.getPath(), "C", counter("c"), 1);
        Check.eq(ops.activeId, ic.id, "the first added becomes active");
        Check.that(ops.add(new File(c, "../c/./").getPath(), "again", counter("x"), 2) == ic,
                "the same folder by another spelling is the same installation");
        Check.eq(ops.installations.size(), 1, "no duplicate");
        Check.that(ops.add("  ", "blank", counter("x"), 2) == null, "blank path refused");
        final int[] calls = {0};
        GameInstallationRegistry.Ids dup = () -> ++calls[0] < 3 ? ic.id : "fresh";
        GameInstallationRegistry.Installation id2 = ops.add(d.getPath(), "D", dup, 3);
        Check.eq(id2.id, "fresh", "an id already used is never reused");
        GameInstallationRegistry.Installation ie = ops.add(e.getPath(), "E", counter("e"), 4);
        ie.favorite = true;
        Check.that(ops.setActive(ic.id) && !ops.setActive("nope"), "set active only for listed ids");
        Check.that(ops.remove(ic.id), "removed");
        Check.eq(ops.activeId, ie.id, "active moves to a favourite");
        Check.that(c.isDirectory(), "removing from the library leaves the folder");
        Check.that(!ops.remove("nope"), "removing an unknown id is false");
        Check.that(!ops.relocate(id2.id, e.getPath()), "relocate onto another installation's folder refused");
        File moved = dir("games/d-moved");
        id2.lastPlayed = 77;
        Check.that(ops.relocate(id2.id, moved.getPath()), "relocated");
        Check.eq(id2.path, moved.getCanonicalPath(), "new path");
        Check.eq(id2.lastPlayed, 77L, "history kept");
        Check.eq(id2.id, "fresh", "id kept");
        ops.addPlayTime(id2.id, -10);
        Check.eq(id2.playTimeMs, 0L, "negative play time ignored");
        ops.addPlayTime(id2.id, 48L * 3600 * 1000);
        Check.eq(id2.playTimeMs, 12L * 3600 * 1000, "one session counts at most 12 h");
        ops.markLaunched(id2.id, 999);
        List<GameInstallationRegistry.Installation> sorted = ops.sorted();
        Check.eq(sorted.get(0).id, ie.id, "favourites first");
        Check.eq(sorted.get(1).id, id2.id, "then the most recently played");
        ops.remove(ie.id);
        ops.remove(id2.id);
        Check.eq(ops.activeId, "", "empty list: no active");
        GameInstallationRegistry full = new GameInstallationRegistry();
        for (int i = 0; i < GameInstallationRegistry.MAX_INSTALLATIONS; i++)
            full.add("/library/full/" + i, null, counter("f" + i + "-"), i);
        Check.that(full.add("/library/full/extra", null, counter("z"), 0) == null, "a full list refuses one more");
        Check.eq(GameInstallationRegistry.cleanName("", "/a/My Game").length() > 0, true, "empty name -> folder name");
        Check.eq(GameInstallationRegistry.cleanName("", "/a/My Game"), "My Game", "folder name");
        StringBuilder longName = new StringBuilder();
        for (int i = 0; i < 100; i++)
            longName.append('n');
        Check.eq(GameInstallationRegistry.cleanName(longName.toString(), "/p").length(),
                GameInstallationRegistry.MAX_NAME, "long name cut");

        // ---- status ---------------------------------------------------------------------------------------------
        Check.begin("compatibility status from the files the engine opens", "REG-118");
        Check.eq(InstallationStatus.check(new File(scratch, "nowhere"), true).kind,
                InstallationStatus.Kind.FOLDER_NOT_FOUND, "missing folder");
        Check.eq(InstallationStatus.check(null, true).kind, InstallationStatus.Kind.FOLDER_NOT_FOUND, "null folder");
        File st = dir("status/empty");
        Check.eq(InstallationStatus.check(st, false).kind, InstallationStatus.Kind.PERMISSION_REQUIRED,
                "no storage access");
        Check.eq(InstallationStatus.check(st, true).kind, InstallationStatus.Kind.MISSING_REQUIRED_FILES,
                "empty folder");
        File mobile = dir("status/mobile");
        new File(mobile, "texdb").mkdirs();
        Check.eq(InstallationStatus.check(mobile, true).kind, InstallationStatus.Kind.UNSUPPORTED_DATA_LAYOUT,
                "mobile edition data");
        File half = dir("status/half");
        touch(half, "models/gta3.img");
        InstallationStatus hs = InstallationStatus.check(half, true);
        Check.eq(hs.kind, InstallationStatus.Kind.MISSING_REQUIRED_FILES, "gta.dat missing");
        Check.that(hs.detail.contains("data/gta.dat") && !hs.detail.contains("gta3.img"), "names what is missing");
        Check.that(!hs.playable(), "not playable");
        File req = dir("status/required");
        touch(req, "MODELS/GTA3.IMG");
        touch(req, "Data/Gta.Dat");
        InstallationStatus rs = InstallationStatus.check(req, true);
        Check.eq(rs.kind, InstallationStatus.Kind.WARNING, "required only (any case) -> warning");
        Check.that(rs.playable(), "warning is playable");
        for (String path : InstallationStatus.EXPECTED)
            touch(req, path.toUpperCase(java.util.Locale.ROOT));
        Check.eq(InstallationStatus.check(req, true).kind, InstallationStatus.Kind.COMPATIBLE, "complete");
        Check.that(!new File(req, "gta_sa.exe").exists(), "gta_sa.exe is not needed");
        String[] labels = new String[InstallationStatus.Kind.values().length];
        for (InstallationStatus.Kind k : InstallationStatus.Kind.values())
            labels[k.ordinal()] = InstallationStatus.label(k);
        Check.eq(String.join("|", labels), "Compatible|Warning|Missing Required Files|Unsupported Data Layout|"
                + "Permission Required|Folder Not Found", "the six labels");

        // ---- launch configuration -------------------------------------------------------------------------------
        Check.begin("launch configuration: the game process's game folder", "REG-117");
        LaunchConfiguration lc = LaunchConfiguration.create("inst-1", "/storage/emulated/0/gtaind", "Hard", true,
                55, 1234);
        LaunchConfiguration lc2 = LaunchConfiguration.create("inst-1", "/storage/emulated/0/gtaind", "", false, 55, 1);
        Check.that(!lc.sessionId.isEmpty() && !lc.sessionId.equals(lc2.sessionId), "a new session id per launch");
        LaunchConfiguration rt = LaunchConfiguration.parse(lc.toJson());
        Check.eq(rt.sessionId, lc.sessionId, "session");
        Check.eq(rt.installationId, "inst-1", "installation");
        Check.eq(rt.gameDir, "/storage/emulated/0/gtaind", "game folder");
        Check.eq(rt.profile, "Hard", "profile");
        Check.that(rt.safeMode, "safe mode");
        Check.eq(rt.versionCode, 55, "version");
        Check.eq(rt.createdAt, 1234L, "time");
        Check.that(LaunchConfiguration.parse(null) == null, "null");
        Check.that(LaunchConfiguration.parse("{\"schemaVersion\": 1, \"gameDir\": \"/a\"}") == null, "no session");
        Check.that(LaunchConfiguration.parse("{\"schemaVersion\": 1, \"sessionId\": \"s\"}") == null, "no folder");
        Check.that(LaunchConfiguration.parse("{\"schemaVersion\": 1, \"sessionId\": \"s\", \"gameDir\": \"rel\"}")
                == null, "relative folder refused");
        Check.that(LaunchConfiguration.parse("{\"schemaVersion\": 9, \"sessionId\": \"s\", \"gameDir\": \"/a\"}")
                == null, "newer schema refused");
        Check.that(LaunchConfiguration.parse("{broken") == null, "malformed");
        File launchFile = new File(dir("launch"), LaunchConfiguration.FILE);
        Check.that(AtomicText.write(launchFile, lc2.toJson()), "launch.json written");
        Check.eq(LaunchConfiguration.resolve(lc.toJson(), launchFile).sessionId, lc.sessionId, "the extra wins");
        Check.eq(LaunchConfiguration.resolve(null, launchFile).sessionId, lc2.sessionId, "the file without extra");
        Check.eq(LaunchConfiguration.resolve("{bad", launchFile).sessionId, lc2.sessionId, "a bad extra -> file");
        Check.that(LaunchConfiguration.resolve(null, new File(scratch, "none.json")) == null, "neither -> null");
        LaunchConfiguration.setCurrent(null);
        Check.eq(LaunchConfiguration.gameDirOr("/legacy"), "/legacy", "no configuration: KEY_DIR as v1.0.4");
        LaunchConfiguration.setCurrent(lc);
        Check.eq(LaunchConfiguration.gameDirOr("/legacy"), "/storage/emulated/0/gtaind",
                "with a configuration the launcher's KEY_DIR is ignored");
        LaunchConfiguration.setCurrent(null);

        // ---- wiring ---------------------------------------------------------------------------------------------
        Check.begin("wiring: game process, PLAY, no silent fallback", "REG-117,REG-119");
        String game = src("GameActivity.java"), hud = src("HudBackup.java"), dlg = src("InGameSettingsDialog.java");
        String gate = src("GateActivity.java");
        for (String[] s : new String[][]{{"GameActivity", game}, {"HudBackup", hud}, {"InGameSettingsDialog", dlg}}) {
            String body = s[1];
            int raw = 0, idx = 0;
            while ((idx = body.indexOf("prefs.getString(LauncherSettings.KEY_DIR", idx)) >= 0) {
                String before = body.substring(Math.max(0, idx - 80), idx);
                if (!before.contains("LaunchConfiguration.gameDirOr("))
                    raw++;
                idx++;
            }
            Check.eq(raw, 0, s[0] + ": every KEY_DIR read goes through the launch configuration");
        }
        Check.that(game.contains("LaunchConfiguration.resolve(") && game.contains("LaunchConfiguration.EXTRA")
                && game.contains("LaunchConfiguration.setCurrent(launch)"), "GameActivity reads the launch once");
        int onCreate = game.indexOf("protected void onCreate(");
        Check.that(game.indexOf("LaunchConfiguration.setCurrent(launch)", onCreate)
                < game.indexOf("HudBackup.sync(this)", onCreate), "set before the HUD backup reads the folder");
        int sg = gate.indexOf("    private void startGame() {");
        int ln = gate.indexOf("    private void launchNow(");
        String start = gate.substring(sg, gate.indexOf("\n    }\n", sg))
                + (ln < 0 ? "" : gate.substring(ln, gate.indexOf("\n    }\n", ln)));
        Check.that(start.indexOf("showMissingFolder(") > 0
                && start.indexOf("showMissingFolder(") < start.indexOf("gameFilesPresent(dir)"),
                "a missing folder opens the recovery dialog first");
        Check.that(start.indexOf("if (!dir.isDirectory())") < start.indexOf("adoptFieldIntoLibrary()"),
                "a missing folder is never added to the library");
        Check.that(start.contains("putExtra(LaunchConfiguration.EXTRA, launch.toJson())"), "PLAY passes the extra");
        Check.that(start.contains("new File(getFilesDir(), LaunchConfiguration.FILE)"), "PLAY writes launch.json");
        Check.that(start.indexOf("writeLauncherConf(dir)") < start.indexOf("startActivity("), "conf before start");
        Check.that(!start.contains("findGameFolder(") && !start.contains("autoDetectGameFolder("),
                "PLAY never picks another folder by itself");
        Check.that(gate.contains("if (firstRun && autoDetectGameFolder())"),
                "the automatic search only fills a first folder");
        int lib0 = gate.indexOf("// ---- v1.1.0 (55) P04: the Game Library");
        int libEnd = gate.indexOf("    // ---- v1.1.0 (55) P05", lib0);
        String libText = gate.substring(lib0, libEnd > 0 ? libEnd
                : gate.indexOf("    private final class FolderPicker {", lib0));
        Check.that(!libText.contains(".delete(") && !libText.contains("deleteRecursive"),
                "the Game Library deletes no file");
        Check.that(libText.contains("library.remove(in.id)"), "remove = off the list");
        Check.that(libText.contains("inSampleSize") && gate.contains("android.util.LruCache"),
                "covers decoded small and cached");
        Check.that(libText.contains("libraryWork.execute(() -> {\n            long[] total"),
                "folder size counted off the UI thread");
        Check.that(gate.contains("session_id=") && gate.contains("installation_id="),
                "launcher.conf carries the session and installation ids");

    }

    static void deleteTree(File f) {
        File[] kids = f.listFiles();
        if (kids != null)
            for (File k : kids)
                deleteTree(k);
        //noinspection ResultOfMethodCallIgnored
        f.delete();
    }
}
