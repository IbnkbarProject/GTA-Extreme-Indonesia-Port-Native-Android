// PRODUCTION: ModArchive.java ModArchiveNative.java ModInstallPlanner.java ModManifest.java ModInstaller.java ModFiles.java MiniJson.java AtomicText.java PluginPolicyFile.java PluginScanner.java RuntimeStatus.java CompatibilityReport.java CleoDependencyScanner.java LaunchConfiguration.java GameInstallationRegistry.java GameFolder.java ModControls.java
package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * P06 (REG-136..REG-141): the installer's planning, transaction, manifest and removal rules, on a scripted archive
 * (the native reader is test_mod_archive's), plus the JNI text protocol both sides speak.
 */
public class ModInstallerTest {
    static File scratch;
    static final byte[] CS = {0x03, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, (byte) 0x93, 0x0A};

    /** an archive whose entries and failures the test decides */
    static final class FakeArchive implements ModArchive {
        final List<Entry> entries = new ArrayList<Entry>();
        final List<byte[]> data = new ArrayList<byte[]>();
        String listError, extractError;
        int extracted;

        FakeArchive add(String name, byte[] bytes) {
            return add(name, bytes, bytes == null ? DIR : FILE, false, bytes == null ? 0 : bytes.length);
        }

        FakeArchive add(String name, byte[] bytes, int type, boolean encrypted, long size) {
            entries.add(new Entry(entries.size(), name, type, size, encrypted));
            data.add(bytes);
            return this;
        }

        @Override
        public Listing list(File archive) {
            return new Listing(listError, "ZIP 2.0 (deflation)", listError == null ? entries : new ArrayList<Entry>());
        }

        @Override
        public String extract(File archive, int[] indexes, File[] destinations, long maxEntryBytes, long maxTotal) {
            if (extractError != null)
                return extractError;
            long total = 0;
            for (int i = 0; i < indexes.length; i++) {
                byte[] b = data.get(indexes[i]);
                total += b.length;
                if (b.length > maxEntryBytes || total > maxTotal)
                    return "too_large";
                try {
                    if (!destinations[i].createNewFile())
                        return "write";
                    write(destinations[i], b);
                } catch (IOException e) {
                    return "write";
                }
                extracted++;
            }
            return null;
        }

        @Override
        public byte[] read(File archive, int index, int max) {
            byte[] b = data.get(index);
            return b != null && b.length <= max ? b : null;
        }

        @Override
        public void cancel(boolean on) {
        }

        @Override
        public long progress() {
            return 0;
        }
    }

    static void write(File f, byte[] b) throws IOException {
        f.getParentFile().mkdirs();
        try (FileOutputStream out = new FileOutputStream(f)) {
            out.write(b);
        }
    }

    static void write(File f, String text) throws IOException {
        write(f, text.getBytes(StandardCharsets.UTF_8));
    }

    static String text(File f) throws IOException {
        return new String(Files.readAllBytes(f.toPath()), StandardCharsets.UTF_8);
    }

    static byte[] bytes(String s) {
        return s.getBytes(StandardCharsets.UTF_8);
    }

    static File game(String name) throws IOException {
        File g = new File(scratch, name);
        new File(g, "models").mkdirs();
        new File(g, "data").mkdirs();
        new File(g, "CLEO").mkdirs();
        write(new File(g, "user/GTASAsf1.b"), "save");
        return g;
    }

    static ModInstallPlanner.Plan plan(File game, FakeArchive a, String archiveName) {
        return ModInstallPlanner.plan(archiveName, 1 << 20, a.list(new File(archiveName)), game,
                ModManifest.readAll(game, null), Long.MAX_VALUE);
    }

    static ModInstallPlanner.Item item(ModInstallPlanner.Plan p, String source) {
        for (ModInstallPlanner.Item it : p.items)
            if (it.source.equals(source))
                return it;
        return null;
    }

    static void deleteTree(File f) {
        File[] kids = f.listFiles();
        if (kids != null)
            for (File k : kids)
                deleteTree(k);
        f.delete();
    }

    public static void main(String[] args) throws Exception {
        scratch = Files.createTempDirectory("gtaind_p06_").toFile();
        try {
            run();
        } finally {
            deleteTree(scratch);
        }
        Check.finish("ModInstaller");
    }

    static void run() throws Exception {
        Check.begin("entry names: absolute, drive, .., hidden, control, reserved, too long are refused", "REG-136");
        String[][] refused = {{"/abs.cs", "path absolut"}, {"C:/drive.cs", "path drive Windows"},
                {"c:x.cs", "path drive Windows"}, {"../evil.cs", "naik folder (..)"},
                {"ok/../../back.cs", "naik folder (..)"}, {"a\\..\\b.cs", "naik folder (..)"},
                {".gtaind/plugins.conf", "nama tersembunyi"}, {"cleo/.hidden.cs", "nama tersembunyi"},
                {"cleo/a\u0001.cs", "karakter tidak valid"}, {"cleo/a:b.cs", "karakter tidak valid"},
                {"cleo/a?.cs", "karakter tidak valid"}, {"cleo/a.cs.", "nama tidak valid"},
                {"cleo/a.cs ", "nama tidak valid"}, {"", "nama kosong"}, {"./", "nama kosong"}};
        for (String[] r : refused) {
            String[] why = {""};
            Check.that(ModInstallPlanner.clean(r[0], why) == null && why[0].equals(r[1]), r[0] + " -> " + why[0]);
        }
        String[] why = {""};
        Check.eq(ModInstallPlanner.clean("Lampu sen\\cleo\\.\\x.cs", why), "Lampu sen/cleo/x.cs", "separators");
        Check.that(ModInstallPlanner.clean(null, why) == null && why[0].equals("nama file bukan UTF-8"), "not UTF-8");
        StringBuilder deep = new StringBuilder();
        for (int i = 0; i < 17; i++)
            deep.append("d/");
        Check.that(ModInstallPlanner.clean(deep + "x.cs", why) == null, "too deep");

        Check.begin("Lampu sen.rar's layout: the wrapper names the mod, the script goes to the game's own CLEO "
                + "folder, its text with it, the readme is skipped", "REG-137,REG-142");
        File g1 = game("g1");
        FakeArchive lampu = new FakeArchive().add("Lampu sen/", null).add("Lampu sen/cleo/", null)
                .add("Lampu sen/Cara Instal!.txt", bytes("Copy ke folder CLEO"))
                .add("Lampu sen/cleo/cleo_text/turn_indicators2.1.txt", bytes("[TI]"))
                .add("Lampu sen/cleo/turn_indicators2.1.cs", CS);
        ModInstallPlanner.Plan p = plan(g1, lampu, "Lampu sen.rar");
        Check.that(p.blocked == null, String.valueOf(p.blocked));
        Check.eq(p.modName, "Lampu sen", "mod name from the wrapper");
        Check.eq(p.modId, "lampu-sen", "id");
        Check.eq(item(p, "Lampu sen/cleo/turn_indicators2.1.cs").dest, "CLEO/turn_indicators2.1.cs", "script");
        Check.that(item(p, "Lampu sen/cleo/turn_indicators2.1.cs").executable, "a script waits for approval");
        Check.eq(item(p, "Lampu sen/cleo/cleo_text/turn_indicators2.1.txt").dest,
                "CLEO/cleo_text/turn_indicators2.1.txt", "its text");
        Check.eq(item(p, "Lampu sen/Cara Instal!.txt").action, ModInstallPlanner.Action.SKIP, "readme skipped");
        File g1b = game("g1b");
        new File(g1b, "CLEO").delete();
        new File(g1b, "cleo").mkdirs();
        Check.eq(item(plan(g1b, lampu, "x.zip"), "Lampu sen/cleo/turn_indicators2.1.cs").dest,
                "cleo/turn_indicators2.1.cs", "the folder's own spelling is kept");

        Check.begin("routing: Lua, ELF plugins, Windows binaries, game files into a ModLoader pack, "
                + "existing packs, modloader.ini", "REG-137");
        FakeArchive mixed = new FakeArchive().add("hud.lua", bytes("print(1)")).add("lib/x.so", bytes("ELF"))
                .add("CLEO+.cleo", bytes("MZ")).add("mod.asi", bytes("MZ")).add("infernus.dff", bytes("dff"))
                .add("data/handling.cfg", bytes("cfg")).add("modloader/Mobil/infernus.txd", bytes("txd"))
                .add("modloader/loose.txd", bytes("txd")).add("modloader/modloader.ini", bytes("[Profiles]"))
                .add("moonloader/lib/inicfg.lua", bytes("--")).add("scripts/readme.txt", bytes("r"))
                .add("tutorial.jpg", bytes("jpg")).add("thing.xyz", bytes("?")).add("GTASAsf1.b", bytes("save"))
                .add("cleo/a.cs", CS).add("cleo/a.ini", bytes("[a]"));
        p = plan(g1, mixed, "Paket Mod v2.zip");
        Check.eq(p.modName, "Paket Mod v2", "no wrapper: the archive's name");
        Check.eq(item(p, "hud.lua").dest, "moonloader/hud.lua", "Lua");
        Check.eq(item(p, "lib/x.so").dest, "scripts/x.so", "ELF plugin");
        Check.that(item(p, "lib/x.so").executable && item(p, "hud.lua").executable, "executables");
        Check.eq(item(p, "CLEO+.cleo").action, ModInstallPlanner.Action.REFUSE, "Windows CLEO plugin");
        Check.eq(item(p, "mod.asi").reason, "program/plugin Windows: tidak bisa jalan di Android", "ASI");
        Check.eq(item(p, "infernus.dff").dest, "modloader/Paket Mod v2/infernus.dff", "model into a pack");
        Check.eq(item(p, "data/handling.cfg").dest, "modloader/Paket Mod v2/data/handling.cfg",
                "a game data file never replaces the original");
        Check.eq(item(p, "modloader/Mobil/infernus.txd").dest, "modloader/Mobil/infernus.txd", "existing pack");
        Check.eq(item(p, "modloader/loose.txd").dest, "modloader/Paket Mod v2/loose.txd", "loose in modloader/");
        Check.eq(item(p, "modloader/modloader.ini").action, ModInstallPlanner.Action.REFUSE, "modloader.ini");
        Check.eq(item(p, "moonloader/lib/inicfg.lua").dest, "moonloader/lib/inicfg.lua", "moonloader tree");
        Check.eq(item(p, "scripts/readme.txt").action, ModInstallPlanner.Action.SKIP, "scripts/ only ELF");
        Check.eq(item(p, "tutorial.jpg").action, ModInstallPlanner.Action.SKIP, "image skipped");
        Check.eq(item(p, "thing.xyz").action, ModInstallPlanner.Action.SKIP, "unknown skipped");
        Check.eq(item(p, "GTASAsf1.b").action, ModInstallPlanner.Action.SKIP, "a save is never installed");
        Check.eq(item(p, "cleo/a.ini").dest, "CLEO/a.ini", "a script's ini");
        for (ModInstallPlanner.Item it : p.items)
            if (it.installs()) {
                String first = it.dest.split("/")[0].toLowerCase();
                Check.that(Arrays.asList("cleo", "moonloader", "modloader", "scripts").contains(first),
                        "only loader folders: " + it.dest);
            }

        Check.begin("refused entries: links, devices, hostile names, duplicates by case, blocked paths",
                "REG-136");
        FakeArchive bad = new FakeArchive().add("cleo/link.cs", new byte[0], ModArchive.LINK, false, 0)
                .add("cleo/dev", new byte[0], ModArchive.OTHER, false, 0).add("../evil.cs", CS)
                .add("cleo/Dup.cs", CS).add("CLEO/dup.CS", CS).add(null, CS, ModArchive.FILE, false, 10)
                .add("scripts/sub/x.so", bytes("ELF"));
        File g2 = game("g2");
        write(new File(g2, "scripts"), "a file where a folder should be");
        p = plan(g2, bad, "bad.zip");
        Check.eq(item(p, "cleo/link.cs").reason, "tautan (symlink/hardlink)", "link");
        Check.eq(item(p, "cleo/dev").reason, "bukan file biasa", "device");
        Check.eq(item(p, "../evil.cs").action, ModInstallPlanner.Action.REFUSE, "climb");
        Check.eq(item(p, "CLEO/dup.CS").reason, "nama ganda di arsip", "case duplicate");
        Check.eq(item(p, "?").reason, "nama file bukan UTF-8", "undecodable name");
        Check.eq(item(p, "scripts/sub/x.so").reason, "jalur tujuan terhalang file", "a file on the way");
        Check.eq(item(p, "cleo/Dup.cs").action, ModInstallPlanner.Action.INSTALL, "the first of the pair");

        Check.begin("a destination resolves inside the game folder, with no link on the way", "REG-136");
        Check.that(ModInstallPlanner.inside(g2, "../outside.cs") == null, ".. leaves");
        Check.that(ModInstallPlanner.inside(g2, "CLEO/x.cs") != null, "a plain path stays");
        File outside = new File(scratch, "elsewhere");
        outside.mkdirs();
        File g2link = game("g2link");
        new File(g2link, "CLEO").delete();
        boolean linked;
        try {
            Files.createSymbolicLink(new File(g2link, "CLEO").toPath(), outside.toPath());
            linked = true;
        } catch (IOException | UnsupportedOperationException | SecurityException e) {
            linked = false;
        }
        if (!linked)
            System.out.println("SKIP symlink case: this host cannot make links");
        else {
            Check.that(ModInstallPlanner.inside(g2link, "CLEO/x.cs") == null, "CLEO -> elsewhere refused");
            Check.eq(item(plan(g2link, lampu, "l.zip"), "Lampu sen/cleo/turn_indicators2.1.cs").reason,
                    "di luar folder game", "the plan says so");
        }

        Check.begin("blocked plans: unreadable, encrypted, too big, bomb ratio, no space, nothing to install",
                "REG-136");
        FakeArchive err = new FakeArchive();
        err.listError = "multivolume";
        Check.that(plan(g1, err, "x.part1.rar").blocked.contains("terpecah"), "split archive");
        FakeArchive enc = new FakeArchive().add("cleo/a.cs", CS, ModArchive.FILE, true, 10);
        Check.that(plan(g1, enc, "e.7z").blocked.contains("berpassword"), "encrypted");
        FakeArchive big = new FakeArchive().add("cleo/a.cs", CS, ModArchive.FILE, false, 2L << 30);
        Check.that(plan(g1, big, "b.zip").blocked.contains("1 GiB"), "entry too big");
        FakeArchive bomb = new FakeArchive().add("modloader/x/a.img", CS, ModArchive.FILE, false, 900L << 20);
        Check.that(ModInstallPlanner.plan("bomb.zip", 1 << 20, bomb.list(null), g1, new ArrayList<ModManifest>(),
                Long.MAX_VALUE).blocked.contains("rasio"), "900 MiB from 1 MiB");
        Check.that(ModInstallPlanner.plan("ok.zip", 300L << 20, bomb.list(null), g1, new ArrayList<ModManifest>(),
                Long.MAX_VALUE).blocked == null, "900 MiB from 300 MiB is fine");
        Check.that(ModInstallPlanner.plan("ok.zip", 300L << 20, bomb.list(null), g1, new ArrayList<ModManifest>(),
                100L << 20).blocked.contains("ruang"), "no space");
        FakeArchive docs = new FakeArchive().add("readme.txt", bytes("r")).add("x.asi", bytes("MZ"));
        Check.that(plan(g1, docs, "d.zip").blocked.contains("tidak ada file"), "nothing to install");

        Check.begin("install: staged, moved, manifest written, staging and journal gone; scripts wait for "
                + "approval (plugins.conf written first, the old ones approved)", "REG-138,REG-140");
        File g3 = game("g3");
        write(new File(g3, "CLEO/old.cs"), "old script");
        p = plan(g3, lampu, "Lampu sen.rar");
        ModInstaller.Outcome o = ModInstaller.install(g3, new File("Lampu sen.rar"), lampu, p, false, true, "inst-1",
                1000);
        Check.that(o.ok, o.error);
        File cs = new File(g3, "CLEO/turn_indicators2.1.cs");
        Check.that(Arrays.equals(Files.readAllBytes(cs.toPath()), CS), "script in place");
        Check.eq(text(new File(g3, "CLEO/cleo_text/turn_indicators2.1.txt")), "[TI]", "text in place");
        Check.that(!new File(g3, "Cara Instal!.txt").exists(), "readme not installed");
        ModManifest m = ModManifest.parse(text(ModManifest.fileOf(g3, "lampu-sen")), "lampu-sen");
        Check.that(m != null && m.files.size() == 2 && m.backups.isEmpty() && m.installationId.equals("inst-1"),
                "manifest");
        String[] left = new File(g3, ".gtaind/staging").list();
        Check.that(left == null || left.length == 0, "staging empty");
        String[] journals = new File(g3, ".gtaind/install").list();
        Check.that(journals == null || journals.length == 0, "journal gone");
        PluginPolicyFile policy = PluginPolicyFile.read(g3);
        Check.that(policy.present && policy.valid, "plugins.conf written");
        Check.eq(policy.decide("cleo/old.cs", ModFiles.sha256(new File(g3, "CLEO/old.cs"))),
                PluginPolicyFile.Decision.LOAD, "the script already there stays approved");
        Check.eq(policy.decide("cleo/turn_indicators2.1.cs", ModFiles.sha256(cs)), PluginPolicyFile.Decision.PENDING,
                "the installed script waits");
        Check.that(ModInstaller.history(g3, 5).get(0).endsWith("\tinstall\tlampu-sen\t2"), "history");

        Check.begin("replacing: only with consent, the old file backed up, put back when the mod goes", "REG-138");
        File g4 = game("g4");
        write(new File(g4, "CLEO/turn_indicators2.1.cs"), "the player's own version");
        p = plan(g4, lampu, "Lampu sen.rar");
        Check.eq(item(p, "Lampu sen/cleo/turn_indicators2.1.cs").action, ModInstallPlanner.Action.OVERWRITE,
                "existing file");
        Check.that(ModInstallPlanner.describe(p, 50).contains("menimpa file yang sudah ada; dicadangkan"), "preview says so");
        o = ModInstaller.install(g4, new File("Lampu sen.rar"), lampu, p, false, true, "", 2000);
        Check.that(!o.ok && o.error.contains("persetujuan"), "refused without consent");
        Check.eq(text(new File(g4, "CLEO/turn_indicators2.1.cs")), "the player's own version", "untouched");
        o = ModInstaller.install(g4, new File("Lampu sen.rar"), lampu, plan(g4, lampu, "Lampu sen.rar"), true, true,
                "", 3000);
        Check.that(o.ok, o.error);
        m = ModManifest.parse(text(ModManifest.fileOf(g4, "lampu-sen")), "lampu-sen");
        Check.that(m.backups.size() == 1, "one backup");
        File backup = new File(g4, ".gtaind/backups/originals/" + m.backups.get(0).backup);
        Check.eq(text(backup), "the player's own version", "backed up");
        o = ModInstaller.uninstall(g4, "lampu-sen", 4000);
        Check.that(o.ok, o.error);
        Check.eq(text(new File(g4, "CLEO/turn_indicators2.1.cs")), "the player's own version", "restored");
        Check.that(!new File(g4, "CLEO/cleo_text").exists(), "the empty folder it made is gone");
        Check.that(new File(g4, "CLEO").isDirectory(), "CLEO itself stays");
        Check.that(!ModManifest.fileOf(g4, "lampu-sen").exists(), "manifest gone");

        Check.begin("uninstall keeps what changed, what another mod also owns, and never leaves the game folder",
                "REG-139");
        File g5 = game("g5");
        FakeArchive two = new FakeArchive().add("cleo/a.cs", CS).add("cleo/b.cs", CS).add("cleo/c.cs", CS);
        Check.that(ModInstaller.install(g5, new File("Dua.zip"), two, plan(g5, two, "Dua.zip"), false, true, "", 1)
                .ok, "install");
        write(new File(g5, "CLEO/b.cs"), "edited by the player");
        new File(g5, "CLEO/c.cs").delete();
        ModManifest other = new ModManifest();
        other.id = "lain";
        other.name = "Mod Lain";
        other.files.add(new ModManifest.FileRec("CLEO/a.cs", ModFiles.sha256(new File(g5, "CLEO/a.cs")), 10));
        Check.that(other.write(g5), "a second manifest");
        o = ModInstaller.uninstall(g5, "dua", 5);
        Check.that(o.ok, o.error);
        Check.that(new File(g5, "CLEO/a.cs").exists() && o.lines.contains("dipertahankan (dipakai mod lain): "
                + "CLEO/a.cs"), "shared kept");
        Check.that(o.lines.contains("dipertahankan (sudah diubah): CLEO/b.cs"), "changed kept");
        Check.that(o.lines.contains("sudah tidak ada: CLEO/c.cs"), "missing reported");
        Check.eq(text(new File(g5, "CLEO/b.cs")), "edited by the player", "player's edit intact");

        Check.begin("a tampered manifest: bad entries dropped and reported, nothing outside the mod touched",
                "REG-139");
        File g6 = game("g6");
        write(new File(g6, "CLEO/keep.cs"), "keep");
        String keepSha = ModFiles.sha256(new File(g6, "CLEO/keep.cs"));
        String saveSha = ModFiles.sha256(new File(g6, "user/GTASAsf1.b"));
        String evil = "{\"schema\":1,\"id\":\"jahat\",\"name\":\"Jahat\",\"files\":["
                + "{\"path\":\"../outside.txt\",\"sha256\":\"" + keepSha + "\",\"size\":4},"
                + "{\"path\":\"/etc/hosts\",\"sha256\":\"" + keepSha + "\",\"size\":4},"
                + "{\"path\":\"user/GTASAsf1.b\",\"sha256\":\"" + saveSha + "\",\"size\":4},"
                + "{\"path\":\".gtaind/plugins.conf\",\"sha256\":\"" + keepSha + "\",\"size\":4},"
                + "{\"path\":\"CLEO/keep.cs\",\"sha256\":\"zz\",\"size\":4},"
                + "{\"path\":\"CLEO\\\\keep.cs\",\"sha256\":\"" + keepSha + "\",\"size\":4},"
                + "{\"path\":\"models/gta3.img\",\"sha256\":\"" + keepSha + "\",\"size\":4}],"
                + "\"backups\":[{\"path\":\"CLEO/x.cs\",\"backup\":\"../../user/GTASAsf1.b\",\"sha256\":\"" + saveSha
                + "\"}]}";
        write(ModManifest.fileOf(g6, "jahat"), evil);
        write(new File(scratch, "outside.txt"), "keep");
        List<String> problems = new ArrayList<String>();
        List<ModManifest> all = ModManifest.readAll(g6, problems);
        Check.that(all.size() == 1 && all.get(0).files.isEmpty() && all.get(0).backups.isEmpty(),
                "every entry dropped");
        Check.eq(problems.size(), 8, "each reported");
        o = ModInstaller.uninstall(g6, "jahat", 6);
        Check.that(o.ok, o.error);
        Check.that(new File(g6, "user/GTASAsf1.b").exists() && new File(g6, "CLEO/keep.cs").exists()
                && new File(scratch, "outside.txt").exists(), "nothing deleted");
        write(ModManifest.fileOf(g6, "x"), "{\"schema\":1,\"id\":\"y\",\"files\":[]}");
        write(ModManifest.fileOf(g6, "z"), "not json");
        problems.clear();
        Check.eq(ModManifest.readAll(g6, problems).size(), 0, "wrong id / not JSON: not used");
        Check.that(ModInstaller.uninstall(g6, "z", 7).error.contains("tidak terbaca"), "unreadable: no removal");

        Check.begin("failures roll back: a broken extraction, a move that cannot happen, a journal left by a "
                + "killed launcher (and one whose manifest was already written)", "REG-138");
        File g7 = game("g7");
        FakeArchive broken = new FakeArchive().add("cleo/a.cs", CS).add("cleo/b.cs", CS);
        broken.extractError = "corrupt";
        o = ModInstaller.install(g7, new File("b.zip"), broken, plan(g7, broken, "b.zip"), false, true, "", 1);
        Check.that(!o.ok && o.error.equals(ModArchive.explain("corrupt")), "extraction error explained");
        Check.that(!new File(g7, "CLEO/a.cs").exists() && !ModManifest.fileOf(g7, "b").exists(), "nothing installed");
        String[] staging = new File(g7, ".gtaind/staging").list();
        Check.that(staging == null || staging.length == 0, "staging cleaned");
        write(new File(g7, "CLEO/old.cs"), "old");
        FakeArchive ok2 = new FakeArchive().add("cleo/a.cs", CS).add("cleo/old.cs", bytes("new")).add("cleo/z.cs", CS);
        ModInstallPlanner.Plan mid = plan(g7, ok2, "c.zip");
        new File(g7, "CLEO/z.cs").mkdirs();  // appears after planning: the third move cannot happen
        o = ModInstaller.install(g7, new File("c.zip"), ok2, mid, true, true, "", 2);
        Check.that(!o.ok, "failed mid-way");
        Check.that(!new File(g7, "CLEO/a.cs").exists(), "the first move undone");
        Check.eq(text(new File(g7, "CLEO/old.cs")), "old", "the replaced file is back");
        Check.that(!ModManifest.fileOf(g7, "c").exists(), "no manifest");
        new File(g7, "CLEO/z.cs").delete();
        // a journal as a killed launcher leaves it: the first step moved, the second not
        File g8 = game("g8");
        write(new File(g8, "CLEO/a.cs"), CS);
        write(new File(g8, "CLEO/b.cs"), "players");
        String aSha = ModFiles.sha256(new File(g8, "CLEO/a.cs"));
        write(new File(g8, ".gtaind/backups/originals/t1/CLEO/a.cs"), "original a");
        write(new File(g8, ".gtaind/staging/t1/1"), CS);
        write(new File(g8, ".gtaind/install/t1.journal"), "{\"schema\":1,\"tx\":\"t1\",\"mod\":\"m\",\"steps\":["
                + "{\"dest\":\"CLEO/a.cs\",\"sha256\":\"" + aSha + "\",\"size\":10,\"staged\":\"0\","
                + "\"backup\":\"t1/CLEO/a.cs\",\"original\":true},"
                + "{\"dest\":\"CLEO/b.cs\",\"sha256\":\"" + aSha + "\",\"size\":10,\"staged\":\"1\","
                + "\"backup\":\"t1/CLEO/b.cs\",\"original\":true}]}");
        write(new File(g8, ".gtaind/staging/orphan/0"), "left");
        List<String> rec = ModInstaller.recover(g8);
        Check.eq(text(new File(g8, "CLEO/a.cs")), "original a", "moved step undone, original back");
        Check.eq(text(new File(g8, "CLEO/b.cs")), "players", "unmoved step untouched");
        Check.that(!new File(g8, ".gtaind/install/t1.journal").exists(), "journal gone");
        Check.that(!new File(g8, ".gtaind/staging/t1").exists() && !new File(g8, ".gtaind/staging/orphan").exists(),
                "staging gone");
        Check.that(rec.contains("instalasi yang terputus dibatalkan (t1)"), "reported");
        File g9 = game("g9");
        write(new File(g9, "CLEO/a.cs"), CS);
        write(new File(g9, ".gtaind/backups/originals/t2/CLEO/a.cs"), "mod's older copy");
        ModManifest done = new ModManifest();
        done.id = "m";
        done.name = "M";
        done.files.add(new ModManifest.FileRec("CLEO/a.cs", aSha, 10));
        done.write(g9);
        write(new File(g9, ".gtaind/install/t2.journal"), "{\"schema\":1,\"tx\":\"t2\",\"mod\":\"m\",\"steps\":["
                + "{\"dest\":\"CLEO/a.cs\",\"sha256\":\"" + aSha + "\",\"size\":10,\"staged\":\"0\","
                + "\"backup\":\"t2/CLEO/a.cs\",\"original\":false}]}");
        rec = ModInstaller.recover(g9);
        Check.that(Arrays.equals(Files.readAllBytes(new File(g9, "CLEO/a.cs").toPath()), CS),
                "a committed install is kept");
        Check.that(!new File(g9, ".gtaind/backups/originals/t2/CLEO/a.cs").exists(), "its own old copy dropped");
        Check.that(rec.contains("instalasi yang hampir selesai dirampungkan (t2)"), "reported as finished");
        write(new File(g9, ".gtaind/install/t3.journal"), "{\"steps\":[{\"dest\":\"../../x\",\"sha256\":\"" + aSha
                + "\"}]}");
        rec = ModInstaller.recover(g9);
        Check.that(rec.contains("jurnal instalasi rusak dibiarkan: t3.journal")
                && new File(g9, ".gtaind/install/t3.journal").exists(), "a bad journal acts on nothing");

        Check.begin("update: same mod name -> its own files replaced without asking, files only the old version "
                + "had removed, the game's backup carried over", "REG-138,REG-139");
        File g10 = game("g10");
        write(new File(g10, "CLEO/a.cs"), "game's a");
        FakeArchive v1 = new FakeArchive().add("Sein/cleo/a.cs", CS).add("Sein/cleo/b.cs", CS);
        Check.that(ModInstaller.install(g10, new File("v1.zip"), v1, plan(g10, v1, "v1.zip"), true, true, "", 1).ok,
                "v1");
        FakeArchive v2 = new FakeArchive().add("Sein/cleo/a.cs", bytes("v2 a")).add("Sein/cleo/c.cs", CS);
        p = plan(g10, v2, "v2.zip");
        Check.eq(p.updateOf, "sein", "an update");
        Check.eq(item(p, "Sein/cleo/a.cs").action, ModInstallPlanner.Action.REPLACE_OWN, "own file");
        Check.that(p.count(ModInstallPlanner.Action.OVERWRITE) == 0, "no consent needed");
        o = ModInstaller.install(g10, new File("v2.zip"), v2, p, false, true, "", 2);
        Check.that(o.ok, o.error);
        Check.eq(text(new File(g10, "CLEO/a.cs")), "v2 a", "replaced");
        Check.that(!new File(g10, "CLEO/b.cs").exists() && new File(g10, "CLEO/c.cs").exists(), "b gone, c added");
        m = ModManifest.parse(text(ModManifest.fileOf(g10, "sein")), "sein");
        Check.that(m.files.size() == 2 && m.backups.size() == 1, "manifest of v2, the game's a still backed up");
        Check.that(ModInstaller.uninstall(g10, "sein", 3).ok, "remove");
        Check.eq(text(new File(g10, "CLEO/a.cs")), "game's a", "the game's file back after an update");

        Check.begin("update over a file the player edited since: asks before replacing it", "REG-138");
        File g11 = game("g11");
        Check.that(ModInstaller.install(g11, new File("v1.zip"), v1, plan(g11, v1, "v1.zip"), false, true, "", 1).ok,
                "v1");
        write(new File(g11, "CLEO/a.cs"), "edited after install");
        p = plan(g11, v2, "v2.zip");
        Check.eq(item(p, "Sein/cleo/a.cs").action, ModInstallPlanner.Action.OVERWRITE, "no longer the mod's own");
        Check.that(!ModInstaller.install(g11, new File("v2.zip"), v2, p, false, true, "", 2).ok, "needs consent");
        Check.eq(text(new File(g11, "CLEO/a.cs")), "edited after install", "untouched");

        Check.begin("launcher wiring: archive and file work off the UI thread, entry in MODS, HOME untouched",
                "REG-141");
        String gate = text(new File(System.getProperty("gtaind.javasrc", "port/android/app/src/main/java"),
                "mu/alma/gtasa/port/GateActivity.java"))
                .replace("\r\n", "\n");
        for (String method : new String[]{"private void prepareInstall(", "private void runInstall(",
                "private void loadInstalledMods(", "private void confirmUninstall("}) {
            int at = gate.indexOf(method);
            int end = gate.indexOf("\n    }\n", at);
            String body = at < 0 || end < 0 ? "" : gate.substring(at, end);
            int work = body.indexOf("libraryWork.execute(");
            int firstIo = Integer.MAX_VALUE;
            for (String io : new String[]{"ModInstaller.", "modArchive.list(", "modArchive.extract(",
                    "modArchive.read(", "ModManifest.readAll(", "openInputStream("}) {
                int i = body.indexOf(io);
                if (i >= 0)
                    firstIo = Math.min(firstIo, i);
            }
            Check.that(work > 0 && firstIo != Integer.MAX_VALUE && work < firstIo, method + " work in libraryWork");
        }
        Check.that(gate.contains("install.setOnClickListener(v -> pickModArchive());")
                && gate.contains("installedMods.setOnClickListener(v -> openInstalledMods());"), "MODS buttons");
        Check.that(gate.contains("scanner.analyse(bytes)"), "CLEO dependency report before confirmation");
        Check.that(gate.contains("requestCode == REQUEST_INSTALL_ARCHIVE"), "picker result");

        Check.begin("the JNI text both sides speak; the native method table matches the Java declarations",
                "REG-141");
        ModArchive.Listing l = ModArchive.parseListing("ok\tRAR\n1\t0\t0\t4c616d7075\n0\t2998\t0\t612e6373\n"
                + "0\t-1\t1\tff\n");
        Check.that(l.error == null && l.format.equals("RAR") && l.entries.size() == 3, "parsed");
        Check.that(l.entries.get(0).type == ModArchive.DIR && l.entries.get(0).name.equals("Lampu"), "hex name");
        Check.that(l.entries.get(1).size == 2998 && l.entries.get(1).index == 1, "size and index");
        Check.that(l.entries.get(2).name == null && l.entries.get(2).encrypted && l.entries.get(2).size == -1,
                "invalid UTF-8 -> no name");
        Check.eq(ModArchive.parseListing("err\tpassword\t-1\tThe archive header is encrypted\n").error, "password",
                "error code");
        for (String broken2 : new String[]{null, "", "ok\n", "ok\tZIP\n0\t1\t0\n", "ok\tZIP\n9\t1\t0\t61\n",
                "ok\tZIP\n0\t1\t2\t61\n", "ok\tZIP\n0\tx\t0\t61\n", "ok\tZIP\n0\t1\t0\t6\n", "ok\tZIP\n0\t-2\t0\t61\n"})
            Check.eq(ModArchive.parseListing(broken2).error, "corrupt", "malformed -> corrupt: " + broken2);
        Check.that(ModArchive.parseExtract("ok\t12\n") == null, "extract ok");
        Check.eq(ModArchive.parseExtract("err\ttoo_large\t3\t\n"), "too_large", "extract error");
        Check.eq(ModArchive.parseExtract("garbage"), "corrupt", "extract garbage");
        String jni = new String(Files.readAllBytes(Paths.get(
                "port/android/app/src/main/cpp/archive/archive_jni.cpp")), StandardCharsets.UTF_8);
        Check.that(jni.contains("\"err\\t%s\\t%d\\t\"") && jni.contains("\"%d\\t%lld\\t%d\\t\"")
                && jni.contains("\"ok\\t\" + Clean(r.format)") && jni.contains("\"ok\\t%lld\\n\""), "formats");
        Check.that(jni.contains("FindClass(\"mu/alma/gtasa/port/ModArchiveNative\")"), "class");
        String[][] sigs = {{"list", "(Ljava/lang/String;J)Ljava/lang/String;"},
                {"extract", "(Ljava/lang/String;[I[Ljava/lang/String;JJ)Ljava/lang/String;"},
                {"read", "(Ljava/lang/String;II)[B"}, {"cancel", "(Z)V"}, {"progress", "()J"}};
        for (String[] s : sigs)
            Check.that(jni.contains("{\"" + s[0] + "\", \"" + s[1] + "\""), "native " + s[0]);
        Class<?> cls = ModArchiveNative.class;
        Check.that(cls.getDeclaredMethod("list", String.class, long.class).getReturnType() == String.class
                && cls.getDeclaredMethod("extract", String.class, int[].class, String[].class, long.class, long.class)
                .getReturnType() == String.class
                && cls.getDeclaredMethod("read", String.class, int.class, int.class).getReturnType() == byte[].class
                && cls.getDeclaredMethod("cancel", boolean.class).getReturnType() == void.class
                && cls.getDeclaredMethod("progress").getReturnType() == long.class, "Java declarations");
        for (String code : new String[]{"open", "format", "corrupt", "password", "method", "multivolume",
                "too_many_entries", "too_large", "size_mismatch", "bad_request", "write", "cancelled"}) {
            Check.that(!ModArchive.explain(code).startsWith("gagal ("), "explained: " + code);
            Check.that(text(new File("port/linux/platform/mod_archive.cpp")).contains("return \"" + code + "\";"),
                    "native name: " + code);
        }
    }
}
