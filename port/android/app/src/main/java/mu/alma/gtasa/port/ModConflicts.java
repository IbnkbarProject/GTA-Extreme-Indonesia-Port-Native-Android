package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.Comparator;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;

/**
 * v1.1.0 (55) P07: what two mods of one profile fight over, by the engine's own rules (no execution, read only):
 * <ul>
 * <li>FILE: one game path (modloader.cpp GamePathOf) from two files: the later in load order replaces it;</li>
 * <li>MODEL: one streamed name (Packable: dff/txd/col/ifp/rrr, binary ipl) packed from two files: the later is
 * streamed, but the .img folder TXD and the models/txd TXD of one name, which modloader_policy.h settles;</li>
 * <li>SOUND: one bank sound (BankSoundPath) from two files;</li>
 * <li>MERGED: a data file the engine merges line by line (MergeableFile) from two packs: potential only;</li>
 * <li>IDE: one model ID declared by two packs' .ide files: potential (which IDE gta.dat loads is not followed);</li>
 * <li>CLEO: one script file name in two folders (cleo.cpp scans enabled packs, CLEO/ and cleo/): both start;</li>
 * <li>LUA: two MoonLoader scripts or lib modules whose names differ only by case.</li>
 * </ul>
 * CONFIRMED is what the engine will do for sure; POTENTIAL depends on what this scan does not follow.
 */
final class ModConflicts {
    enum Kind { FILE, MODEL, SOUND, MERGED, IDE, CLEO, LUA }

    static final int MAX_FILES = 50000;
    static final int MAX_DEPTH = 16;
    static final int MAX_IDE_BYTES = 1 << 20;

    static final class Source {
        final String pack, path;  // path: relative to the game folder, '/' separated

        Source(String pack, String path) {
            this.pack = pack;
            this.path = path;
        }
    }

    static final class Conflict {
        final Kind kind;
        final boolean confirmed;
        final String key;
        final List<Source> sources;
        final Source winner;  // null when no single file wins
        final String note;

        Conflict(Kind kind, boolean confirmed, String key, List<Source> sources, Source winner, String note) {
            this.kind = kind;
            this.confirmed = confirmed;
            this.key = key;
            this.sources = sources;
            this.winner = winner;
            this.note = note;
        }

        String line() {
            StringBuilder b = new StringBuilder(confirmed ? "PASTI  " : "MUNGKIN  ");
            b.append(kindName(kind)).append(' ').append(key).append(": ");
            for (int i = 0; i < sources.size(); i++) {
                if (i > 0)
                    b.append(", ");
                b.append(sources.get(i).pack);
            }
            if (winner != null)
                b.append(" \u2192 dipakai: ").append(winner.pack);
            if (note != null)
                b.append(" (").append(note).append(')');
            return b.toString();
        }
    }

    static String kindName(Kind k) {
        switch (k) {
            case FILE: return "file";
            case MODEL: return "model";
            case SOUND: return "suara";
            case MERGED: return "data gabungan";
            case IDE: return "ID model";
            case CLEO: return "skrip CLEO";
            default: return "Lua";
        }
    }

    static final class Report {
        final String profile;
        final List<ModProfiles.Pack> order;
        final List<Conflict> conflicts = new ArrayList<Conflict>();
        boolean truncated;
        int files;

        Report(String profile, List<ModProfiles.Pack> order) {
            this.profile = profile;
            this.order = order;
        }

        int count(boolean confirmed) {
            int n = 0;
            for (Conflict c : conflicts)
                if (c.confirmed == confirmed)
                    n++;
            return n;
        }
    }

    private static final List<String> GAME_FOLDERS = Arrays.asList("models", "data", "audio", "anim", "text", "movies");
    private static final List<String> MERGEABLE = Arrays.asList("gta.dat", "default.dat", "handling.cfg",
            "pedstats.dat", "surface.dat", "surfinfo.dat", "surfaud.dat", "animgrp.dat");
    private static final List<String> SOUND_ARCHIVES = Arrays.asList("feet", "genrl", "pain_a", "script", "spc_ea",
            "spc_fa", "spc_ga", "spc_na", "spc_pa");
    private static final List<String> ROOT_NOTES = Arrays.asList(".log", ".txt", ".md", ".bak", ".old", ".tmp",
            ".rtf", ".pdf", ".doc", ".docx", ".htm", ".html", ".url", ".nfo", ".lnk");
    private static final List<String> IDE_SECTIONS = Arrays.asList("objs", "tobj", "anim", "peds", "cars", "weap",
            "hier");

    private ModConflicts() {
    }

    static String lower(String s) {
        return s.toLowerCase(Locale.ROOT);
    }

    // ---- the engine's rules (modloader.cpp, mod_formats.h), mirrored ------------------------------------------

    /** GamePathOf: from the first component that names a game folder on, lowercase */
    static String gamePathOf(String underModloader) {
        String path = lower(underModloader.replace('\\', '/'));
        String[] parts = path.split("/");
        int at = 0;
        for (String part : parts) {
            if (GAME_FOLDERS.contains(part))
                return path.substring(at);
            at += part.length() + 1;
        }
        return "";
    }

    static boolean archiveFile(String lowerName) {
        int dot = lowerName.lastIndexOf('.');
        if (dot < 0)
            return false;
        String e = lowerName.substring(dot + 1);
        return e.equals("dff") || e.equals("txd") || e.equals("col") || e.equals("ipl") || e.equals("ifp")
                || e.equals("rrr");
    }

    static boolean binaryIpl(File f) {
        try (InputStream in = new FileInputStream(f)) {
            byte[] m = new byte[4];
            return in.read(m) == 4 && m[0] == 'b' && m[1] == 'n' && m[2] == 'r' && m[3] == 'y';
        } catch (IOException | SecurityException e) {
            return false;
        }
    }

    static boolean packable(String lowerName, File f) {
        if (!archiveFile(lowerName))
            return false;
        return !lowerName.endsWith(".ipl") || binaryIpl(f);
    }

    static boolean pluginFile(String lowerName) {
        return lowerName.endsWith(".asi") || lowerName.endsWith(".cs") || lowerName.endsWith(".cm")
                || lowerName.endsWith(".cleo");
    }

    static boolean mergeable(String gamePath) {
        if (!gamePath.startsWith("data/"))
            return false;
        return MERGEABLE.contains(gamePath.substring(gamePath.lastIndexOf('/') + 1));
    }

    static boolean insideImageFolder(String normalRel) {
        String[] parts = normalRel.split("/");
        for (int i = 0; i < parts.length - 1; i++)
            if (parts[i].length() > 4 && parts[i].endsWith(".img"))
                return true;
        return false;
    }

    static boolean rootNote(String rel) {
        if (rel.indexOf('/') >= 0)
            return false;
        String name = lower(rel);
        for (String e : ROOT_NOTES)
            if (name.length() > e.length() && name.endsWith(e))
                return true;
        return name.contains(".log.") || name.contains(".bak") || name.endsWith("~");
    }

    static String modNameOf(String rel) {
        int slash = rel.indexOf('/');
        if (slash >= 0)
            return lower(rel.substring(0, slash));
        int dot = rel.lastIndexOf('.');
        return lower(dot >= 0 ? rel.substring(0, dot) : rel);
    }

    /** BankSoundPath: "archive/bank_NNN/sound_NNN.wav" at the end of a lowercase path, else null */
    static String bankSound(String normal) {
        String[] p = normal.split("/");
        if (p.length < 3)
            return null;
        String name = p[p.length - 1], bank = p[p.length - 2], archive = p[p.length - 3];
        if (!name.startsWith("sound_") || name.length() < 11 || !name.endsWith(".wav") || !bank.startsWith("bank_"))
            return null;
        int b = positive(bank.substring(5)), s = positive(name.substring(6, name.length() - 4));
        if (b < 1 || s < 1 || !SOUND_ARCHIVES.contains(archive))
            return null;
        return archive + "/bank_" + b + "/sound_" + s;
    }

    private static int positive(String digits) {
        if (digits.isEmpty() || digits.length() > 9)
            return -1;
        for (int i = 0; i < digits.length(); i++)
            if (digits.charAt(i) < '0' || digits.charAt(i) > '9')
                return -1;
        return Integer.parseInt(digits);
    }

    // ---- the scan ---------------------------------------------------------------------------------------------

    private static final class Found {
        final String pack, rel;  // rel: under modloader/, as on disk
        final File file;
        final int priority;

        Found(String pack, String rel, File file, int priority) {
            this.pack = pack;
            this.rel = rel;
            this.file = file;
            this.priority = priority;
        }
    }

    private static void collect(File dir, String rel, int depth, List<Found> out, String pack, int priority,
                                Report report) {
        if (depth > MAX_DEPTH)
            return;
        File[] kids = dir.listFiles();
        if (kids == null)
            return;
        for (File k : kids) {
            if (out.size() >= MAX_FILES) {
                report.truncated = true;
                return;
            }
            if (ModInstallPlanner.Links.is(k))
                continue;  // lstat: CollectFiles follows no link
            String r = rel.isEmpty() ? k.getName() : rel + "/" + k.getName();
            if (k.isDirectory())
                collect(k, r, depth + 1, out, pack, priority, report);
            else if (k.isFile())
                out.add(new Found(pack, r, k, priority));
        }
    }

    /** the conflicts of a profile (null: the active one) */
    static Report scan(File game, String contents, String profile) {
        GameFolder.ModSettings settings = GameFolder.ModSettings.parse(contents, profile);
        File root = GameFolder.child(game, "modloader");
        List<String> packs = new ArrayList<String>();
        List<Found> files = new ArrayList<Found>();
        File[] top = root.listFiles();
        Report report = new Report(settings.profileName,
                ModProfiles.loadOrder(contents, profile, GameFolder.packNames(game)));
        if (top != null) {
            for (File k : top) {
                String name = k.getName();
                if (name.startsWith(".") || lower(name).equals("modloader.ini") || ModInstallPlanner.Links.is(k))
                    continue;
                if (k.isFile() && rootNote(name))
                    continue;
                String mod = modNameOf(name);
                if (!settings.enabled(mod))
                    continue;
                if (!packs.contains(mod))
                    packs.add(mod);
                int priority = settings.priorityOf(mod);
                if (k.isDirectory())
                    collect(k, name, 1, files, k.getName(), priority, report);
                else if (k.isFile())
                    files.add(new Found(name, name, k, priority));
            }
        }
        // ModFileBefore: priority, then the path (the root is common to all)
        Collections.sort(files, new Comparator<Found>() {
            @Override
            public int compare(Found a, Found b) {
                if (a.priority != b.priority)
                    return a.priority < b.priority ? -1 : 1;
                return ModProfiles.pathOrder(a.rel, b.rel);
            }
        });
        report.files = files.size();

        Map<String, List<Found>> byPath = new LinkedHashMap<String, List<Found>>();
        Map<String, List<Found>> models = new LinkedHashMap<String, List<Found>>();
        Map<String, List<Found>> standaloneTxd = new LinkedHashMap<String, List<Found>>();
        Map<String, List<Found>> sounds = new LinkedHashMap<String, List<Found>>();
        Map<String, List<Found>> merged = new LinkedHashMap<String, List<Found>>();
        List<Found> ides = new ArrayList<Found>();
        for (Found f : files) {
            int slash = f.rel.indexOf('/');
            if (slash >= 0 && settings.fileIgnored(f.rel.substring(slash + 1)))
                continue;
            String normal = lower(f.rel.replace('\\', '/'));
            String name = normal.substring(normal.lastIndexOf('/') + 1);
            if (pluginFile(name))
                continue;
            String sound = bankSound(normal);
            if (sound != null) {
                add(sounds, sound, f);
                continue;
            }
            if (normal.contains("/cleo_text/") && name.endsWith(".fxt"))
                continue;
            boolean inImage = insideImageFolder(normal);
            if (inImage && !archiveFile(name)) {
                if (name.equals("animgrp.dat"))
                    add(merged, "data/animgrp.dat", f);
                continue;
            }
            String gamePath = gamePathOf(f.rel);
            if (gamePath.isEmpty() && mergeable("data/" + name))
                gamePath = "data/" + name;
            if (packable(name, f.file)) {
                if (name.endsWith(".txd") && !inImage && gamePath.startsWith("models/txd/"))
                    add(standaloneTxd, name, f);
                add(models, name, f);
                continue;
            }
            if (!gamePath.isEmpty()) {
                if (mergeable(gamePath))
                    add(merged, gamePath, f);
                else
                    add(byPath, gamePath, f);
                if (name.endsWith(".ide"))
                    ides.add(f);
            }
        }

        for (Map.Entry<String, List<Found>> e : byPath.entrySet())
            if (e.getValue().size() > 1)
                report.conflicts.add(conflict(Kind.FILE, true, e.getKey(), e.getValue(), null));
        for (Map.Entry<String, List<Found>> e : models.entrySet()) {
            List<Found> all = e.getValue();
            List<Found> standalone = standaloneTxd.get(e.getKey());
            if (standalone != null && standalone.size() < all.size()) {
                // modloader_policy.h: the .img folder TXDs are streamed, the models/txd one is loaded by its path
                List<Found> streamed = new ArrayList<Found>(all);
                streamed.removeAll(standalone);
                if (streamed.size() > 1)
                    report.conflicts.add(conflict(Kind.MODEL, true, e.getKey(), streamed,
                            "TXD models/txd dimuat lewat path-nya, tidak ikut bersaing"));
                if (standalone.size() > 1)
                    report.conflicts.add(conflict(Kind.FILE, true, "models/txd/" + e.getKey(), standalone, null));
            } else if (all.size() > 1) {
                report.conflicts.add(conflict(Kind.MODEL, true, e.getKey(), all, null));
            }
        }
        for (Map.Entry<String, List<Found>> e : sounds.entrySet())
            if (e.getValue().size() > 1)
                report.conflicts.add(conflict(Kind.SOUND, true, e.getKey(), e.getValue(), null));
        for (Map.Entry<String, List<Found>> e : merged.entrySet())
            if (distinctPacks(e.getValue()) > 1)
                report.conflicts.add(new Conflict(Kind.MERGED, false, e.getKey(), sources(e.getValue()), null,
                        "digabung per baris; baris yang sama dari dua mod: yang dimuat belakangan menang"));
        ideConflicts(ides, byPath, report);
        cleoConflicts(game, settings, report);
        luaConflicts(game, report);
        return report;
    }

    private static void add(Map<String, List<Found>> map, String key, Found f) {
        List<Found> list = map.get(key);
        if (list == null)
            map.put(key, list = new ArrayList<Found>());
        list.add(f);
    }

    private static int distinctPacks(List<Found> list) {
        List<String> seen = new ArrayList<String>();
        for (Found f : list)
            if (!seen.contains(lower(f.pack)))
                seen.add(lower(f.pack));
        return seen.size();
    }

    private static List<Source> sources(List<Found> list) {
        List<Source> out = new ArrayList<Source>();
        for (Found f : list)
            out.add(new Source(f.pack, "modloader/" + f.rel));
        return out;
    }

    /** the last in load order wins (mods.byPath / mods.models are assigned in that order) */
    private static Conflict conflict(Kind kind, boolean confirmed, String key, List<Found> list, String note) {
        List<Source> s = sources(list);
        return new Conflict(kind, confirmed, key, s, s.get(s.size() - 1), note);
    }

    /** IDs of the .ide files that are loaded (the losers of a FILE conflict are not) declared by two packs */
    private static void ideConflicts(List<Found> ides, Map<String, List<Found>> byPath, Report report) {
        Map<Integer, List<String[]>> ids = new LinkedHashMap<Integer, List<String[]>>();
        for (Found f : ides) {
            List<Found> same = byPath.get(gamePathOf(f.rel));
            if (same != null && same.get(same.size() - 1) != f)
                continue;
            String text = readSmall(f.file);
            if (text == null)
                continue;
            String section = "";
            for (String raw : text.split("\r?\n")) {
                String line = raw.trim();
                int hash = line.indexOf('#');
                if (hash >= 0)
                    line = line.substring(0, hash).trim();
                if (line.isEmpty())
                    continue;
                String l = lower(line);
                if (IDE_SECTIONS.contains(l) || l.equals("txdp") || l.equals("2dfx") || l.equals("path")) {
                    section = l;
                    continue;
                }
                if (l.equals("end")) {
                    section = "";
                    continue;
                }
                if (!IDE_SECTIONS.contains(section))
                    continue;
                String[] cols = line.split(",");
                if (cols.length < 2)
                    continue;
                int id = positive(cols[0].trim());
                if (id < 0)
                    continue;
                List<String[]> list = ids.get(id);
                if (list == null)
                    ids.put(id, list = new ArrayList<String[]>());
                list.add(new String[]{f.pack, "modloader/" + f.rel, lower(cols[1].trim())});
            }
        }
        for (Map.Entry<Integer, List<String[]>> e : ids.entrySet()) {
            List<String[]> list = e.getValue();
            List<String> packs = new ArrayList<String>();
            boolean sameModel = true;
            for (String[] x : list) {
                if (!packs.contains(lower(x[0])))
                    packs.add(lower(x[0]));
                sameModel &= x[2].equals(list.get(0)[2]);
            }
            if (packs.size() < 2)
                continue;
            List<Source> s = new ArrayList<Source>();
            for (String[] x : list)
                s.add(new Source(x[0], x[1]));
            report.conflicts.add(new Conflict(Kind.IDE, false, String.valueOf(e.getKey()), s, null,
                    sameModel ? "model sama (" + list.get(0)[2] + "), dideklarasikan dua kali"
                            : "nama model berbeda: tergantung IDE mana yang dimuat gta.dat"));
        }
    }

    private static String readSmall(File f) {
        if (f.length() > MAX_IDE_BYTES)
            return null;
        try (InputStream in = new FileInputStream(f)) {
            byte[] b = new byte[(int) f.length()];
            int n = 0, r;
            while (n < b.length && (r = in.read(b, n, b.length - n)) > 0)
                n += r;
            return new String(b, 0, n, StandardCharsets.ISO_8859_1);
        } catch (IOException | SecurityException e) {
            return null;
        }
    }

    private static boolean scriptName(String lowerName) {
        return lowerName.endsWith(".cs") || lowerName.endsWith(".cs3") || lowerName.endsWith(".cs4")
                || lowerName.endsWith(".csa") || lowerName.endsWith(".csi");
    }

    /** cleo.cpp Scan: enabled packs (any depth up to 8), CLEO/ and cleo/; one name in two places: both start */
    private static void cleoConflicts(File game, GameFolder.ModSettings settings, Report report) {
        Map<String, List<Source>> byName = new LinkedHashMap<String, List<Source>>();
        File root = GameFolder.child(game, "modloader");
        File[] top = root.listFiles();
        if (top != null) {
            for (File k : top) {
                String name = k.getName();
                if (name.startsWith(".") || ModInstallPlanner.Links.is(k))
                    continue;
                String mod = k.isFile() ? modNameOf(name) : lower(name);
                if (!settings.enabled(mod))
                    continue;
                scripts(k, "modloader/" + name, k.isDirectory() ? name : mod, 0, byName);
            }
        }
        List<File> cleoDirs = new ArrayList<File>();
        File[] all = game.listFiles();
        if (all != null)
            for (File k : all)
                if (k.isDirectory() && lower(k.getName()).equals("cleo") && !ModInstallPlanner.Links.is(k))
                    cleoDirs.add(k);
        for (File d : cleoDirs)
            scripts(d, d.getName(), d.getName() + "/", 0, byName);
        for (Map.Entry<String, List<Source>> e : byName.entrySet())
            if (e.getValue().size() > 1)
                report.conflicts.add(new Conflict(Kind.CLEO, true, e.getKey(), e.getValue(), null,
                        "kedua salinan dijalankan"));
    }

    private static void scripts(File f, String path, String owner, int depth, Map<String, List<Source>> out) {
        if (depth > 8)
            return;
        if (f.isFile()) {
            String n = lower(f.getName());
            if (!scriptName(n))
                return;
            List<Source> list = out.get(n);
            if (list == null)
                out.put(n, list = new ArrayList<Source>());
            list.add(new Source(owner, path));
            return;
        }
        File[] kids = f.listFiles();
        if (kids == null)
            return;
        for (File k : kids) {
            String n = k.getName();
            if (ModInstallPlanner.Links.is(k) || n.equals(".staging") || n.equals(".installed")
                    || n.equals("mods-removed"))
                continue;
            scripts(k, path + "/" + n, owner, depth + 1, out);
        }
    }

    /** moonloader/*.lua (both start) and moonloader/lib modules (require finds one) differing only by case */
    private static void luaConflicts(File game, Report report) {
        File moon = GameFolder.child(game, "moonloader");
        caseTwins(moon, "moonloader", true, report);
        caseTwins(GameFolder.child(moon, "lib"), "moonloader/lib", false, report);
    }

    private static void caseTwins(File dir, String path, boolean scripts, Report report) {
        File[] kids = dir.listFiles();
        if (kids == null)
            return;
        Map<String, List<Source>> byName = new LinkedHashMap<String, List<Source>>();
        for (File k : kids) {
            if (!k.isFile() || !lower(k.getName()).endsWith(".lua"))
                continue;
            String key = lower(k.getName());
            List<Source> list = byName.get(key);
            if (list == null)
                byName.put(key, list = new ArrayList<Source>());
            list.add(new Source(path + "/", path + "/" + k.getName()));
        }
        for (Map.Entry<String, List<Source>> e : byName.entrySet())
            if (e.getValue().size() > 1)
                report.conflicts.add(new Conflict(Kind.LUA, scripts, e.getKey(), e.getValue(), null,
                        scripts ? "nama hanya beda huruf besar/kecil: keduanya dijalankan"
                                : "modul hanya beda huruf besar/kecil: require memuat salah satu"));
    }
}
