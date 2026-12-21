// PRODUCTION: ModProfiles.java ModConflicts.java GameFolder.java ModInstallPlanner.java ModArchive.java ModManifest.java ModFiles.java MiniJson.java ModControls.java
package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/** v1.1.0 (55) P07: mod profiles in modloader.ini and the conflict view (REG-143..REG-148, REG-150). */
public class ModProfilesTest {
    static final File FIX = new File("tests/fixtures/modloader");
    static File scratch;

    static String fixture(String name) throws IOException {
        return new String(Files.readAllBytes(new File(FIX, name).toPath()), StandardCharsets.ISO_8859_1);
    }

    static void write(File f, String text) throws IOException {
        write(f, text.getBytes(StandardCharsets.ISO_8859_1));
    }

    static void write(File f, byte[] b) throws IOException {
        f.getParentFile().mkdirs();
        try (FileOutputStream out = new FileOutputStream(f)) {
            out.write(b);
        }
    }

    static String text(File f) throws IOException {
        return new String(Files.readAllBytes(f.toPath()), StandardCharsets.ISO_8859_1);
    }

    static void deleteTree(File f) {
        File[] kids = f.listFiles();
        if (kids != null)
            for (File k : kids)
                deleteTree(k);
        f.delete();
    }

    static ModConflicts.Conflict find(ModConflicts.Report r, ModConflicts.Kind kind, String key) {
        for (ModConflicts.Conflict c : r.conflicts)
            if (c.kind == kind && c.key.equals(key))
                return c;
        return null;
    }

    public static void main(String[] args) throws Exception {
        scratch = Files.createTempDirectory("gtaind_p07_").toFile();
        try {
            run();
        } finally {
            deleteTree(scratch);
        }
        Check.finish("ModProfiles");
    }

    static void run() throws Exception {
        String base = fixture("base.ini");

        Check.begin("each operation writes its golden byte for byte; other lines and CRLF kept", "REG-143");
        Check.eq(ModProfiles.setActive(base, "default").text, fixture("after_switch.ini").replace("Profile = Default",
                "Profile = default"), "switch keeps the name as given");
        Check.eq(ModProfiles.setActive(base, "Default").text, fixture("after_switch.ini"), "switch");
        Check.eq(ModProfiles.create(base, "Santai").text, fixture("after_create.ini"), "create");
        Check.eq(ModProfiles.duplicate(base, "balap", "Balap 2").text, fixture("after_duplicate.ini"), "duplicate");
        Check.eq(ModProfiles.rename(base, "Balap", "Cepat").text, fixture("after_rename.ini"), "rename the active one");
        Check.eq(ModProfiles.delete(base, "Default").text, fixture("after_delete.ini"), "delete");
        String p = ModProfiles.setPriority(base, "Balap", "HUD", 90).text;
        Check.eq(ModProfiles.setPriority(p, "Balap", "Mobil", 30).text, fixture("after_priority.ini"), "priority");
        Check.eq(ModProfiles.exportText(base, "BALAP"), fixture("export_balap.ini"), "export");
        Check.eq(ModProfiles.importText(base, fixture("export_balap.ini"), "Teman").text, fixture("after_import.ini"),
                "import");

        Check.begin("the launcher's reading of every golden = expect.tsv (= the engine's, test_mod_profiles)",
                "REG-144");
        int rows = 0;
        for (String row : fixture("expect.tsv").replace("\r", "").split("\n")) {  // a CRLF checkout too
            if (row.isEmpty() || row.startsWith("#"))
                continue;
            String[] c = row.split("\t");
            GameFolder.ModSettings s = GameFolder.ModSettings.parse(fixture(c[0]));
            Check.that(s.enabled(c[1]) == c[2].equals("1") && s.priorityOf(c[1]) == Integer.parseInt(c[3]),
                    row);
            rows++;
        }
        Check.that(rows >= 30, "rows " + rows);
        Check.that(GameFolder.ModSettings.parse(base).fileIgnored("models/x.col")
                && !GameFolder.ModSettings.parse(base).fileIgnored("models/x.dff"), "IgnoreFiles");
        Check.that(GameFolder.ModSettings.parse(base, "Default").enabled("Senjata")
                && GameFolder.ModSettings.parse(base, "Default").priorityOf("mobil") == 60, "another profile's view");

        Check.begin("names, refusals: invalid, taken, missing, the active one, an empty file", "REG-143");
        Check.eq(ModProfiles.names(base), Arrays.asList("Balap", "Default"), "names");
        Check.eq(ModProfiles.names(""), Arrays.asList("Default"), "no file: Default");
        Check.eq(ModProfiles.active(""), "Default", "active without a file");
        for (String bad : new String[]{"", " ", "a.b", "a]b", "x=y", "a\u00e9", "123456789012345678901234567890123"})
            Check.that(ModProfiles.create(base, bad).error != null, "invalid name: '" + bad + "'");
        Check.that(ModProfiles.create(base, "balap").error.contains("sudah ada"), "taken (any case)");
        Check.that(ModProfiles.setActive(base, "Hilang").error.contains("tidak ada"), "switch to a missing one");
        Check.that(ModProfiles.delete(base, "balap").error.contains("aktif"), "the active one stays");
        Check.that(ModProfiles.rename(base, "Balap", "Default").error.contains("sudah ada"), "rename onto another");
        Check.that(ModProfiles.duplicate(base, "Hilang", "X").error != null, "duplicate a missing one");
        Check.eq(ModProfiles.create("", "Baru").text, "[Profiles.Baru.Config]\r\n", "into an empty file");
        Check.eq(ModProfiles.setActive("[Profiles.Baru.Config]\n", "Baru").text,
                "[Profiles.Baru.Config]\n\n[Folder.Config]\nProfile = Baru\n", "LF file: Folder.Config added, LF kept");
        Check.eq(ModProfiles.setActive("[Folder.Config]\r\n[Profiles.X.Config]\r\n", "X").text,
                "[Folder.Config]\r\nProfile = X\r\n[Profiles.X.Config]\r\n", "Profile line under the header");

        Check.begin("priority: 1..100 in the profile; a global [Priority] that still decides is reported",
                "REG-145");
        Check.that(ModProfiles.setPriority(base, "Balap", "HUD", 0).error != null, "0 refused (that is off)");
        Check.that(ModProfiles.setPriority(base, "Balap", "HUD", 101).error != null, "101 refused");
        Check.that(ModProfiles.setPriority(base, "Balap", "a=b", 5).error != null, "bad pack name");
        String global = base + "[Priority]\r\nHUD = 7\r\n";
        Check.that(ModProfiles.setPriority(global, "Balap", "HUD", 70).error.contains("global"), "global wins: said");
        String santai = ModProfiles.setPriority(ModProfiles.create(base, "Santai").text, "santai", "Peta", 99).text;
        Check.that(santai.contains("[Profiles.Santai.Priority]\r\nPeta = 99\r\n"), "section made with its case");
        Check.eq(GameFolder.ModSettings.parse(santai, "Santai").priorityOf("peta"), 99, "read back");

        Check.begin("load order = the engine's: priority, then path by ASCII case then bytes; off last", "REG-145");
        List<String> packs = Arrays.asList("HUD", "Mobil", "Mobil 2", "Peta", "Senjata", "aaa");
        List<ModProfiles.Pack> order = ModProfiles.loadOrder(base, null, packs);
        List<String> names = new ArrayList<String>();
        for (ModProfiles.Pack k : order)
            names.add(k.name + (k.enabled ? "" : "(off)"));
        Check.eq(names, Arrays.asList("Peta", "aaa", "HUD", "Mobil 2", "Mobil", "Senjata(off)"), "order");
        Check.that(ModProfiles.pathOrder("Mobil 2/", "Mobil/") < 0, "' ' before '/'");
        Check.that(ModProfiles.pathOrder("abc", "ABD") < 0 && ModProfiles.pathOrder("ABC", "abc") < 0,
                "case-insensitive first, bytes break the tie");

        Check.begin("import reads the file as untrusted", "REG-146");
        String hostile = "[Folder.Config]\r\nProfile = X\r\n";
        Check.that(ModProfiles.importText(base, hostile, "Y").error.contains("bukan file profil"), "Folder.Config");
        String sneaky = "[Profiles.A.IgnoreMods]\r\nMobil\r\n[Folder.Config]\r\nProfile = X\r\n";
        ModProfiles.Change sn = ModProfiles.importText(base, sneaky, "Y");
        Check.that(sn.text == null && sn.error.contains("[Folder.Config]"),
                "a Folder.Config after a profile section: refused, not read as that profile's lines");
        Check.that(ModProfiles.importText(base, "[Profiles.A.Config]\r\n[Profiles.B.Config]\r\n", "Y").error
                .contains("lebih dari satu"), "two profiles");
        Check.that(ModProfiles.importText(base, "; nothing\r\n", "Y").error.contains("bukan file profil"), "empty");
        Check.that(ModProfiles.importText(base, "[Profiles.A.Config]\r\nx\u0001\r\n", "Y").error != null,
                "control character");
        StringBuilder big = new StringBuilder("[Profiles.A.IgnoreMods]\r\n");
        while (big.length() <= ModProfiles.MAX_IMPORT)
            big.append("mod\r\n");
        Check.that(ModProfiles.importText(base, big.toString(), "Y").error.contains("besar"), "too big");
        String mixed = "[Profiles.A.Config]\r\nParents = Lain\r\nExcludeAllMods = true\r\n[Profiles.A.ExclusiveMods]\r\n"
                + "Rahasia\r\n[Profiles.A.IncludeMods]\r\nMobil\r\n[Profiles.A.Priority]\r\nnoequals\r\nPeta = 5\r\n";
        String got = ModProfiles.importText(base, mixed, "Impor").text;
        Check.that(got != null && !got.contains("Parents") && !got.contains("Rahasia") && !got.contains("noequals")
                && got.contains("[Profiles.Impor.IncludeMods]\r\nMobil"), "only what the engine reads");
        GameFolder.ModSettings imported = GameFolder.ModSettings.parse(got, "Impor");
        Check.that(imported.enabled("mobil") && !imported.enabled("peta") && imported.excludeAll, "and it works");
        Check.eq(ModProfiles.active(got), "Balap", "the import is not made active");
        Check.that(ModProfiles.importText(base, fixture("export_balap.ini"), "Balap").error.contains("sudah ada"),
                "no overwrite of an existing profile");

        Check.begin("the file: written whole, the old one kept first, ten copies, RESTORE", "REG-147");
        File g = new File(scratch, "g1");
        File ini = new File(g, "modloader/modloader.ini");
        write(ini, base);
        Check.that(ModProfiles.read(g).equals(base), "read");
        for (int i = 0; i < 12; i++)
            Check.that(ModProfiles.write(g, ModProfiles.setPriority(ModProfiles.read(g), "Balap", "HUD", i + 1).text,
                    1000 + i) == null, "write " + i);
        List<File> backups = ModProfiles.backups(g);
        Check.eq(backups.size(), ModProfiles.KEEP_BACKUPS, "ten kept");
        Check.eq(backups.get(0).getName(), "modloader-1011.ini", "newest first");
        Check.that(text(backups.get(0)).contains("HUD = 11"), "a backup is the file before the change");
        Check.that(!new File(g, "modloader/modloader.ini.tmp").exists(), "no temporary left");
        File oldest = backups.get(backups.size() - 1);
        Check.eq(oldest.getName(), "modloader-1002.ini", "the oldest two dropped");
        Check.that(ModProfiles.restore(g, oldest, 2000) == null, "restore");
        Check.that(ModProfiles.read(g).contains("HUD = 2") && !ModProfiles.read(g).contains("HUD = 12"), "restored");
        Check.that(text(ModProfiles.backups(g).get(0)).contains("HUD = 12"), "what restore replaced is kept too");
        File outside = new File(scratch, "elsewhere.ini");
        write(outside, "[Folder.Config]\r\nProfile = X\r\n");
        Check.that(ModProfiles.restore(g, outside, 3000) != null, "a file outside the backups is refused");
        byte[] latin = "[Profiles.Caf\u00e9.Config]\r\n".getBytes(StandardCharsets.ISO_8859_1);
        write(ini, latin);
        Check.that(ModProfiles.write(g, ModProfiles.create(ModProfiles.read(g), "Baru").text, 4000) == null,
                "a Latin-1 file");
        Check.that(text(ini).startsWith("[Profiles.Caf\u00e9.Config]\r\n"), "its bytes kept");
        Check.that(ModProfiles.write(g, "\u0100", 5000) != null, "text that is no Latin-1 refused");
        File g0 = new File(scratch, "g0");
        g0.mkdirs();
        Check.that(ModProfiles.write(g0, ModProfiles.create("", "Baru").text, 1) == null
                && ModProfiles.backups(g0).isEmpty(), "first file: nothing to back up");

        Check.begin("conflicts by the engine's rules: file, model, settled TXD, sound, merged data, IDE, CLEO, Lua",
                "REG-148");
        File w = new File(scratch, "world");
        write(new File(w, "modloader/modloader.ini"), "[Profiles.Default.Priority]\r\nMobil B = 80\r\n");
        write(new File(w, "modloader/Mobil A/infernus.dff"), "a");
        write(new File(w, "modloader/Mobil B/models/infernus.dff"), "b");
        write(new File(w, "modloader/Mobil A/data/carcols.dat"), "a");
        write(new File(w, "modloader/Mobil B/data/carcols.dat"), "b");
        write(new File(w, "modloader/Mobil A/data/handling.cfg"), "a");
        write(new File(w, "modloader/Mobil B/handling.cfg"), "b");
        write(new File(w, "modloader/Saitama/gta3.img/saitama.txd"), "img");
        write(new File(w, "modloader/Saitama/models/txd/saitama.txd"), "sprites");
        write(new File(w, "modloader/Mobil A/audio/sfx/genrl/bank_002/sound_003.wav"), "a");
        write(new File(w, "modloader/Mobil B/genrl/bank_2/sound_3.wav"), "b");
        write(new File(w, "modloader/Mobil A/data/maps/a.ide"), "objs\r\n1000, kursi, kursi, 100, 0\r\nend\r\n");
        write(new File(w, "modloader/Mobil B/data/maps/b.ide"), "objs\r\n1000, meja, meja, 100, 0\r\n"
                + "1001, x, x, 1, 0\r\nend\r\ncars\r\n# komentar\r\nend\r\n");
        write(new File(w, "modloader/Mobil A/cleo/sein.cs"), "cs");
        write(new File(w, "CLEO/sein.cs"), "cs");
        write(new File(w, "modloader/Mobil A/text.ipl"), "# text ipl");
        write(new File(w, "modloader/Mobil B/text.ipl"), "# text ipl");
        write(new File(w, "modloader/Mobil A/readme.txt"), "a");
        write(new File(w, "modloader/Mobil B/readme.txt"), "b");
        write(new File(w, "modloader/Mati/infernus.dff"), "off");
        write(new File(w, "modloader/modloader.ini"), "[Profiles.Default.Priority]\r\nMobil B = 80\r\n"
                + "[Profiles.Default.IgnoreMods]\r\nMati\r\n");
        write(new File(w, "moonloader/hud.lua"), "a");
        boolean caseSensitive = new File(w, "moonloader/HUD.lua").createNewFile();
        write(new File(w, "moonloader/lib/inicfg.lua"), "a");
        ModConflicts.Report r = ModConflicts.scan(w, ModProfiles.read(w), null);
        ModConflicts.Conflict c = find(r, ModConflicts.Kind.MODEL, "infernus.dff");
        Check.that(c != null && c.confirmed && c.sources.size() == 2 && c.winner.pack.equals("Mobil B"),
                "model: priority 80 wins");
        c = find(r, ModConflicts.Kind.FILE, "data/carcols.dat");
        Check.that(c != null && c.confirmed && c.winner.pack.equals("Mobil B"), "file");
        c = find(r, ModConflicts.Kind.MERGED, "data/handling.cfg");
        Check.that(c != null && !c.confirmed, "handling.cfg merged (a root data file too): potential");
        Check.that(find(r, ModConflicts.Kind.MODEL, "saitama.txd") == null
                && find(r, ModConflicts.Kind.FILE, "models/txd/saitama.txd") == null, "standalone TXD settled");
        c = find(r, ModConflicts.Kind.SOUND, "genrl/bank_2/sound_3");
        Check.that(c != null && c.confirmed && c.winner.pack.equals("Mobil B"), "sound by bank and number");
        c = find(r, ModConflicts.Kind.IDE, "1000");
        Check.that(c != null && !c.confirmed && c.note.contains("berbeda"), "IDE id: potential");
        Check.that(find(r, ModConflicts.Kind.IDE, "1001") == null, "one pack's id: none");
        c = find(r, ModConflicts.Kind.CLEO, "sein.cs");
        Check.that(c != null && c.confirmed && c.sources.size() == 2, "CLEO in a pack and in CLEO/");
        Check.that(find(r, ModConflicts.Kind.MODEL, "text.ipl") == null && find(r, ModConflicts.Kind.FILE,
                "text.ipl") == null, "a text IPL is not packed");
        for (ModConflicts.Conflict x : r.conflicts)
            Check.that(!x.line().contains("Mati") && !x.key.contains("readme"), "off pack / notes: " + x.line());
        if (caseSensitive) {
            c = find(r, ModConflicts.Kind.LUA, "hud.lua");
            Check.that(c != null && c.confirmed, "Lua scripts by case");
        } else {
            System.out.println("SKIP Lua case twins: this volume is case-insensitive");
        }
        Check.that(r.count(true) == (caseSensitive ? 5 : 4) && r.count(false) == 2,
                "counts " + r.count(true) + "/" + r.count(false));
        Check.that(find(r, ModConflicts.Kind.MODEL, "infernus.dff").line()
                .startsWith("PASTI  model infernus.dff: Mobil A, Mobil B \u2192 dipakai: Mobil B"), "line");

        Check.begin("another profile's conflicts before switching; ignored files and disabled packs left out",
                "REG-148");
        String two = ModProfiles.read(w) + "[Profiles.Satu.IgnoreMods]\r\nMobil B\r\n"
                + "[Profiles.Dua.IgnoreFiles]\r\n*.dff\r\n";
        r = ModConflicts.scan(w, two, "Satu");
        Check.eq(r.profile, "Satu", "profile");
        c = find(r, ModConflicts.Kind.MODEL, "infernus.dff");
        Check.that(c != null && c.sources.size() == 2 && c.sources.get(0).pack.equals("Mati")
                && c.winner.pack.equals("Mobil A"), "Mobil B off, Mati on in Satu: Mati vs Mobil A (path order)");
        Check.that(find(r, ModConflicts.Kind.CLEO, "sein.cs") != null, "the CLEO one still");
        r = ModConflicts.scan(w, two, "Dua");
        Check.that(find(r, ModConflicts.Kind.MODEL, "infernus.dff") == null, "IgnoreFiles *.dff");
        Check.that(find(r, ModConflicts.Kind.FILE, "data/carcols.dat") != null, "the rest stays");

        Check.begin("launcher wiring: off the UI thread, refused while the game runs, profile synced at PLAY",
                "REG-150");
        String gate = text(new File(System.getProperty("gtaind.javasrc", "port/android/app/src/main/java"),
                "mu/alma/gtasa/port/GateActivity.java")).replace("\r\n", "\n");
        for (String method : new String[]{"private void loadProfiles(", "private void changeProfiles(",
                "private void writeProfileExport(", "private void readProfileImport("}) {
            int at = gate.indexOf(method);
            int end = gate.indexOf("\n    }\n", at);
            String body = at < 0 || end < 0 ? "" : gate.substring(at, end);
            int work = body.indexOf("libraryWork.execute(");
            int firstIo = Integer.MAX_VALUE;
            for (String io : new String[]{"ModProfiles.read(", "ModProfiles.write(", "ModConflicts.scan(",
                    "openOutputStream(", "openInputStream("}) {
                int i = body.indexOf(io);
                if (i >= 0)
                    firstIo = Math.min(firstIo, i);
            }
            Check.that(work > 0 && firstIo != Integer.MAX_VALUE && work < firstIo, method + " work in libraryWork");
        }
        int change = gate.indexOf("private void changeProfiles(");
        String changeBody = gate.substring(change, gate.indexOf("\n    }\n", change));
        Check.that(changeBody.indexOf("gameProcessRunning()") > 0
                && changeBody.indexOf("gameProcessRunning()") < changeBody.indexOf("libraryWork.execute("),
                "changes refused while the game runs");
        int restoreAt = gate.indexOf("private void chooseProfileBackup(");
        String restoreBody = gate.substring(restoreAt, gate.indexOf("\n    private void openPluginManager(", restoreAt));
        Check.that(restoreBody.indexOf("gameProcessRunning()") > 0
                && restoreBody.indexOf("gameProcessRunning()") < restoreBody.indexOf("ModProfiles.restore("),
                "restore refused while the game runs");
        int checkAt = gate.indexOf("private void checkPluginsThenLaunch(");
        String checkBody = gate.substring(checkAt, gate.indexOf("\n    }\n", checkAt));
        Check.that(checkBody.contains("ModProfiles.active(ini)") && checkBody.contains("active.profile = profile;")
                && checkBody.indexOf("ModProfiles.read(dir)") < checkBody.indexOf("handler.post("),
                "PLAY: the launch carries modloader.ini's profile (read off the UI thread)");
        Check.that(gate.contains("profiles.setOnClickListener(v -> openProfiles());"), "MODS button");

        Check.begin("rule mirrors: GamePathOf, BankSoundPath, root notes, image folders", "REG-148");
        Check.eq(ModConflicts.gamePathOf("Mod/x/DATA/maps/a.IPL"), "data/maps/a.ipl", "game path");
        Check.eq(ModConflicts.gamePathOf("Mod/readme.txt"), "", "none");
        Check.eq(ModConflicts.bankSound("mod/genrl/bank_002/sound_010.wav"), "genrl/bank_2/sound_10", "sound");
        Check.that(ModConflicts.bankSound("mod/other/bank_1/sound_1.wav") == null
                && ModConflicts.bankSound("mod/genrl/bank_0/sound_1.wav") == null, "not sounds");
        Check.that(ModConflicts.rootNote("modloader.log.1") && ModConflicts.rootNote("cara.txt")
                && !ModConflicts.rootNote("infernus.dff") && !ModConflicts.rootNote("a/b.txt"), "root notes");
        Check.that(ModConflicts.insideImageFolder("mod/gta3.img/x.dff") && !ModConflicts.insideImageFolder("mod/x.img"),
                "image folders");
        Check.eq(ModConflicts.modNameOf("infernus.dff"), "infernus", "root file is a mod by its name");
    }
}
