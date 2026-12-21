package mu.alma.gtasa.port;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.regex.Pattern;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import java.util.zip.ZipOutputStream;

/**
 * v1.1.0 (55) P08: the player's data of one installation, backed up, checked and put back without ever losing the
 * copy in use. Categories are fixed lists of paths under the game folder (nothing else can be backed up, imported or
 * restored); a backup is a folder .gtaind/backups/&lt;installationId&gt;/&lt;category&gt;/&lt;stamp&gt;-&lt;kind&gt;/
 * holding files/&lt;path&gt; and manifest.json (path, SHA-256, size), written last: a folder without a valid manifest is
 * an unfinished backup, shown and never restored. Restore checks the backup, backs up what it will replace, writes
 * each file beside its target, checks it and renames it over; any failure puts every replaced file back. Pure
 * java.io/java.util.zip (minSdk 24): host-tested.
 */
final class SaveManager {
    static final int SCHEMA = 1;
    static final String ROOT = ".gtaind/backups";
    static final long SAVE_SIZE = 0x31800;  // GenericGameStorage SAVE_FILE_SIZE: PC pads every save to it
    static final long MAX_FILE = 8L << 20;
    static final int MAX_FILES = 400;
    static final long MAX_IMPORT_TOTAL = 64L << 20;
    static final int DEFAULT_KEEP = 5;

    enum Category {
        SAVES("saves", "Save game"),
        DYOM("dyom", "Misi DYOM"),
        HUD("hud", "Tata letak HUD"),
        PROFILES("profiles", "Profil mod (modloader.ini)"),
        LUA("lua", "Konfigurasi MoonLoader"),
        SETTINGS("settings", "Pengaturan game (gta_sa.set)");

        final String id, label;

        Category(String id, String label) {
            this.id = id;
            this.label = label;
        }

        static Category byId(String id) {
            for (Category c : values())
                if (c.id.equals(id))
                    return c;
            return null;
        }
    }

    private static final Pattern SAVE = Pattern.compile("user/gtasasf[1-8]\\.b");
    private static final Pattern DYOM = Pattern.compile("user/dyom[0-9]{1,2}\\.dat");
    private static final Pattern LUA_INI = Pattern.compile("moonloader/[a-z0-9_.\\- ]{1,100}\\.ini");
    private static final Pattern LUA_CONFIG = Pattern.compile("moonloader/config(/[a-z0-9_.\\- ]{1,100}){1,4}");

    private SaveManager() {
    }

    static String lower(String s) {
        return s.toLowerCase(Locale.ROOT);
    }

    /** a path a category may hold: relative, '/' separated, no climbing, matched case-insensitively */
    static boolean allowed(Category c, String path) {
        if (path == null || path.isEmpty() || path.startsWith("/") || path.contains("\\") || path.contains("//"))
            return false;
        for (String part : path.split("/"))
            if (part.isEmpty() || part.equals(".") || part.equals("..") || part.startsWith("."))
                return false;
        String p = lower(path);
        switch (c) {
            case SAVES: return SAVE.matcher(p).matches();
            case DYOM: return DYOM.matcher(p).matches();
            case HUD: return p.equals("user/hud_layout.ini");
            case PROFILES: return p.equals("modloader/modloader.ini");
            case LUA: return LUA_INI.matcher(p).matches() || LUA_CONFIG.matcher(p).matches() && p.endsWith(".ini")
                    || LUA_CONFIG.matcher(p).matches() && p.endsWith(".json");
            default: return p.equals("user/gta_sa.set");
        }
    }

    /** the files of a category in the game folder now, as paths relative to it (their real case), sorted */
    static List<String> filesOf(File game, Category c) {
        List<String> out = new ArrayList<String>();
        switch (c) {
            case SAVES:
            case DYOM:
            case HUD:
            case SETTINGS:
                listInto(game, "user", c, out);
                break;
            case PROFILES:
                listInto(game, "modloader", c, out);
                break;
            default:
                listInto(game, "moonloader", c, out);
                File config = GameFolder.child(GameFolder.child(game, "moonloader"), "config");
                walk(config, GameFolder.child(game, "moonloader").getName() + "/" + config.getName(), 1, c, out);
        }
        Collections.sort(out, String.CASE_INSENSITIVE_ORDER);
        return out;
    }

    private static void listInto(File game, String folder, Category c, List<String> out) {
        File dir = GameFolder.child(game, folder);
        File[] kids = dir.listFiles();
        if (kids == null)
            return;
        for (File k : kids) {
            String rel = dir.getName() + "/" + k.getName();
            if (k.isFile() && !ModInstallPlanner.Links.is(k) && allowed(c, rel) && k.length() <= MAX_FILE
                    && out.size() < MAX_FILES)
                out.add(rel);
        }
    }

    private static void walk(File dir, String rel, int depth, Category c, List<String> out) {
        if (depth > 4 || ModInstallPlanner.Links.is(dir))
            return;
        File[] kids = dir.listFiles();
        if (kids == null)
            return;
        for (File k : kids) {
            String r = rel + "/" + k.getName();
            if (ModInstallPlanner.Links.is(k))
                continue;
            if (k.isDirectory())
                walk(k, r, depth + 1, c, out);
            else if (k.isFile() && allowed(c, r) && k.length() <= MAX_FILE && out.size() < MAX_FILES)
                out.add(r);
        }
    }

    // ---- a save slot --------------------------------------------------------------------------------------------

    /** What a GTASAsfN.b says of itself, by GenericGameStorage's rules (CheckDataNotCorrupt). */
    static final class SaveInfo {
        boolean sizeOk, tagOk, structureOk, checksumOk;
        long version;
        String mission = "";
        int year, month, day, hour, minute;

        boolean valid() {
            return sizeOk && tagOk && structureOk && checksumOk;
        }

        String line() {
            if (!sizeOk)
                return "ukuran bukan 202752 byte: bukan save SA PC";
            if (!tagOk)
                return "tidak diawali BLOCK: bukan save SA";
            if (!structureOk)
                return "struktur blok save tidak lengkap";
            if (!checksumOk)
                return "checksum salah: save rusak";
            String when = year > 0 ? String.format(Locale.ROOT, "%04d-%02d-%02d %02d:%02d", year, month, day, hour,
                    minute) : "";
            return (mission.isEmpty() ? "(tanpa nama misi)" : mission) + (when.isEmpty() ? "" : "  \u00b7  " + when);
        }
    }

    /**
     * The file's own checks: SAVE_FILE_SIZE, the "BLOCK" tag first, and its last 4 bytes (little-endian) the sum of
     * every byte before them. The simple variables follow the tag: version (u32), the mission name (100 bytes, a byte
     * a character) and a SYSTEMTIME at 0x11e of the structure (GenericGameStorage_overlap.cpp's static_asserts).
     */
    private static boolean blockAt(byte[] b, int off) {
        return b[off] == 'B' && b[off + 1] == 'L' && b[off + 2] == 'O'
                && b[off + 3] == 'C' && b[off + 4] == 'K';
    }

    static SaveInfo inspectSave(byte[] b) {
        SaveInfo s = new SaveInfo();
        s.sizeOk = b.length == SAVE_SIZE;
        s.tagOk = b.length >= 5 && blockAt(b, 0);
        // Match PcSaveStreamValidator: 28 PC blocks, with variable sizes after the first.
        final int scripts = 5 + 0x138;
        if (s.sizeOk && s.tagOk && blockAt(b, scripts)) {
            int blocks = 2;
            for (int off = scripts + 5; off <= b.length - 4 - 5 && blocks < 28; off++)
                if (blockAt(b, off))
                    blocks++;
            s.structureOk = blocks >= 28;
        }
        if (b.length >= 8) {
            long sum = 0;
            for (int i = 0; i < b.length - 4; i++)
                sum += b[i] & 0xff;
            long stored = (b[b.length - 4] & 0xffL) | (b[b.length - 3] & 0xffL) << 8 | (b[b.length - 2] & 0xffL) << 16
                    | (b[b.length - 1] & 0xffL) << 24;
            s.checksumOk = (sum & 0xffffffffL) == stored;
        }
        if (s.sizeOk && s.tagOk) {
            s.version = u32(b, 5);
            StringBuilder name = new StringBuilder();
            for (int i = 9; i < 9 + 100 && b[i] != 0; i++) {
                char ch = (char) (b[i] & 0xff);
                name.append(ch >= 0x20 && ch != 0x7f ? ch : '?');
            }
            s.mission = name.toString().trim();
            int t = 5 + 0x11e;
            int year = u16(b, t), month = u16(b, t + 2), day = u16(b, t + 6), hour = u16(b, t + 8),
                    minute = u16(b, t + 10);
            if (year >= 1990 && year <= 2200 && month >= 1 && month <= 12 && day >= 1 && day <= 31 && hour < 24
                    && minute < 60) {
                s.year = year;
                s.month = month;
                s.day = day;
                s.hour = hour;
                s.minute = minute;
            }
        }
        return s;
    }

    private static long u32(byte[] b, int at) {
        return (b[at] & 0xffL) | (b[at + 1] & 0xffL) << 8 | (b[at + 2] & 0xffL) << 16 | (b[at + 3] & 0xffL) << 24;
    }

    private static int u16(byte[] b, int at) {
        return (b[at] & 0xff) | (b[at + 1] & 0xff) << 8;
    }

    static SaveInfo inspectSave(File f) {
        if (f.length() > MAX_FILE) {
            SaveInfo s = new SaveInfo();
            return s;
        }
        byte[] b = readAll(f, MAX_FILE);
        return b == null ? new SaveInfo() : inspectSave(b);
    }

    // ---- backups --------------------------------------------------------------------------------------------------

    static final class FileRec {
        final String path, sha;
        final long size;

        FileRec(String path, String sha, long size) {
            this.path = path;
            this.sha = sha;
            this.size = size;
        }
    }

    /** One backup: its folder and what its manifest says (null fields when it has none). */
    static final class Backup {
        final File dir;
        String installationId = "", fromInstallation = "", kind = "", error;
        Category category;
        long createdAt;
        final List<FileRec> files = new ArrayList<FileRec>();

        Backup(File dir) {
            this.dir = dir;
        }

        boolean usable() {
            return error == null;
        }

        long bytes() {
            long n = 0;
            for (FileRec f : files)
                n += f.size;
            return n;
        }
    }

    static File installationDir(File game, String installationId) {
        return new File(new File(game, ROOT), safeId(installationId));
    }

    /** an installation id as a folder name: what the registry gives ([0-9a-f-]), "unknown" otherwise */
    static String safeId(String id) {
        if (id == null || id.isEmpty() || id.length() > 64)
            return "unknown";
        for (int i = 0; i < id.length(); i++) {
            char c = id.charAt(i);
            if (!(c >= 'a' && c <= 'z' || c >= '0' && c <= '9' || c == '-'))
                return "unknown";
        }
        return id;
    }

    static String manifestJson(Backup b) {
        StringBuilder out = new StringBuilder();
        out.append("{\"schema\": ").append(SCHEMA).append(", \"installationId\": ").append(MiniJson.quote(b.installationId))
                .append(", \"fromInstallation\": ").append(MiniJson.quote(b.fromInstallation))
                .append(", \"category\": ").append(MiniJson.quote(b.category.id))
                .append(", \"kind\": ").append(MiniJson.quote(b.kind))
                .append(", \"createdAt\": ").append(b.createdAt).append(", \"files\": [");
        for (int i = 0; i < b.files.size(); i++) {
            FileRec f = b.files.get(i);
            out.append(i == 0 ? "\n  " : ",\n  ").append("{\"path\": ").append(MiniJson.quote(f.path))
                    .append(", \"sha256\": ").append(MiniJson.quote(f.sha)).append(", \"size\": ").append(f.size)
                    .append('}');
        }
        return out.append("\n]}\n").toString();
    }

    /** a manifest read as untrusted: schema, category, every path allowed for it, SHA-256 shaped, bounded */
    @SuppressWarnings("unchecked")
    static Backup parseManifest(File dir, String text) {
        Backup b = new Backup(dir);
        Object root;
        try {
            root = text == null ? null : MiniJson.parse(text);
        } catch (IllegalArgumentException | IndexOutOfBoundsException e) {
            root = null;
        }
        if (!(root instanceof Map)) {
            b.error = "manifest tidak ada atau rusak (cadangan belum selesai?)";
            return b;
        }
        Map<String, Object> m = (Map<String, Object>) root;
        if (MiniJson.num(m, "schema", -1) != SCHEMA) {
            b.error = "skema manifest tidak dikenal";
            return b;
        }
        b.category = Category.byId(MiniJson.str(m, "category", ""));
        b.installationId = MiniJson.str(m, "installationId", "");
        b.fromInstallation = MiniJson.str(m, "fromInstallation", "");
        b.kind = MiniJson.str(m, "kind", "");
        b.createdAt = (long) MiniJson.num(m, "createdAt", 0);
        if (b.category == null) {
            b.error = "kategori tidak dikenal";
            return b;
        }
        Object list = m.get("files");
        if (!(list instanceof List) || ((List<Object>) list).size() > MAX_FILES) {
            b.error = "daftar file manifest tidak valid";
            return b;
        }
        List<String> seen = new ArrayList<String>();
        for (Object o : (List<Object>) list) {
            if (!(o instanceof Map)) {
                b.error = "entri manifest tidak valid";
                return b;
            }
            Map<String, Object> f = (Map<String, Object>) o;
            String path = MiniJson.str(f, "path", ""), sha = MiniJson.str(f, "sha256", "");
            long size = (long) MiniJson.num(f, "size", -1);
            if (!allowed(b.category, path) || !sha.matches("[0-9a-f]{64}") || size < 0 || size > MAX_FILE
                    || seen.contains(lower(path))) {
                b.error = "entri manifest ditolak: " + path;
                return b;
            }
            seen.add(lower(path));
            b.files.add(new FileRec(path, sha, size));
        }
        return b;
    }

    static Backup read(File dir) {
        File manifest = new File(dir, "manifest.json");
        byte[] bytes = manifest.isFile() && manifest.length() <= (1 << 20) ? readAll(manifest, 1 << 20) : null;
        return parseManifest(dir, bytes == null ? null : new String(bytes, StandardCharsets.UTF_8));
    }

    /** the backups of one installation (or every one's, installationId null), newest first */
    static List<Backup> list(File game, String installationId) {
        List<Backup> out = new ArrayList<Backup>();
        File root = new File(game, ROOT);
        File[] installs = installationId == null ? root.listFiles()
                : new File[]{installationDir(game, installationId)};
        if (installs == null)
            return out;
        for (File inst : installs) {
            if (inst == null || !inst.isDirectory() || ModInstallPlanner.Links.is(inst))
                continue;
            File[] cats = inst.listFiles();
            if (cats == null)
                continue;
            for (File cat : cats) {
                if (!cat.isDirectory() || Category.byId(cat.getName()) == null || ModInstallPlanner.Links.is(cat))
                    continue;
                File[] backups = cat.listFiles();
                if (backups == null)
                    continue;
                for (File d : backups)
                    if (d.isDirectory() && !ModInstallPlanner.Links.is(d) && !d.getName().endsWith(".partial"))
                        out.add(read(d));
            }
        }
        Collections.sort(out, new Comparator<Backup>() {
            @Override
            public int compare(Backup a, Backup b) {
                if (a.createdAt != b.createdAt)
                    return a.createdAt > b.createdAt ? -1 : 1;
                return b.dir.getName().compareTo(a.dir.getName());
            }
        });
        return out;
    }

    /** The result of a backup, a restore or an import: what was made, or why not. */
    static final class Result {
        final Backup backup;
        final String error;
        final List<String> lines = new ArrayList<String>();

        Result(Backup backup, String error) {
            this.backup = backup;
            this.error = error;
        }
    }

    /**
     * A backup of the category's files now. Built in a ".partial" folder, each copy checked against the file's hash,
     * the manifest written, then renamed into place. Nothing to back up: null backup, no error. Unchanged since the
     * newest backup of the same category and skipUnchanged: null backup, no error.
     */
    static Result backup(File game, String installationId, Category c, String kind, boolean skipUnchanged, long now) {
        List<String> paths = filesOf(game, c);
        if (paths.isEmpty())
            return new Result(null, null);
        List<FileRec> recs = new ArrayList<FileRec>();
        for (String p : paths) {
            File f = new File(game, p);
            String sha = ModFiles.sha256(f);
            if (sha == null)
                return new Result(null, "file tidak terbaca: " + p);
            recs.add(new FileRec(p, sha, f.length()));
        }
        if (skipUnchanged) {
            for (Backup b : list(game, installationId))
                if (b.usable() && b.category == c) {
                    if (sameFiles(b.files, recs))
                        return new Result(null, null);
                    break;
                }
        }
        File catDir = new File(installationDir(game, installationId), c.id);
        String name = now + "-" + kind;
        File done = new File(catDir, name);
        for (int i = 1; done.exists() && i < 100; i++)
            done = new File(catDir, name + "-" + i);
        File partial = new File(catDir, done.getName() + ".partial");
        if (!partial.mkdirs())
            return new Result(null, "folder cadangan tidak bisa dibuat");
        Backup b = new Backup(done);
        b.installationId = installationId == null ? "" : installationId;
        b.category = c;
        b.kind = kind;
        b.createdAt = now;
        for (FileRec r : recs) {
            File to = new File(new File(partial, "files"), r.path);
            if (!copyChecked(new File(game, r.path), to, r.sha)) {
                deleteBackupTree(game, partial);
                return new Result(null, "salinan tidak cocok dengan aslinya: " + r.path);
            }
            b.files.add(r);
        }
        if (!writeBytes(new File(partial, "manifest.json"), manifestJson(b).getBytes(StandardCharsets.UTF_8))
                || !partial.renameTo(done)) {
            deleteBackupTree(game, partial);
            return new Result(null, "manifest cadangan gagal ditulis");
        }
        Result r = new Result(b, null);
        r.lines.add(c.label + ": " + recs.size() + " file dicadangkan");
        return r;
    }

    private static boolean sameFiles(List<FileRec> a, List<FileRec> b) {
        if (a.size() != b.size())
            return false;
        for (FileRec x : a) {
            boolean found = false;
            for (FileRec y : b)
                found |= lower(x.path).equals(lower(y.path)) && x.sha.equals(y.sha);
            if (!found)
                return false;
        }
        return true;
    }

    /** every file of the backup is there and has its manifest's hash */
    static String verify(Backup b) {
        if (!b.usable())
            return b.error;
        return verifyFiles(b, b.files);
    }

    private static String verifyFiles(Backup b, List<FileRec> files) {
        for (FileRec f : files) {
            String bad = verifyCopy(b, f);
            if (bad != null)
                return bad;
        }
        return null;
    }

    private static String verifyCopy(Backup b, FileRec f) {
        File copy = new File(new File(b.dir, "files"), f.path);
        if (!copy.isFile() || ModInstallPlanner.Links.is(copy))
            return "file hilang dari cadangan: " + f.path;
        if (copy.length() != f.size || !f.sha.equals(ModFiles.sha256(copy)))
            return "file cadangan berubah atau rusak: " + f.path;
        if (b.category == Category.SAVES) {
            SaveInfo info = inspectSave(copy);
            if (!info.valid())
                return "save di cadangan rusak: " + f.path + " (" + info.line() + ")";
        }
        return null;
    }

    /**
     * The backup's files over the game's (only paths: one file, or all when null). Refused while foreign and not
     * allowed (another installation's). The files it replaces are backed up first ("pre-restore"); each file is
     * written beside its target, checked, then renamed over it; a failure puts back every file already replaced.
     * Files the backup does not hold are left as they are.
     */
    static Result restore(File game, Backup b, String installationId, boolean allowForeign, List<String> only,
                          long now) {
        if (!b.usable())
            return new Result(null, b.error);
        String origin = b.fromInstallation.isEmpty() ? b.installationId : b.fromInstallation;
        if (!origin.equals(installationId == null ? "" : installationId) && !allowForeign)
            return new Result(null, "cadangan ini dari instalasi lain: perlu persetujuan");
        List<FileRec> chosen = new ArrayList<FileRec>();
        for (FileRec f : b.files)
            if (only == null || only.contains(f.path))
                chosen.add(f);
        if (chosen.isEmpty())
            return new Result(null, "tidak ada file yang dipilih");
        if (only != null && chosen.size() != only.size())
            return new Result(null, "pilihan tidak sesuai manifest cadangan");
        String bad = verifyFiles(b, chosen);
        if (bad != null)
            return new Result(null, bad);
        Result pre = backup(game, installationId, b.category, "pre-restore", false, now);
        if (pre.error != null)
            return new Result(null, "cadangan file saat ini gagal, pemulihan dibatalkan: " + pre.error);
        List<File[]> replaced = new ArrayList<File[]>();  // {target, old copy or null}
        String failed = null;
        boolean rollbackOk = true;
        for (FileRec f : chosen) {
            File target = existingCase(game, f.path);
            if (ModInstallPlanner.inside(game, f.path) == null) {
                failed = "tujuan di luar folder game: " + f.path;
                break;
            }
            File temporary = new File(target.getParentFile(), target.getName() + ".gtaind-new");
            File old = new File(target.getParentFile(), target.getName() + ".gtaind-old");
            if (!copyChecked(new File(new File(b.dir, "files"), f.path), temporary, f.sha)) {
                temporary.delete();
                failed = "salinan pemulihan tidak cocok: " + f.path;
                break;
            }
            boolean had = target.isFile();
            if (had && (old.exists() && !old.delete() || !target.renameTo(old))) {
                temporary.delete();
                failed = "file lama tidak bisa disingkirkan: " + f.path;
                break;
            }
            if (!temporary.renameTo(target)) {
                temporary.delete();
                if (had && !old.renameTo(target))
                    rollbackOk = false;
                failed = "file baru tidak bisa dipasang: " + f.path;
                break;
            }
            replaced.add(new File[]{target, had ? old : null});
        }
        if (failed != null) {
            // put back every file already replaced
            for (int i = replaced.size() - 1; i >= 0; i--) {
                File target = replaced.get(i)[0], old = replaced.get(i)[1];
                if (!target.delete() || (old != null && !old.renameTo(target)))
                    rollbackOk = false;
            }
            Result r = new Result(pre.backup, rollbackOk ? failed : failed
                    + ". Pemulihan balik gagal. Periksa cadangan pre-restore dan file .gtaind-old.");
            if (rollbackOk)
                r.lines.add("dibatalkan, file semula dikembalikan");
            return r;
        }
        for (File[] x : replaced)
            if (x[1] != null)
                x[1].delete();
        Result r = new Result(pre.backup, null);
        r.lines.add(chosen.size() + " file dipulihkan dari " + b.category.label);
        if (pre.backup != null)
            r.lines.add("file sebelumnya dicadangkan (pre-restore)");
        return r;
    }

    /** the path's file in the case it already has on disk (a case-sensitive volume), else as written */
    private static File existingCase(File game, String path) {
        File cur = game;
        String[] parts = path.split("/");
        for (int i = 0; i < parts.length; i++) {
            File next = GameFolder.child(cur, parts[i]);
            cur = next;
        }
        return cur;
    }

    /** Keep the newest generations plus the last verified copy of each otherwise uncovered slot. */
    static int prune(File game, String installationId, Category c, int keep) {
        List<Backup> rolling = new ArrayList<Backup>();
        for (Backup b : list(game, installationId))
            if (b.usable() && b.category == c && (b.kind.equals("auto") || b.kind.equals("pre-restore")))
                rolling.add(b);
        if (rolling.size() <= keep)
            return 0;
        List<String> covered = new ArrayList<String>();
        int removed = 0;
        for (int i = 0; i < rolling.size(); ++i) {
            Backup b = rolling.get(i);
            boolean protect = i < keep;
            if (c == Category.SAVES) {
                for (FileRec f : b.files) {
                    String slot = lower(f.path);
                    if (!covered.contains(slot) && verifyCopy(b, f) == null) {
                        covered.add(slot);
                        protect = true;
                    }
                }
            }
            if (!protect && deleteBackup(game, b) == null)
                removed++;
        }
        return removed;
    }

    /** a backup folder removed: only inside .gtaind/backups, file by file as the manifest and the folder list it */
    static String deleteBackup(File game, Backup b) {
        return deleteBackupTree(game, b.dir) ? null : "cadangan tidak bisa dihapus";
    }

    private static boolean deleteBackupTree(File game, File dir) {
        try {
            String root = new File(game, ROOT).getCanonicalPath() + File.separator;
            if (!dir.getCanonicalPath().startsWith(root) || ModInstallPlanner.Links.is(dir))
                return false;
        } catch (IOException e) {
            return false;
        }
        return removeTree(dir, 0);
    }

    private static boolean removeTree(File f, int depth) {
        if (depth > 8)
            return false;
        if (f.isDirectory() && !ModInstallPlanner.Links.is(f)) {
            File[] kids = f.listFiles();
            if (kids != null)
                for (File k : kids)
                    if (!removeTree(k, depth + 1))
                        return false;
        }
        return f.delete() || !f.exists();
    }

    // ---- automatic backups ------------------------------------------------------------------------------------------

    static final String AUTO_OFF = "off", AUTO_LAUNCH = "launch", AUTO_DAILY = "daily";
    static final long DAY_MS = 24L * 60 * 60 * 1000;
    static final int[] KEEP_CHOICES = {3, 5, 10};

    /** the setting as stored: one of the three, a missing or unknown value as AUTO_LAUNCH */
    static String autoMode(String stored) {
        return AUTO_OFF.equals(stored) || AUTO_DAILY.equals(stored) ? stored : AUTO_LAUNCH;
    }

    static int keep(int stored) {
        for (int k : KEEP_CHOICES)
            if (k == stored)
                return k;
        return DEFAULT_KEEP;
    }

    /** an automatic backup is due: never when off, every launch, or once a day (a clock set back: due) */
    static boolean autoDue(String mode, long lastAuto, long now) {
        switch (autoMode(mode)) {
            case AUTO_OFF: return false;
            case AUTO_DAILY: return lastAuto <= 0 || now < lastAuto || now - lastAuto >= DAY_MS;
            default: return true;
        }
    }

    /** when the installation's newest automatic backup was made (0: none) */
    static long lastAuto(File game, String installationId) {
        for (Backup b : list(game, installationId))
            if (b.usable() && b.kind.equals("auto"))
                return b.createdAt;
        return 0;
    }

    /**
     * The automatic backup of every category, when due: unchanged categories skipped, then each category's
     * automatic backups past keep removed. Its lines (errors included); empty when nothing was due or changed.
     */
    static List<String> autoBackup(File game, String installationId, String mode, int keep, long now) {
        List<String> lines = new ArrayList<String>();
        if (!autoDue(mode, lastAuto(game, installationId), now))
            return lines;
        for (Category c : Category.values()) {
            Result r = backup(game, installationId, c, "auto", true, now);
            if (r.error != null)
                lines.add(c.label + ": " + r.error);
            else {
                lines.addAll(r.lines);
                if (r.backup != null && c == Category.SAVES) {
                    String issue = verify(r.backup);
                    if (issue != null)
                        lines.add(issue + ". Pulihkan hanya slot yang sehat.");
                }
                prune(game, installationId, c, keep(keep));
            }
        }
        return lines;
    }

    // ---- export / import -------------------------------------------------------------------------------------------

    /** the backup as a ZIP: manifest.json, then files/&lt;path&gt; */
    static String export(Backup b, OutputStream out) {
        String bad = verify(b);
        if (bad != null)
            return bad;
        try {
            ZipOutputStream zip = new ZipOutputStream(out);
            zip.putNextEntry(new ZipEntry("manifest.json"));
            zip.write(manifestJson(b).getBytes(StandardCharsets.UTF_8));
            zip.closeEntry();
            for (FileRec f : b.files) {
                zip.putNextEntry(new ZipEntry("files/" + f.path));
                byte[] data = readAll(new File(new File(b.dir, "files"), f.path), MAX_FILE);
                if (data == null)
                    return "file cadangan tidak terbaca: " + f.path;
                zip.write(data);
                zip.closeEntry();
            }
            zip.finish();
            zip.flush();
            return null;
        } catch (IOException e) {
            return "ekspor gagal";
        }
    }

    /**
     * A ZIP made by export, read as untrusted: the manifest first and valid, then only its files (each once, within
     * size, its hash matching), bounded in count and bytes. Stored as a backup of this installation, kind "import",
     * that remembers the installation it came from (restoring it then asks first).
     */
    static Result importZip(File game, String installationId, InputStream in, long now) {
        Backup manifest = null;
        List<String> got = new ArrayList<String>();
        File catDir = null, partial = null;
        long total = 0;
        try {
            ZipInputStream zip = new ZipInputStream(in);
            ZipEntry e;
            int entries = 0;
            while ((e = zip.getNextEntry()) != null) {
                if (++entries > MAX_FILES + 1)
                    return fail(game, partial, "arsip terlalu banyak file");
                String name = e.getName();
                if (manifest == null) {
                    if (!name.equals("manifest.json"))
                        return fail(game, partial, "bukan cadangan GTA IND: manifest.json bukan yang pertama");
                    byte[] text = readEntry(zip, 1 << 20);
                    manifest = text == null ? null : parseManifest(null,
                            new String(text, StandardCharsets.UTF_8));
                    if (manifest == null || !manifest.usable())
                        return fail(game, partial, manifest == null ? "manifest terlalu besar" : manifest.error);
                    catDir = new File(installationDir(game, installationId), manifest.category.id);
                    partial = new File(catDir, now + "-import.partial");
                    if (partial.exists() || !partial.mkdirs())
                        return fail(game, null, "folder cadangan tidak bisa dibuat");
                    continue;
                }
                if (e.isDirectory())
                    continue;
                if (!name.startsWith("files/"))
                    return fail(game, partial, "isi arsip tidak dikenal: " + name);
                String path = name.substring(6);
                FileRec rec = null;
                for (FileRec f : manifest.files)
                    if (f.path.equals(path))
                        rec = f;
                if (rec == null || got.contains(path))
                    return fail(game, partial, "file tidak ada di manifest atau ganda: " + path);
                byte[] data = readEntry(zip, MAX_FILE);
                if (data == null || data.length != rec.size)
                    return fail(game, partial, "ukuran file tidak cocok: " + path);
                total += data.length;
                if (total > MAX_IMPORT_TOTAL)
                    return fail(game, partial, "arsip terlalu besar");
                if (!rec.sha.equals(sha256(data)))
                    return fail(game, partial, "hash file tidak cocok: " + path);
                if (!writeBytes(new File(new File(partial, "files"), path), data))
                    return fail(game, partial, "file tidak bisa ditulis: " + path);
                got.add(path);
            }
        } catch (IOException | RuntimeException ex) {
            return fail(game, partial, "arsip rusak");
        }
        if (manifest == null)
            return fail(game, partial, "arsip kosong");
        if (got.size() != manifest.files.size())
            return fail(game, partial, "arsip tidak lengkap");
        Backup b = new Backup(new File(catDir, now + "-import"));
        b.installationId = installationId == null ? "" : installationId;
        b.fromInstallation = manifest.fromInstallation.isEmpty() ? manifest.installationId : manifest.fromInstallation;
        b.category = manifest.category;
        b.kind = "import";
        b.createdAt = now;
        b.files.addAll(manifest.files);
        if (b.dir.exists() || !writeBytes(new File(partial, "manifest.json"),
                manifestJson(b).getBytes(StandardCharsets.UTF_8)) || !partial.renameTo(b.dir))
            return fail(game, partial, "manifest cadangan gagal ditulis");
        Result r = new Result(b, null);
        r.lines.add(b.category.label + ": " + b.files.size() + " file diimpor"
                + (b.fromInstallation.equals(b.installationId) ? "" : " (dari instalasi lain)"));
        return r;
    }

    private static Result fail(File game, File partial, String why) {
        if (partial != null)
            deleteBackupTree(game, partial);
        return new Result(null, why);
    }

    private static byte[] readEntry(InputStream in, long max) throws IOException {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buffer = new byte[8192];
        int n;
        while ((n = in.read(buffer)) > 0) {
            out.write(buffer, 0, n);
            if (out.size() > max)
                return null;
        }
        return out.toByteArray();
    }

    // ---- files --------------------------------------------------------------------------------------------------------

    static byte[] readAll(File f, long max) {
        try (InputStream in = new FileInputStream(f)) {
            return readEntry(in, max);
        } catch (IOException | SecurityException e) {
            return null;
        }
    }

    static String sha256(byte[] data) {
        try {
            java.security.MessageDigest d = java.security.MessageDigest.getInstance("SHA-256");
            byte[] h = d.digest(data);
            StringBuilder s = new StringBuilder();
            for (byte x : h)
                s.append(String.format(Locale.ROOT, "%02x", x & 0xff));
            return s.toString();
        } catch (java.security.NoSuchAlgorithmException e) {
            return "";
        }
    }

    static boolean writeBytes(File f, byte[] bytes) {
        File parent = f.getParentFile();
        if (parent != null && !parent.isDirectory() && !parent.mkdirs())
            return false;
        try (FileOutputStream out = new FileOutputStream(f)) {
            out.write(bytes);
            out.flush();
            try {
                out.getFD().sync();
            } catch (IOException ignored) {
                // some storage has no sync
            }
            return true;
        } catch (IOException | SecurityException e) {
            return false;
        }
    }

    /**
     * a copy, then the copy read back and its hash compared with the expected one: a source that changed since it
     * was hashed and a write the storage got wrong both fail, and the copy is removed
     */
    static boolean copyChecked(File from, File to, String sha) {
        byte[] data = readAll(from, MAX_FILE);
        if (data == null || !writeBytes(to, data))
            return false;
        if (!sha.equals(ModFiles.sha256(to))) {
            to.delete();
            return false;
        }
        return true;
    }
}
