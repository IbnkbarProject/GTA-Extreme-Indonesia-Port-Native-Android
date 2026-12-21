package mu.alma.gtasa.port;

import java.io.File;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;

/**
 * v1.1.0 (55) P06: installs a planned archive as one transaction, and removes an installed mod (REG-138, REG-139,
 * REG-140). Everything the installer keeps is under &lt;game&gt;/.gtaind/:
 *
 *   staging/&lt;tx&gt;/&lt;n&gt;        extracted files, outside every loader's folders, until they are checked
 *   install/&lt;tx&gt;.journal   what is being moved; a journal left behind (killed mid-way) is rolled back
 *   backups/originals/&lt;tx&gt;/  files an install replaced (restored when the mod is removed)
 *   mods/&lt;id&gt;.json         what a mod owns (ModManifest)
 *   mods/history.log       one line per install and removal
 *
 * A file is deleted (uninstall, rollback, update) only when it is listed for that mod and no other, resolves
 * inside the game folder without a link on the way, and still has the hash it was installed with. Anything else
 * stays and is reported. A script or plugin that is installed waits for the player's approval (plugins.conf):
 * when the game folder has no plugins.conf yet, the files already there are approved first, as PLAY does.
 */
final class ModInstaller {
    static final String STAGING = ".gtaind/staging", JOURNALS = ".gtaind/install",
            ORIGINALS = ".gtaind/backups/originals", HISTORY = ".gtaind/mods/history.log";

    static final class Outcome {
        boolean ok;
        String error = "";
        final List<String> lines = new ArrayList<String>();

        Outcome fail(String why) {
            ok = false;
            error = why;
            return this;
        }
    }

    private ModInstaller() {
    }

    /** a transaction id: time and a random part, [0-9a-f] only */
    static String newTx(long now) {
        return Long.toHexString(now) + "-" + Long.toHexString(Double.doubleToLongBits(Math.random()) & 0xffffffL);
    }

    private static final class Step {
        final String dest, sha;
        final long size;
        final String staged;    // file name under staging/<tx>/
        final String backup;    // under ORIGINALS, "" when nothing was replaced
        final boolean original; // the replaced file is the game's or the user's (kept), not this mod's old copy

        Step(String dest, String sha, long size, String staged, String backup, boolean original) {
            this.dest = dest;
            this.sha = sha;
            this.size = size;
            this.staged = staged;
            this.backup = backup;
            this.original = original;
        }
    }

    private static String journalText(String tx, String modId, List<Step> steps) {
        StringBuilder b = new StringBuilder("{\"schema\":1,\"tx\":").append(MiniJson.quote(tx)).append(",\"mod\":")
                .append(MiniJson.quote(modId)).append(",\"steps\":[");
        for (int i = 0; i < steps.size(); i++) {
            Step s = steps.get(i);
            b.append(i == 0 ? "\n" : ",\n").append("{\"dest\":").append(MiniJson.quote(s.dest)).append(",\"sha256\":\"")
                    .append(s.sha).append("\",\"size\":").append(s.size).append(",\"staged\":")
                    .append(MiniJson.quote(s.staged)).append(",\"backup\":").append(MiniJson.quote(s.backup))
                    .append(",\"original\":").append(s.original).append('}');
        }
        return b.append("]}\n").toString();
    }

    @SuppressWarnings("unchecked")
    private static List<Step> parseJournal(String text) {
        List<Step> out = new ArrayList<Step>();
        Map<String, Object> o;
        try {
            o = MiniJson.object(text);
        } catch (IllegalArgumentException e) {
            return null;
        }
        Object steps = o.get("steps");
        if (!(steps instanceof List))
            return null;
        for (Object x : (List<Object>) steps) {
            if (!(x instanceof Map))
                return null;
            Map<String, Object> m = (Map<String, Object>) x;
            String dest = MiniJson.str(m, "dest", ""), sha = MiniJson.str(m, "sha256", "");
            String backup = MiniJson.str(m, "backup", "");
            String[] why = {""};
            if (!ModManifest.validPath(dest) || !PluginPolicyFile.isHex64(sha)
                    || (!backup.isEmpty() && !backup.equals(ModInstallPlanner.clean(backup, why))))
                return null;
            out.add(new Step(dest, sha, MiniJson.num(m, "size", -1), MiniJson.str(m, "staged", ""), backup,
                    MiniJson.bool(m, "original", true)));
        }
        return out;
    }

    /** the loader folder (CLEO, moonloader, modloader, scripts) a game path is in: pruning stops below it */
    private static File topOf(File game, String rel) {
        int slash = rel.indexOf('/');
        return GameFolder.child(game, slash < 0 ? rel : rel.substring(0, slash));
    }

    /** the journal's transaction was committed: the mod's manifest lists every step with the same hash */
    private static boolean committed(File game, String modId, List<Step> steps) {
        if (!ModManifest.validId(modId))
            return false;
        ModManifest m = ModManifest.parse(AtomicText.read(ModManifest.fileOf(game, modId)), modId);
        if (m == null)
            return false;
        Map<String, String> sha = new HashMap<String, String>();
        for (ModManifest.FileRec f : m.files)
            sha.put(ModInstallPlanner.lower(f.path), f.sha);
        for (Step s : steps)
            if (!s.sha.equals(sha.get(ModInstallPlanner.lower(s.dest))))
                return false;
        return true;
    }

    private static String journalMod(String text) {
        try {
            return MiniJson.str(MiniJson.object(text), "mod", "");
        } catch (IllegalArgumentException e) {
            return "";
        }
    }

    /** a committed transaction's last step: this mod's own previous copies are not kept */
    private static void dropOwnBackups(File game, List<Step> steps) {
        for (Step s : steps)
            if (!s.original && !s.backup.isEmpty()) {
                File b = ModInstallPlanner.inside(game, ORIGINALS + "/" + s.backup);
                if (b != null && b.isFile()) {
                    b.delete();
                    ModFiles.pruneEmpty(b.getParentFile(), GameFolder.resolve(game, ORIGINALS));
                }
            }
    }

    private static File stagingDir(File game, String tx) {
        return new File(GameFolder.resolve(game, STAGING), tx);
    }

    /** the staging folder holds only flat files the installer named: removed file by file, then the folder */
    private static void dropStaging(File dir) {
        File[] left = dir.listFiles();
        if (left != null)
            for (File f : left)
                if (f.isFile())
                    f.delete();
        dir.delete();
    }

    /**
     * Undoes the moved steps of a transaction: a destination still holding exactly what was installed is
     * removed, and the file it replaced comes back. A destination changed since is left alone.
     */
    private static void rollBack(File game, List<Step> steps, List<String> lines) {
        for (int i = steps.size() - 1; i >= 0; i--) {
            Step s = steps.get(i);
            File dest = ModInstallPlanner.inside(game, s.dest);
            if (dest == null)
                continue;
            if (dest.isFile() && s.sha.equals(ModFiles.sha256(dest)))
                dest.delete();
            if (!s.backup.isEmpty() && !dest.exists()) {
                File backup = ModInstallPlanner.inside(game, ORIGINALS + "/" + s.backup);
                if (backup != null && backup.isFile() && ModFiles.move(backup, dest, null)) {
                    lines.add("dikembalikan: " + s.dest);
                    ModFiles.pruneEmpty(backup.getParentFile(), GameFolder.resolve(game, ORIGINALS));
                }
            }
            if (!dest.exists())
                ModFiles.pruneEmpty(dest.getParentFile(), topOf(game, s.dest));
        }
    }

    /** a transaction left behind (the launcher was killed mid-way) is undone; leftover staging removed */
    static List<String> recover(File game) {
        List<String> lines = new ArrayList<String>();
        File journals = GameFolder.resolve(game, JOURNALS);
        File[] list = journals.listFiles();
        if (list != null)
            for (File j : list) {
                String n = j.getName();
                if (!j.isFile() || !n.endsWith(".journal"))
                    continue;
                String tx = n.substring(0, n.length() - ".journal".length());
                String text = AtomicText.read(j);
                List<Step> steps = parseJournal(text);
                if (steps == null) {
                    lines.add("jurnal instalasi rusak dibiarkan: " + n);
                    continue;
                }
                if (committed(game, journalMod(text), steps)) {
                    dropOwnBackups(game, steps);
                    lines.add("instalasi yang hampir selesai dirampungkan (" + tx + ")");
                } else {
                    rollBack(game, steps, lines);
                    lines.add("instalasi yang terputus dibatalkan (" + tx + ")");
                }
                j.delete();
                AtomicText.backupOf(j).delete();
                dropStaging(stagingDir(game, tx));
            }
        File staging = GameFolder.resolve(game, STAGING);
        File[] leftovers = staging.listFiles();
        if (leftovers != null)
            for (File d : leftovers)
                if (d.isDirectory() && !new File(journals, d.getName() + ".journal").exists())
                    dropStaging(d);
        return lines;
    }

    private static Set<String> claimedByOthers(List<ModManifest> all, String id) {
        Set<String> out = new HashSet<String>();
        for (ModManifest m : all)
            if (!m.id.equals(id))
                for (ModManifest.FileRec f : m.files)
                    out.add(ModInstallPlanner.lower(f.path));
        return out;
    }

    /**
     * Installs plan (from ModInstallPlanner.plan for this archive and game). overwrite must be true when the plan
     * replaces files (the player confirmed it); abi64 is the game's ABI, for the first plugins.conf.
     */
    static Outcome install(File game, File archiveFile, ModArchive archive, ModInstallPlanner.Plan plan,
            boolean overwrite, boolean abi64, String installationId, long now) {
        Outcome out = new Outcome();
        out.lines.addAll(recover(game));
        if (plan.blocked != null)
            return out.fail(plan.blocked);
        if (plan.count(ModInstallPlanner.Action.OVERWRITE) > 0 && !overwrite)
            return out.fail("perlu persetujuan untuk menimpa file");
        List<ModInstallPlanner.Item> items = new ArrayList<ModInstallPlanner.Item>();
        for (ModInstallPlanner.Item it : plan.items)
            if (it.installs())
                items.add(it);
        // 1. extract into staging, in one pass, every limit enforced while decoding
        String tx = newTx(now);
        File staging = stagingDir(game, tx);
        if (!staging.mkdirs())
            return out.fail("folder sementara tidak bisa dibuat");
        int[] indexes = new int[items.size()];
        File[] staged = new File[items.size()];
        long maxEntry = 0, total = 0;
        boolean allKnown = true;
        for (int i = 0; i < items.size(); i++) {
            ModInstallPlanner.Item it = items.get(i);
            indexes[i] = it.entry.index;
            staged[i] = new File(staging, Integer.toString(i));
            if (it.entry.size < 0)
                allKnown = false;
            maxEntry = Math.max(maxEntry, it.entry.size);
            total += Math.max(0, it.entry.size);
        }
        String error = archive.extract(archiveFile, indexes, staged,
                allKnown ? Math.max(1, maxEntry) : ModInstallPlanner.MAX_ENTRY,
                allKnown ? Math.max(1, total) : ModInstallPlanner.MAX_TOTAL);
        if (error != null) {
            dropStaging(staging);
            return out.fail(ModArchive.explain(error));
        }
        // 2. check what came out
        List<Step> steps = new ArrayList<Step>();
        for (int i = 0; i < items.size(); i++) {
            ModInstallPlanner.Item it = items.get(i);
            String sha = ModFiles.sha256(staged[i]);
            long size = staged[i].length();
            if (sha == null || (it.entry.size >= 0 && size != it.entry.size)) {
                dropStaging(staging);
                return out.fail("hasil ekstraksi tidak sesuai: " + it.source);
            }
            String backup = it.action == ModInstallPlanner.Action.INSTALL ? "" : tx + "/" + it.dest;
            steps.add(new Step(it.dest, sha, size, staged[i].getName(), backup,
                    it.action == ModInstallPlanner.Action.OVERWRITE));
        }
        // 3. scripts and plugins wait for approval: plugins.conf must exist before they arrive
        if (plan.executables() > 0) {
            PluginPolicyFile policy = PluginPolicyFile.read(game);
            if (!policy.present && !PluginScanner.firstPolicy(PluginScanner.scan(game, abi64, true)).write(game)) {
                dropStaging(staging);
                return out.fail("daftar izin plugin (.gtaind/plugins.conf) tidak bisa ditulis");
            }
            if (policy.present && !policy.valid)
                out.lines.add("plugins.conf rusak: tidak ada plugin/skrip yang jalan sampai diperbaiki");
        }
        // 4. the journal, then the moves
        File journal = new File(GameFolder.resolve(game, JOURNALS), tx + ".journal");
        if (!AtomicText.write(journal, journalText(tx, plan.modId, steps))) {
            dropStaging(staging);
            return out.fail("jurnal instalasi tidak bisa ditulis");
        }
        List<Step> done = new ArrayList<Step>();
        String failure = null;
        for (Step s : steps) {
            File dest = ModInstallPlanner.inside(game, s.dest);
            if (dest == null) {
                failure = "tujuan di luar folder game: " + s.dest;
                break;
            }
            File parent = dest.getParentFile();
            if (!parent.isDirectory() && !parent.mkdirs()) {
                failure = "folder tidak bisa dibuat: " + s.dest;
                break;
            }
            done.add(s);
            if (!s.backup.isEmpty() && dest.exists()) {
                File backup = ModInstallPlanner.inside(game, ORIGINALS + "/" + s.backup);
                if (backup == null || (!backup.getParentFile().isDirectory() && !backup.getParentFile().mkdirs())
                        || !ModFiles.move(dest, backup, null)) {
                    failure = "file lama tidak bisa dicadangkan: " + s.dest;
                    break;
                }
            }
            if (!ModFiles.move(new File(staging, s.staged), dest, s.sha)) {
                failure = "file tidak bisa dipindahkan: " + s.dest;
                break;
            }
        }
        // 5. the manifest (an update keeps the first install's backups of the game's files)
        List<ModManifest> all = ModManifest.readAll(game, null);
        ModManifest previous = null;
        for (ModManifest m : all)
            if (m.id.equals(plan.modId))
                previous = m;
        ModManifest m = new ModManifest();
        if (failure == null) {
            m.id = plan.modId;
            m.name = plan.modName;
            m.source = archiveFile.getName();
            m.installationId = installationId == null ? "" : installationId;
            m.installedAt = now;
            Set<String> newPaths = new HashSet<String>();
            for (Step s : steps) {
                m.files.add(new ModManifest.FileRec(s.dest, s.sha, s.size));
                newPaths.add(ModInstallPlanner.lower(s.dest));
                if (s.original && !s.backup.isEmpty()) {
                    File b = ModInstallPlanner.inside(game, ORIGINALS + "/" + s.backup);
                    String bsha = ModFiles.sha256(b);
                    if (bsha != null)
                        m.backups.add(new ModManifest.Backup(s.dest, s.backup, bsha));
                }
            }
            if (previous != null)
                for (ModManifest.Backup b : previous.backups)
                    if (newPaths.contains(ModInstallPlanner.lower(b.path)))
                        m.backups.add(b);
            if (!m.write(game))
                failure = "manifest mod tidak bisa ditulis";
        }
        if (failure != null) {
            rollBack(game, done, out.lines);
            journal.delete();
            AtomicText.backupOf(journal).delete();
            dropStaging(staging);
            return out.fail(failure);
        }
        // 6. committed: this mod's own previous copies go; files only the old version had are removed safely
        dropOwnBackups(game, steps);
        journal.delete();
        AtomicText.backupOf(journal).delete();
        dropStaging(staging);
        if (previous != null) {
            ModManifest old = new ModManifest();
            old.id = previous.id;
            Set<String> keep = new HashSet<String>();
            for (ModManifest.FileRec f : m.files)
                keep.add(ModInstallPlanner.lower(f.path));
            for (ModManifest.FileRec f : previous.files)
                if (!keep.contains(ModInstallPlanner.lower(f.path)))
                    old.files.add(f);
            for (ModManifest.Backup b : previous.backups)
                if (!keep.contains(ModInstallPlanner.lower(b.path)))
                    old.backups.add(b);
            List<ModManifest> others = new ArrayList<ModManifest>(all);
            others.remove(previous);
            others.add(m);
            removeFiles(game, old, claimedByOthers(others, old.id), out.lines);
        }
        out.ok = true;
        out.lines.add((previous != null ? "diperbarui: " : "terpasang: ") + plan.modName + " (" + steps.size()
                + " file)");
        history(game, now, previous != null ? "update" : "install", m.id, steps.size());
        return out;
    }

    /** the safe-removal rules for a manifest's files and backups */
    private static void removeFiles(File game, ModManifest m, Set<String> others, List<String> lines) {
        for (ModManifest.FileRec f : m.files) {
            File dest = ModInstallPlanner.inside(game, f.path);
            if (others.contains(ModInstallPlanner.lower(f.path)))
                lines.add("dipertahankan (dipakai mod lain): " + f.path);
            else if (dest == null)
                lines.add("dilewati (di luar folder game): " + f.path);
            else if (!dest.exists())
                lines.add("sudah tidak ada: " + f.path);
            else if (!f.sha.equals(ModFiles.sha256(dest)))
                lines.add("dipertahankan (sudah diubah): " + f.path);
            else if (dest.delete()) {
                lines.add("dihapus: " + f.path);
                ModFiles.pruneEmpty(dest.getParentFile(), topOf(game, f.path));
            } else
                lines.add("tidak bisa dihapus: " + f.path);
        }
        File originals = GameFolder.resolve(game, ORIGINALS);
        for (ModManifest.Backup b : m.backups) {
            File dest = ModInstallPlanner.inside(game, b.path);
            File backup = ModInstallPlanner.inside(game, ORIGINALS + "/" + b.backup);
            if (dest == null || backup == null || !backup.isFile())
                lines.add("cadangan tidak ditemukan: " + b.path);
            else if (dest.exists())
                lines.add("cadangan disimpan (file tujuan masih ada): " + b.path + " -> " + ORIGINALS + "/" + b.backup);
            else if (!b.sha.equals(ModFiles.sha256(backup)))
                lines.add("cadangan berubah, tidak dikembalikan: " + b.path);
            else if ((dest.getParentFile().isDirectory() || dest.getParentFile().mkdirs())
                    && ModFiles.move(backup, dest, b.sha)) {
                lines.add("file asli dikembalikan: " + b.path);
                ModFiles.pruneEmpty(backup.getParentFile(), originals);
            } else
                lines.add("file asli tidak bisa dikembalikan: " + b.path);
        }
    }

    /** removes an installed mod; its manifest goes only when every file it owned is accounted for */
    static Outcome uninstall(File game, String id, long now) {
        Outcome out = new Outcome();
        out.lines.addAll(recover(game));
        List<String> problems = new ArrayList<String>();
        List<ModManifest> all = ModManifest.readAll(game, problems);
        ModManifest target = null;
        for (ModManifest m : all)
            if (m.id.equals(id))
                target = m;
        if (target == null)
            return out.fail("mod tidak ditemukan atau manifest-nya tidak terbaca (tidak ada file yang dihapus)");
        for (String p : problems)
            if (p.startsWith(target.name + ": "))
                out.lines.add(p + " (tidak disentuh)");
        removeFiles(game, target, claimedByOthers(all, id), out.lines);
        File f = ModManifest.fileOf(game, id);
        f.delete();
        AtomicText.backupOf(f).delete();
        out.ok = true;
        history(game, now, "uninstall", id, target.files.size());
        return out;
    }

    private static void history(File game, long now, String action, String id, int files) {
        File log = GameFolder.resolve(game, HISTORY);
        String old = AtomicText.read(log);
        String text = old == null ? "" : old;
        if (text.length() > 256 * 1024)
            text = text.substring(text.indexOf('\n', text.length() - 128 * 1024) + 1);
        AtomicText.write(log, text + now + "\t" + action + "\t" + id + "\t" + files + "\n");
    }

    /** the history, newest first, as lines "time action id files" */
    static List<String> history(File game, int max) {
        List<String> out = new ArrayList<String>();
        String text = AtomicText.read(GameFolder.resolve(game, HISTORY));
        if (text == null)
            return out;
        String[] lines = text.split("\n");
        for (int i = lines.length - 1; i >= 0 && out.size() < max; i--)
            if (!lines[i].isEmpty())
                out.add(lines[i]);
        return out;
    }

    /** id -> manifest, for the installed list */
    static Map<String, ModManifest> byId(List<ModManifest> all) {
        Map<String, ModManifest> out = new HashMap<String, ModManifest>();
        for (ModManifest m : all)
            out.put(m.id, m);
        return out;
    }
}
