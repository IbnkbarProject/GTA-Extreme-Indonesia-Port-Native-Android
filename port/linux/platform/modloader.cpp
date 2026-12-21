// The player's modloader folder (see modloader.h). A scan of the folder and a
// small GTA IMG writer: the game already knows how to read an image, so loose
// models need no streaming code of their own, and the files it opens by name
// are diverted by the platform's fopen/CreateFileA hooks.
#include "modloader.h"

#include "animgrp_merge.h"
#include "data_merge.h"
#include "loose_data.h"
#include "mod_formats.h"
#include "modloader_policy.h"
#include "platform.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <list>
#include <map>
#include <set>
#include <string>
#include <vector>

// the compat header renames these to the port's own; this file works with the
// CRT's directly (it is not the game, and its paths are already POSIX)
#undef fopen
#undef chdir
#undef mkdir

namespace {

// The game's own top-level folders: a mod folder's path from one of these on is
// the game path it replaces (modloader/MyMod/data/handling.cfg -> data/handling.cfg)
const char *const gameFolders[] = {"models", "data", "audio", "anim", "text", "movies"};

// The extensions the game streams out of an IMG. The rest of a mod is a file
// the game opens itself and the overrides handle.
bool ArchiveFile(const std::string &name)
{
    size_t dot = name.rfind('.');
    if (dot == std::string::npos)
        return false;
    std::string extension = name.substr(dot + 1);
    return extension == "dff" || extension == "txd" || extension == "col" || extension == "ipl" ||
           extension == "ifp" || extension == "rrr";
}

// A loose .ipl can be a text map (which the game opens by name) or a binary
// streamed map. Only the binary one belongs in the image: a text IPL packed
// under a name the game streams would be read as binary and crash.
bool IsBinaryIpl(const std::string &path)
{
    FILE *file = fopen(path.c_str(), "rb");
    if (!file)
        return false;
    char magic[4] = "";
    size_t got = fread(magic, 1, 4, file);
    fclose(file);
    return got == 4 && memcmp(magic, "bnry", 4) == 0;
}

// The file goes into models/modloader.img: a streamed model, texture,
// collision, animation or binary map.
bool Packable(const std::string &name, const std::string &path)
{
    if (!ArchiveFile(name))
        return false;
    if (name.size() >= 4 && name.compare(name.size() - 4, 4, ".ipl") == 0)
        return IsBinaryIpl(path);
    return true;
}

// PC code: an ASI plugin (modloader's, CLEO's, Silent's ASI Loader's) or a
// CLEO script. arm64 Android can't run x86 Windows DLLs, so these are counted
// and reported rather than loaded.
// A file at modloader's root that is no mod: PC modloader's own log (modloader.log, which it writes there), notes and
// backups. Without this, modloader.log was a mod named "modloader" ("modloader: enabled: modloader") and its name went
// into byBase. Game files dropped loose at the root (a .dff, a .txd) are still mods, as on PC
bool RootNoteFile(const std::string &relative)
{
    if (relative.find('/') != std::string::npos)
        return false;
    std::string name = relative;
    for (size_t i = 0; i < name.size(); i++)
        name[i] = (char)tolower((unsigned char)name[i]);
    static const char *const kExtensions[] = {".log", ".txt", ".md", ".bak", ".old", ".tmp", ".rtf", ".pdf",
                                              ".doc", ".docx", ".htm", ".html", ".url", ".nfo", ".lnk"};
    for (size_t i = 0; i < sizeof(kExtensions) / sizeof(kExtensions[0]); i++) {
        size_t length = strlen(kExtensions[i]);
        if (name.size() > length && name.compare(name.size() - length, length, kExtensions[i]) == 0)
            return true;
    }
    // a backup or log with a numbered or doubled extension: modloader.log.1, limit_adjuster.ini.bak~
    return name.find(".log.") != std::string::npos || name.find(".bak") != std::string::npos ||
           name[name.size() - 1] == '~';
}

bool PluginFile(const std::string &name)
{
    size_t dot = name.rfind('.');
    if (dot == std::string::npos)
        return false;
    std::string extension = name.substr(dot + 1);
    return extension == "asi" || extension == "cs" || extension == "cm" || extension == "cleo";
}

struct ImageEntry {
    std::string name;  // the archive's directory name, lowercase
    std::string path;  // the mod's file
    unsigned long long bytes;
    unsigned long sector;  // where the data starts, in 2048-byte sectors
    unsigned long count;   // its size in sectors
};

using modformats::Settings;

// a mod's sound for one (archive, bank, sound), decoded when the game first asks
struct SfxOverride {
    std::string path;
    modformats::Sound sound;
    bool decoded;
    bool failed;

    SfxOverride() : decoded(false), failed(false) {}
};

struct Mods {
    std::vector<std::string> nativeCandidates, luaCandidates;
    std::map<std::string, std::string> byPath;   // "data/handling.cfg" -> mod file
    std::map<std::string, std::string> byBase;   // "handling.cfg" -> mod file
    std::map<std::string, std::string> models;   // "infernus.dff" -> mod file
    // data files a mod ships only part of: every mod's copy, in load order
    std::map<std::string, std::vector<std::string> > merge;  // "data/handling.cfg" -> mod files
    std::string image;                           // what PortModLoaderImageName returns
    Settings settings;                           // modloader.ini
    bool settingsRead;
    bool ready;

    // custom text by uppercased key. The strings are never freed or changed:
    // the game keeps the pointers CText::Get hands out.
    std::map<std::string, const char *> text;
    std::list<std::string> textStore;

    std::map<std::string, SfxOverride> sfx;  // "script/1/1" (both numbers 1-based)

    Mods() : settingsRead(false), ready(false) {}
};

Mods &TheMods()
{
    static Mods mods;
    return mods;
}

std::string BaseName(const std::string &path)
{
    size_t slash = path.rfind('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

// The game's path as written (any case, backslashes) in the form the maps use:
// forward slashes, lowercase.
// v1.0.0 (v43): each component also loses its trailing spaces, control characters and dots, as
// ResolvePath (win32.cpp) and Win32 do. CFileLoader::LoadLine turns a gta.dat line's CR LF into
// spaces, so "IMG MODELS\BOROBUDUR.IMG" reached us as "MODELS\BOROBUDUR.IMG " and never matched
// a mod's models/borobudur.img
std::string Normalise(const std::string &path)
{
    std::string lowered;
    lowered.reserve(path.size());
    for (size_t i = 0; i < path.size(); i++) {
        char c = path[i];
        if (c == '\\')
            c = '/';
        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
        lowered += c;
    }
    while (lowered.size() > 2 && lowered[0] == '.' && lowered[1] == '/')
        lowered.erase(0, 2);

    std::string result;
    result.reserve(lowered.size());
    size_t start = 0;
    for (;;) {
        size_t end = lowered.find('/', start);
        std::string part = lowered.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (part != "." && part != "..")
            while (!part.empty() && ((unsigned char)part[part.size() - 1] <= ' ' || part[part.size() - 1] == '.'))
                part.erase(part.size() - 1);
        result += part;
        if (end == std::string::npos)
            break;
        result += '/';
        start = end + 1;
    }
    return result;
}

bool PathBefore(const std::string &a, const std::string &b)
{
    int order = strcasecmp(a.c_str(), b.c_str());
    return order != 0 ? order < 0 : a < b;
}

void CollectFiles(const std::string &folder, std::vector<std::string> &files)
{
    DIR *dir = opendir(folder.c_str());
    if (!dir)
        return;
    while (struct dirent *entry = readdir(dir)) {
        if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
            continue;
        std::string path = folder + "/" + entry->d_name;
        struct stat info;
        if (lstat(path.c_str(), &info) != 0)
            continue;
        if (S_ISDIR(info.st_mode))
            CollectFiles(path, files);
        else if (S_ISREG(info.st_mode))
            files.push_back(path);
    }
    closedir(dir);
}

// The game path a mod file replaces, or "": the path from the first component
// that names one of the game's folders (".../data/maps/x.ipl" -> "data/maps/x.ipl")
std::string GamePathOf(const std::string &underModloader)
{
    std::string path = Normalise(underModloader);
    size_t start = 0;
    while (start < path.size()) {
        size_t end = path.find('/', start);
        std::string part = path.substr(start, end == std::string::npos ? std::string::npos : end - start);
        for (size_t i = 0; i < sizeof(gameFolders) / sizeof(gameFolders[0]); i++)
            if (part == gameFolders[i])
                return path.substr(start);
        if (end == std::string::npos)
            break;
        start = end + 1;
    }
    return std::string();
}

void Put32(unsigned char *to, uint32_t value)
{
    to[0] = (unsigned char)(value & 0xff);
    to[1] = (unsigned char)((value >> 8) & 0xff);
    to[2] = (unsigned char)((value >> 16) & 0xff);
    to[3] = (unsigned char)((value >> 24) & 0xff);
}

void Put16(unsigned char *to, unsigned int value)
{
    to[0] = (unsigned char)(value & 0xff);
    to[1] = (unsigned char)((value >> 8) & 0xff);
}

bool StampMatches(const std::string &image, const std::string &signature)
{
    struct stat info;
    if (stat(image.c_str(), &info) != 0 || !S_ISREG(info.st_mode) || info.st_size == 0)
        return false;
    std::string stamp = image + ".stamp";
    FILE *file = fopen(stamp.c_str(), "rb");
    if (!file)
        return false;
    char text[64] = "";
    size_t got = fread(text, 1, sizeof(text) - 1, file);
    fclose(file);
    text[got] = '\0';
    return signature == text;
}

bool WriteStamp(const std::string &image, const std::string &signature)
{
    std::string stamp = image + ".stamp";
    FILE *file = fopen(stamp.c_str(), "wb");
    if (!file)
        return false;
    bool ok = fwrite(signature.c_str(), 1, signature.size(), file) == signature.size();
    fclose(file);
    if (!ok)
        unlink(stamp.c_str());
    return ok;
}

// Writes the mods' models as a GTA IMG: VER2, the directory, then each file at
// a 2048-byte sector boundary. Uncompressed entries leave "size in archive"
// zero, as gta3.img's do, so the streaming code reads directory size as the
// sector count (FileLoader_overlay.cpp, LoadCdDirectory).
bool WriteImage(const std::string &path, const std::map<std::string, std::string> &models)
{
    std::vector<ImageEntry> entries;
    for (std::map<std::string, std::string>::const_iterator it = models.begin(); it != models.end(); ++it) {
        struct stat info;
        if (stat(it->second.c_str(), &info) != 0 || !S_ISREG(info.st_mode) || info.st_size <= 0)
            continue;
        if (it->first.size() >= 24) {
            fprintf(stderr, "modloader: %s: name too long for an IMG entry, skipped\n", it->first.c_str());
            continue;
        }
        ImageEntry entry;
        entry.name = it->first;
        entry.path = it->second;
        entry.bytes = (unsigned long long)info.st_size;
        entry.sector = 0;
        entry.count = (unsigned long)((entry.bytes + 2047) / 2048);
        if (entry.count == 0 || entry.count > 0xffff) {
            fprintf(stderr, "modloader: %s: %llu bytes is too big for one IMG entry, skipped\n", entry.name.c_str(),
                    entry.bytes);
            continue;
        }
        entries.push_back(entry);
    }

    if (entries.empty())
        return false;

    unsigned long long dataStart = 8 + (unsigned long long)entries.size() * 32;
    dataStart = (dataStart + 2047) & ~2047ULL;
    unsigned long long offset = dataStart;
    for (size_t i = 0; i < entries.size(); i++) {
        entries[i].sector = (unsigned long)(offset / 2048);
        offset += (unsigned long long)entries[i].count * 2048;
    }
    if (offset > 0xffffffffULL) {
        fprintf(stderr, "modloader: the models add up to more than 4 GB, no image written\n");
        return false;
    }

    std::string temporary = path + ".tmp";
    FILE *out = fopen(temporary.c_str(), "wb");
    if (!out) {
        fprintf(stderr, "modloader: cannot write %s: %s\n", temporary.c_str(), strerror(errno));
        return false;
    }

    bool ok = true;
    unsigned char header[8];
    memcpy(header, "VER2", 4);
    Put32(header + 4, (uint32_t)entries.size());
    if (fwrite(header, 1, sizeof(header), out) != sizeof(header))
        ok = false;

    for (size_t i = 0; ok && i < entries.size(); i++) {
        unsigned char item[32];
        memset(item, 0, sizeof(item));
        Put32(item, (uint32_t)entries[i].sector);
        Put16(item + 4, (unsigned int)entries[i].count);
        Put16(item + 6, 0);  // size in archive: 0, the file is not compressed
        memcpy(item + 8, entries[i].name.c_str(), entries[i].name.size());
        if (fwrite(item, 1, sizeof(item), out) != sizeof(item))
            ok = false;
    }

    // the directory ends at the first sector
    static const unsigned char zeros[2048] = {0};
    unsigned long long written = 8 + (unsigned long long)entries.size() * 32;
    while (ok && written < dataStart) {
        size_t chunk = (size_t)(dataStart - written);
        if (chunk > sizeof(zeros))
            chunk = sizeof(zeros);
        if (fwrite(zeros, 1, chunk, out) != chunk)
            ok = false;
        written += chunk;
    }

    for (size_t i = 0; ok && i < entries.size(); i++) {
        FILE *in = fopen(entries[i].path.c_str(), "rb");
        if (!in) {
            fprintf(stderr, "modloader: cannot read %s: %s\n", entries[i].path.c_str(), strerror(errno));
            ok = false;
            break;
        }
        char buffer[65536];
        unsigned long long copied = 0;
        while (ok) {
            size_t got = fread(buffer, 1, sizeof(buffer), in);
            if (got == 0)
                break;
            if (fwrite(buffer, 1, got, out) != got)
                ok = false;
            copied += got;
        }
        fclose(in);
        if (copied != entries[i].bytes) {
            fprintf(stderr, "modloader: %s changed while it was being packed\n", entries[i].path.c_str());
            ok = false;
        }
        unsigned long long padded = (unsigned long long)entries[i].count * 2048;
        while (ok && copied < padded) {
            size_t chunk = (size_t)(padded - copied);
            if (chunk > sizeof(zeros))
                chunk = sizeof(zeros);
            if (fwrite(zeros, 1, chunk, out) != chunk)
                ok = false;
            copied += chunk;
        }
    }

    if (fclose(out) != 0)
        ok = false;
    if (!ok) {
        unlink(temporary.c_str());
        return false;
    }
    if (rename(temporary.c_str(), path.c_str()) != 0) {
        fprintf(stderr, "modloader: cannot put %s in place: %s\n", path.c_str(), strerror(errno));
        unlink(temporary.c_str());
        return false;
    }
    return true;
}

void RemoveOldImage(const std::string &image)
{
    unlink(image.c_str());
    unlink((image + ".stamp").c_str());
}

// ---- data-file merging (PC modloader's std.data) --------------------------
// A mod may ship only the lines it changes: one car in handling.cfg, one IMG
// line in gta.dat. Replacing the whole file would lose the game's other lines,
// so for the flat "name + values" files the port merges the mod's lines into
// the game's file and hands the game a merged copy. Structured files (IDE, IPL,
// timecyc, water, plants, popcycle) are still replaced whole: their syntax is
// not line-independent, and mods ship them complete.

// v1.0.0 (v42): the line helpers and the merge itself are data_merge.h's (host-tested; a new gta.dat line goes where
// LoadLevel reads its directive)
using port_data_merge::LowerText;

// The flat data files whose lines are independent, so a mod's lines can be
// merged into the game's. Everything else is a whole-file replacement.
//
// Only files whose lines are independent are merged: one line per entry, no
// section headers, no end-of-file marker. weapon.dat, melee.dat, carmods.dat,
// object.dat and fistfite.dat have multi-line or sectioned entries, so a
// line-by-line merge would mangle them; a mod that changes them ships the
// whole file, and the whole-file override already handles that.
bool MergeableFile(const std::string &gamePath)
{
    if (gamePath.compare(0, 5, "data/") != 0)
        return false;
    static const char *const names[] = {
        "gta.dat", "default.dat", "handling.cfg", "pedstats.dat", "surface.dat",
        "surfinfo.dat", "surfaud.dat", "animgrp.dat",
    };
    std::string base = BaseName(gamePath);
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        if (base == names[i])
            return true;
    return false;
}

bool ReadLines(const std::string &path, std::vector<std::string> &lines)
{
    FILE *file = fopen(path.c_str(), "rb");
    if (!file)
        return false;
    std::string all;
    char buffer[8192];
    size_t got;
    while ((got = fread(buffer, 1, sizeof(buffer), file)) > 0)
        all.append(buffer, got);
    fclose(file);
    size_t start = 0;
    while (start < all.size()) {
        size_t end = all.find('\n', start);
        std::string line = all.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (!line.empty() && line[line.size() - 1] == '\r')
            line.erase(line.size() - 1);
        lines.push_back(line);
        if (end == std::string::npos)
            break;
        start = end + 1;
    }
    return true;
}

std::string AbsolutePath(const std::string &base, const std::string &path)
{
    if (path.empty() || path[0] == '/')
        return path;
    return base + "/" + path;
}

// "data/handling.cfg" -> "data_handling.cfg", a name that cannot collide with
// another data file's
std::string MergedName(const std::string &gamePath)
{
    std::string name;
    for (size_t i = 0; i < gamePath.size(); i++)
        name += gamePath[i] == '/' ? '_' : gamePath[i];
    return name;
}

// Merges the game's file and every mod's copy, in load order, into outPath.
// False when no mod line differs from the game's (the game's file is already
// right, and a partial mod file must not be used instead).
// v1.0.3: extraLines, the loose .ide/.ipl lines (loose_data.h), are merged after every mod's copy
bool MergeDataFile(const std::string &base, const std::string &gamePath,
                   const std::vector<std::string> &modFiles, const std::string &outFolder,
                   std::string &outPath, const std::vector<std::string> &extraLines)
{
    bool wholeLineKey = BaseName(gamePath) == "gta.dat" || BaseName(gamePath) == "default.dat";

    std::vector<std::string> lines;
    ReadLines(AbsolutePath(base, ResolvePath(gamePath.c_str())), lines);

    std::vector<std::vector<std::string> > modLines;
    for (size_t m = 0; m < modFiles.size(); m++) {
        std::vector<std::string> one;
        if (ReadLines(modFiles[m], one))
            modLines.push_back(one);
    }
    if (!extraLines.empty())
        modLines.push_back(extraLines);
    if (BaseName(gamePath) == "animgrp.dat") {
        port_animgrp_merge::MergeStats stats;
        if (!port_animgrp_merge::MergeAnimGrp(lines, modLines, &stats))
            return false;
        fprintf(stderr, "modloader: animgrp.dat merged (%d groups total, +%d added, %d overridden)\n",
                stats.totalGroups, stats.addedGroups, stats.replacedGroups);
    } else {
        // v1.0.0 (v42): gta.dat / default.dat's new lines go where LoadLevel reads their directive (data_merge.h)
        if (!port_data_merge::MergeLines(lines, modLines, wholeLineKey, wholeLineKey))
            return false;
    }

    if (mkdir(outFolder.c_str(), 0755) != 0 && errno != EEXIST) {
        fprintf(stderr, "modloader: cannot create %s: %s\n", outFolder.c_str(), strerror(errno));
        return false;
    }

    std::string path = outFolder + "/" + MergedName(gamePath);
    std::string temporary = path + ".tmp";
    FILE *file = fopen(temporary.c_str(), "wb");
    if (!file) {
        fprintf(stderr, "modloader: cannot write %s: %s\n", temporary.c_str(), strerror(errno));
        return false;
    }
    bool ok = true;
    for (size_t i = 0; i < lines.size() && ok; i++) {
        if (fwrite(lines[i].data(), 1, lines[i].size(), file) != lines[i].size() || fputc('\n', file) == EOF)
            ok = false;
    }
    if (fclose(file) != 0)
        ok = false;
    if (!ok || rename(temporary.c_str(), path.c_str()) != 0) {
        fprintf(stderr, "modloader: cannot put %s in place: %s\n", path.c_str(), strerror(errno));
        unlink(temporary.c_str());
        return false;
    }
    outPath = path;
    return true;
}

// ---- modloader.ini and the mods' own files --------------------------------

bool ReadAll(const std::string &path, std::string &out)
{
    FILE *file = fopen(path.c_str(), "rb");
    if (!file)
        return false;
    out.clear();
    char buffer[8192];
    size_t got;
    while ((got = fread(buffer, 1, sizeof(buffer), file)) > 0)
        out.append(buffer, got);
    fclose(file);
    return true;
}

// The modloader folder as it is on disk (any case), absolute, or "" without one
std::string ModloaderRoot()
{
    char working[4096];
    if (!getcwd(working, sizeof(working)))
        return std::string();
    std::string found = ResolvePath("modloader");
    if (found.empty() || (found.size() == 1 && found[0] == '/'))
        return std::string();
    std::string root = found[0] == '/' ? found : std::string(working) + "/" + found;
    DIR *test = opendir(root.c_str());
    if (!test)
        return std::string();
    closedir(test);
    return root;
}

const Settings &TheSettings()
{
    Mods &mods = TheMods();
    if (!mods.settingsRead) {
        std::string root = ModloaderRoot();
        std::string contents;
        DIR *dir = root.empty() ? NULL : opendir(root.c_str());
        if (dir) {
            while (struct dirent *entry = readdir(dir)) {
                if (!strcasecmp(entry->d_name, "modloader.ini")) {
                    ReadAll(root + "/" + entry->d_name, contents);
                    break;
                }
            }
            closedir(dir);
        }
        mods.settings = modformats::ParseModloaderIni(contents);
        mods.settingsRead = true;
    }
    return mods.settings;
}

// v1.0.1: a file under a folder named like an archive (PC modloader's "gta3.img/" folders, whose files go into that
// .img): only its models, textures, collisions and animations belong there. Anything else in it (DBALL Z's
// gta3.img/vegeta/data/animgrp.dat, the Vegeta pack's own copy, beside the pack's data/animgrp.dat) is not a game
// file: PC modloader's std.img leaves it alone, so here it gets no game path and no file name match either
bool InsideImageFolder(const std::string &normalRel)
{
    size_t start = 0;
    for (;;) {
        size_t end = normalRel.find('/', start);
        if (end == std::string::npos)
            return false;  // the last component is the file itself
        std::string part = normalRel.substr(start, end - start);
        if (part.size() > 4 && part.compare(part.size() - 4, 4, ".img") == 0)
            return true;
        start = end + 1;
    }
}

// v1.0.1: a pack that is a whole modloader folder itself (modloader/DBALL Z/modloader/DBALL Z/...: the archive's
// own layout copied in as it was). The files are still the outer pack's, by their game folders; this only says so
bool NestedModloader(const std::string &normalRel)
{
    size_t slash = normalRel.find('/');
    return slash != std::string::npos && normalRel.find("/modloader/", slash) != std::string::npos;
}

// "MyMod/data/handling.cfg" -> "mymod"; "infernus.dff" -> "infernus"
std::string ModNameOf(const std::string &relative)
{
    size_t slash = relative.find('/');
    if (slash != std::string::npos)
        return LowerText(relative.substr(0, slash));
    std::string name = relative;
    size_t dot = name.rfind('.');
    if (dot != std::string::npos)
        name.erase(dot);
    return LowerText(name);
}

void SetText(const std::string &key, const std::string &value)
{
    Mods &mods = TheMods();
    mods.textStore.push_back(value);
    mods.text[key] = mods.textStore.back().c_str();
}

std::string TextKey(const char *key)
{
    std::string result;
    for (size_t i = 0; key[i] && i < 64; i++)
        result += key[i] >= 'a' && key[i] <= 'z' ? (char)(key[i] - 'a' + 'A') : key[i];
    return result;
}

// Returns the number of entries read
int LoadFxt(const std::string &path)
{
    std::string contents;
    if (!ReadAll(path, contents)) {
        fprintf(stderr, "modloader: cannot read %s: %s\n", path.c_str(), strerror(errno));
        return 0;
    }
    std::vector<std::pair<std::string, std::string> > entries = modformats::ParseFxt(contents);
    for (size_t i = 0; i < entries.size(); i++)
        SetText(entries[i].first, entries[i].second);
    return (int)entries.size();
}

// The .fxt files of a folder, in name order
void LoadFxtFolder(const std::string &folder, int &files, int &entries)
{
    std::vector<std::string> found;
    CollectFiles(folder, found);
    std::sort(found.begin(), found.end(), PathBefore);
    for (size_t i = 0; i < found.size(); i++) {
        std::string lower = Normalise(found[i]);
        if (lower.size() > 4 && lower.compare(lower.size() - 4, 4, ".fxt") == 0) {
            entries += LoadFxt(found[i]);
            files++;
        }
    }
}

std::string SfxKey(const std::string &archive, int bank, int sound)
{
    char numbers[32];
    snprintf(numbers, sizeof(numbers), "/%d/%d", bank, sound);
    return LowerText(archive) + numbers;
}

struct ModFile
{
    int priority;
    std::string path;
};

bool ModFileBefore(const ModFile &a, const ModFile &b)
{
    if (a.priority != b.priority)
        return a.priority < b.priority;
    return PathBefore(a.path, b.path);
}

}  // namespace

const char *PortModLoaderPlugin(int index)
{
    const std::vector<std::string> &paths = TheMods().nativeCandidates;
    return index >= 0 && (size_t)index < paths.size() ? paths[index].c_str() : NULL;
}

const char *PortModLoaderLua(int index)
{
    const std::vector<std::string> &paths = TheMods().luaCandidates;
    return index >= 0 && (size_t)index < paths.size() ? paths[index].c_str() : NULL;
}

bool PortModLoaderLuaFileAllowed(const char *relativeInPack)
{
    return !TheSettings().FileIgnored(relativeInPack);
}

void PortModLoaderInitialise()
{
    Mods &mods = TheMods();
    mods.nativeCandidates.clear();
    mods.luaCandidates.clear();
    mods.byPath.clear();
    mods.byBase.clear();
    mods.models.clear();
    mods.merge.clear();
    mods.image.clear();
    mods.settingsRead = false;
    mods.text.clear();
    mods.textStore.clear();
    mods.sfx.clear();
    mods.ready = false;

    char working[4096];
    if (!getcwd(working, sizeof(working))) {
        fprintf(stderr, "modloader: cannot read the working folder: %s\n", strerror(errno));
        return;
    }
    std::string base(working);

    // CLEO's own text first, so an enabled mod's cleo_text wins over it
    int textFiles = 0, textEntries = 0;
    std::string cleo = ResolvePath("CLEO/CLEO_TEXT");
    if (!cleo.empty())
        LoadFxtFolder(cleo[0] == '/' ? cleo : base + "/" + cleo, textFiles, textEntries);

    std::string root = ModloaderRoot();
    if (root.empty()) {
        if (textFiles)
            fprintf(stderr, "modloader: %d text entries from %d .fxt files\n", textEntries, textFiles);
        mods.ready = true;
        return;
    }

    const Settings &settings = TheSettings();
    for (size_t i = 0; i < settings.unsupported.size(); i++)
        fprintf(stderr, "modloader: modloader.ini: %s is not supported, ignored\n", settings.unsupported[i].c_str());

    std::vector<std::string> collected;
    CollectFiles(root, collected);
    std::vector<ModFile> files;
    std::set<std::string> ignoredNames, enabledNames;
    bool spbuInstalled = false;
    const bool spbuEnabled = settings.Enabled("spbu + sholat");
    if (!spbuEnabled) {
        for (size_t i=0; i<collected.size(); ++i) {
            if (ModNameOf(collected[i].substr(root.size()+1)) == "spbu + sholat") {
                spbuInstalled = true;
                break;
            }
        }
        if (spbuInstalled)
            fprintf(stderr, "modloader: SPBU off, also excluding Important Files/Mushala di SPBU/\n");
    }
    for (size_t i = 0; i < collected.size(); i++) {
        std::string rel = collected[i].substr(root.size() + 1);
        // PC modloader's own folders (.data, .profiles) and its ini
        if (rel[0] == '.' || LowerText(rel) == "modloader.ini")
            continue;
        // a note, a log or a backup at the root ("how to install mods.txt", modloader.log) is not a mod
        if (RootNoteFile(rel))
            continue;
        std::string mod = ModNameOf(rel);
        if (spbuInstalled && port_modloader_policy::HiddenSpbuCopy(LowerText(rel), spbuInstalled, spbuEnabled))
            continue;
        if (!settings.Enabled(mod)) {
            ignoredNames.insert(mod);
            continue;
        }
        size_t slash = rel.find('/');
        if (settings.FileIgnored(slash == std::string::npos ? rel : rel.substr(slash + 1)))
            continue;
        enabledNames.insert(mod);
        ModFile file;
        file.priority = settings.PriorityOf(mod);
        file.path = collected[i];
        files.push_back(file);
    }
    std::sort(files.begin(), files.end(), ModFileBefore);

    for (std::set<std::string>::const_iterator it = enabledNames.begin(); it != enabledNames.end(); ++it)
        fprintf(stderr, "modloader: enabled: %s\n", it->c_str());
    if (!ignoredNames.empty()) {
        fprintf(stderr, "modloader: modloader.ini (profile %s) disables %d mod%s\n", settings.profile.c_str(),
                (int)ignoredNames.size(), ignoredNames.size() == 1 ? "" : "s");
        // v1.1.0 (55) P01 FIX 2: by name, so a report says which mod is off (V2507's sein: "disables 1 mod")
        int listed = 0;
        for (std::set<std::string>::const_iterator it = ignoredNames.begin(); it != ignoredNames.end() && listed < 32;
             ++it, ++listed)
            fprintf(stderr, "modloader: disabled: %s\n", it->c_str());
    }

    // v1.0.4 (v54): the standalone TXD rule (modloader_policy.h): an image packed before it is made again once;
    // v1.1.0 (55) P07: the signature itself is modloader_policy.h's PackSignature (host-tested, profile A->B->A)
    std::map<std::string, port_modloader_policy::TxdCandidates> txdCandidates;

    int plugins = 0, skippedInImages = 0;
    std::set<std::string> nestedMods;

    // v1.0.3: the packs' loose .ide / .ipl files and lines.txt (loose_data.h), by game-root relative path. The game
    // opens them where they are: PortModLoaderFile never diverts a modloader/ path
    std::string rootRel;
    if (root.size() > base.size() + 1 && root.compare(0, base.size() + 1, base + "/") == 0)
        rootRel = root.substr(base.size() + 1);
    std::vector<port_loose_data::Pack> loosePacks;
    std::map<std::string, size_t> loosePackIndex;
    std::map<std::string, std::string> looseKnown;  // normal game-root relative path -> as on disk
    for (size_t i = 0; i < files.size(); i++) {
        std::string rel = files[i].path.substr(root.size() + 1);
        std::string name = BaseName(files[i].path);
        std::string lower = Normalise(name);

        if (lower.size() >= 4 && lower.compare(lower.size() - 4, 4, ".lua") == 0) {
            // No automatic execution of lib/, resource/, backups or arbitrary nested scripts.
            const size_t first = rel.find('/');
            if (first != std::string::npos && lower[0] != '.' &&
                (first == rel.rfind('/') || LowerText(rel.substr(first, rel.rfind('/') - first)) == "/moonloader"))
                mods.luaCandidates.push_back(files[i].path);
            continue;
        }

        if ((lower.size() >= 4 && lower.compare(lower.size()-4,4,".asi") == 0) ||
            (lower.size() >= 3 && lower.compare(lower.size()-3,3,".so") == 0)) {
            // Pack root or one folder underneath it, matching PluginScanner.
            // Don't interpret binaries inside model archives as plugins.
            if (!rootRel.empty() && rel.find('/') != std::string::npos &&
                std::count(rel.begin(),rel.end(),'/') <= 2 && rel.find("/.") == std::string::npos &&
                Normalise(rel).find(".img/") == std::string::npos)
                mods.nativeCandidates.push_back(rootRel + "/" + rel);
            continue;
        }
        if (PluginFile(lower)) {
            plugins++;
            continue;
        }

        // a bank mod's sound and a mod's text are read here, not opened by the game
        std::string archive;
        int bank = 0, sound = 0;
        if (modformats::BankSoundPath(Normalise(rel), archive, bank, sound)) {
            mods.sfx[SfxKey(archive, bank, sound)].path = files[i].path;
            continue;
        }
        std::string normal = Normalise(rel);
        if (normal.find("/cleo_text/") != std::string::npos && lower.size() > 4 &&
            lower.compare(lower.size() - 4, 4, ".fxt") == 0) {
            textEntries += LoadFxt(files[i].path);
            textFiles++;
            continue;
        }

        if (NestedModloader(normal) && nestedMods.insert(ModNameOf(rel)).second)
            fprintf(stderr, "modloader: %s holds a modloader/ folder of its own: read as one pack\n",
                    ModNameOf(rel).c_str());
        if (InsideImageFolder(normal) && !ArchiveFile(lower) && lower != "animgrp.dat") {
            if (skippedInImages++ < 16)
                fprintf(stderr, "modloader: %s is inside an .img folder and not a model: not a game file\n",
                        rel.c_str());
            continue;
        }
        // v1.0.3 (v52): animgrp.dat placed inside an .img folder (e.g. DBALL Z/gta3.img/vegeta/data/animgrp.dat)
        // participates in block-level merging without replacing any base entries
        if (InsideImageFolder(normal) && lower == "animgrp.dat") {
            mods.merge["data/animgrp.dat"].push_back(files[i].path);
            continue;
        }
        if (!rootRel.empty()) {
            std::string onDisk = rootRel + "/" + rel;
            std::string kind = port_loose_data::KindOf(lower);
            bool linesTxt = lower == "lines.txt" && rel.find('/') != std::string::npos;
            if (!kind.empty() || linesTxt) {
                std::string pack = ModNameOf(rel);
                std::map<std::string, size_t>::iterator at = loosePackIndex.find(pack);
                if (at == loosePackIndex.end()) {
                    at = loosePackIndex.insert(std::make_pair(pack, loosePacks.size())).first;
                    loosePacks.push_back(port_loose_data::Pack());
                }
                port_loose_data::Pack &entry = loosePacks[at->second];
                if (linesTxt) {
                    ReadLines(files[i].path, entry.linesTxt);
                    entry.folder = onDisk.substr(0, onDisk.rfind('/'));
                } else {
                    looseKnown[port_loose_data::NormalPath(onDisk)] = onDisk;
                    // a binary IPL is streamed out of modloader.img; a file in an .img folder is that image's
                    if (!InsideImageFolder(normal) && !(kind == "ipl" && IsBinaryIpl(files[i].path)))
                        entry.looseFiles.push_back(onDisk);
                }
            }
        }
        std::string gamePath = GamePathOf(rel);
        if (gamePath.empty()) {
            // a mod's own layout isn't the game's: a data file at the mod's
            // root is the game's data file, which PC modloader also accepts
            std::string dataPath = "data/" + lower;
            if (MergeableFile(dataPath))
                gamePath = dataPath;
        }
        if (!gamePath.empty()) {
            mods.byPath[gamePath] = files[i].path;
            if (MergeableFile(gamePath))
                mods.merge[gamePath].push_back(files[i].path);
        }
        // a mod's own layout isn't the game's: match the file name too, as PC
        // modloader does for the folders that don't mirror the game's
        mods.byBase[lower] = files[i].path;
        bool packable = Packable(lower, files[i].path);
        if (packable)
            mods.models[lower] = files[i].path;
        port_modloader_policy::NoteTxdCandidate(txdCandidates, lower, files[i].path, gamePath,
                                                InsideImageFolder(normal), packable);
    }
    {
        // v1.0.4 (v54): a TXD of an .img folder and one of models/txd under one name: the first is streamed, the second
        // is the file name match (modloader_policy.h)
        std::map<std::string, std::string> settled;
        port_modloader_policy::ApplyTxdConflicts(txdCandidates, mods.models, mods.byBase, &settled);
        for (std::map<std::string, std::string>::const_iterator it = settled.begin(); it != settled.end(); ++it)
            fprintf(stderr, "modloader: %s: the .img folder's file is the streamed TXD, models/txd's the dictionary "
                    "loaded by its path (%s)\n", it->first.c_str(), it->second.c_str());
    }

    // the image is made again only when what goes into it changes
    std::vector<port_modloader_policy::PackedFile> packed;
    for (std::map<std::string, std::string>::const_iterator it = mods.models.begin(); it != mods.models.end(); ++it) {
        struct stat info;
        if (stat(it->second.c_str(), &info) != 0)
            continue;
        port_modloader_policy::PackedFile file;
        file.name = it->first;
        file.path = it->second;
        file.size = (unsigned long long)info.st_size;
        file.mtime = (unsigned long long)info.st_mtime;
        packed.push_back(file);
    }
    unsigned long long signature = port_modloader_policy::PackSignature(port_modloader_policy::kPackPolicyVersion,
                                                                        packed);

    if (textFiles)
        fprintf(stderr, "modloader: %d text entries from %d .fxt files\n", textEntries, textFiles);
    if (skippedInImages > 16)
        fprintf(stderr, "modloader: %d files inside .img folders are not models: not game files\n", skippedInImages);
    if (!mods.sfx.empty()) {
        std::set<std::string> banks;
        for (std::map<std::string, SfxOverride>::const_iterator it = mods.sfx.begin(); it != mods.sfx.end(); ++it)
            banks.insert(it->first.substr(0, it->first.rfind('/')));
        fprintf(stderr, "modloader: %d sound overrides in %d banks\n", (int)mods.sfx.size(), (int)banks.size());
    }

    char stamp[64];
    snprintf(stamp, sizeof(stamp), "%016llx", signature);
    std::string signatureText(stamp);

    std::string modelsFolder = ResolvePath("models");
    if (modelsFolder.empty() || modelsFolder == "models")
        modelsFolder = base + "/models";
    else if (modelsFolder[0] != '/')
        modelsFolder = base + "/" + modelsFolder;
    std::string primary = modelsFolder + "/modloader.img";

    // data files a mod ships only lines of: merge them into the game's file and
    // hand the game the merged copy (PC modloader's std.data)
    int merged = 0;
    std::vector<std::string> looseLines;
    if (!loosePacks.empty()) {
        port_loose_data::Loaded loaded;
        const char *const datFiles[] = {"data/default.dat", "data/gta.dat"};
        for (size_t d = 0; d < 2; d++) {
            std::vector<std::string> datLines;
            ReadLines(AbsolutePath(base, ResolvePath(datFiles[d])), datLines);
            loaded.Add(datLines);
        }
        // a mod's own gta.dat lines are loaded already too
        std::map<std::string, std::vector<std::string> >::const_iterator modDat = mods.merge.find("data/gta.dat");
        for (size_t m = 0; modDat != mods.merge.end() && m < modDat->second.size(); m++) {
            std::vector<std::string> datLines;
            ReadLines(modDat->second[m], datLines);
            loaded.Add(datLines);
        }
        // a lines.txt entry may name a game file outside modloader/ (any case, as gta.dat does)
        for (size_t p = 0; p < loosePacks.size(); p++)
            for (size_t l = 0; l < loosePacks[p].linesTxt.size(); l++) {
                std::string directive, path;
                if (!port_loose_data::ParseDataLine(loosePacks[p].linesTxt[l], directive, path))
                    continue;
                std::string normal = port_loose_data::NormalPath(path);
                if (normal.compare(0, 10, "modloader/") == 0 || looseKnown.count(normal))
                    continue;
                std::string onDisk = ResolvePath(normal.c_str());
                struct stat info;
                if (!onDisk.empty() && stat(AbsolutePath(base, onDisk).c_str(), &info) == 0 && S_ISREG(info.st_mode))
                    looseKnown[normal] = path;
            }
        port_loose_data::Plan plan = port_loose_data::PlanLooseData(loosePacks, loaded, looseKnown);
        looseLines = plan.lines;
        if (plan.ides || plan.ipls || plan.missing || plan.unfit)
            fprintf(stderr,
                    "modloader: loose data: %d .ide and %d .ipl added to gta.dat (%d already listed, %d replace a game "
                    "file, %d lines.txt entr%s for no file, %d paths too long or with a comma)\n",
                    plan.ides, plan.ipls, plan.duplicates, plan.replacements, plan.missing,
                    plan.missing == 1 ? "y" : "ies", plan.unfit);
        for (size_t l = 0; l < looseLines.size() && l < 16; l++)
            fprintf(stderr, "modloader:   %s\n", looseLines[l].c_str());
        if (!looseLines.empty())
            mods.merge["data/gta.dat"];  // merged even when no pack ships a gta.dat
    }
    if (!mods.merge.empty()) {
        std::string dataFolder = modelsFolder + "/modloader_data";
        for (std::map<std::string, std::vector<std::string> >::iterator it = mods.merge.begin();
             it != mods.merge.end(); ++it) {
            std::string path;
            static const std::vector<std::string> none;
            if (MergeDataFile(base, it->first, it->second, dataFolder, path,
                              it->first == "data/gta.dat" ? looseLines : none)) {
                mods.byPath[it->first] = path;
                merged++;
            } else {
                // no mod line differed: the game's own file is already right,
                // and a partial mod file must not replace it
                mods.byPath.erase(it->first);
            }
        }
    }

    if (mods.models.empty()) {
        // a previous start's image must not keep loading mods the player removed
        RemoveOldImage(primary);
        mods.ready = true;
        if (!files.empty())
            fprintf(stderr, "modloader: %d files, %d data file%s merged, no models to pack\n",
                    (int)files.size(), merged, merged == 1 ? "" : "s");
        if (plugins > 0)
            fprintf(stderr, "modloader: %d PC .asi/CLEO plugin%s skipped (x86 Windows code cannot run on arm64)\n",
                    plugins, plugins == 1 ? "" : "s");
        return;
    }

    // The image is registered as "MODELS\\MODLOADER.IMG": CStreamingFile's name
    // holds 40 characters, so it has to live in the game's folder, relative (an
    // absolute path in the user folder would overflow it).
    if (StampMatches(primary, signatureText)) {
        mods.image = "MODELS\\MODLOADER.IMG";
        fprintf(stderr, "modloader: %s is up to date, not repacked\n", primary.c_str());
    } else if (WriteImage(primary, mods.models)) {
        mods.image = "MODELS\\MODLOADER.IMG";
        if (!WriteStamp(primary, signatureText))
            fprintf(stderr, "modloader: cannot write %s.stamp: the image is made again next start\n", primary.c_str());
    } else {
        fprintf(stderr, "modloader: cannot write %s: loose models are not loaded\n", primary.c_str());
    }

    mods.ready = true;
    fprintf(stderr, "modloader: %d files, %d models, %d data file%s merged%s%s\n", (int)files.size(),
            (int)mods.models.size(), merged, merged == 1 ? "" : "s",
            mods.image.empty() ? "" : ", image ", mods.image.empty() ? "" : mods.image.c_str());
    if (plugins > 0)
        fprintf(stderr, "modloader: %d PC .asi/CLEO plugin%s skipped (x86 Windows code cannot run on arm64)\n", plugins,
                plugins == 1 ? "" : "s");
}

extern "C" const char *PortModLoaderImageName()
{
    Mods &mods = TheMods();
    return mods.ready && !mods.image.empty() ? mods.image.c_str() : NULL;
}

const char *PortModLoaderFile(const char *path)
{
    Mods &mods = TheMods();
    if (!mods.ready || !path || !*path)
        return NULL;

    std::string key = Normalise(path);
    if (key.size() >= 10 && key.compare(0, 10, "modloader/") == 0)
        return NULL;
    // the image the scan itself writes is never a mod's replacement
    if (key == "models/modloader.img")
        return NULL;
    if (key.compare(0, 21, "models/modloader_data") == 0)
        return NULL;
    if (!mods.image.empty() && key == Normalise(mods.image))
        return NULL;

    // a merged data file: only the merged copy, never a mod's partial file
    if (MergeableFile(key)) {
        std::map<std::string, std::string>::const_iterator merged = mods.byPath.find(key);
        return merged != mods.byPath.end() ? merged->second.c_str() : NULL;
    }

    std::map<std::string, std::string>::const_iterator it = mods.byPath.find(key);
    if (it != mods.byPath.end())
        return it->second.c_str();

    std::string name = BaseName(key);
    it = mods.byBase.find(name);
    if (it != mods.byBase.end())
        return it->second.c_str();
    return NULL;
}

extern "C" int PortModLoaderIsModEnabled(const char *modFolder)
{
    return modFolder && TheSettings().Enabled(modFolder) ? 1 : 0;
}

// ---- the in-game PENGATURAN MOD screen ---------------------------------------------------------------------------
// Unlike the rest of this file these read the disk again on each refresh: a pack folder dropped in, or a change the
// launcher made, shows at once. What the running game loaded does not change until the restart that applies them.

namespace {

struct PackList {
    std::string root;     // modloader/, "" without one
    std::string iniName;  // modloader.ini as it is on disk, or the name a new one gets
    std::vector<std::string> names;
    std::vector<unsigned char> enabled;
};

PackList &ThePacks()
{
    static PackList packs;
    return packs;
}

bool LessNoCase(const std::string &a, const std::string &b)
{
    return modformats::Lower(a) < modformats::Lower(b);
}

std::string ReadPackIni(const PackList &packs)
{
    std::string contents;
    if (!packs.root.empty())
        ReadAll(packs.root + "/" + packs.iniName, contents);
    return contents;
}

}  // namespace

extern "C" int PortModPacksRefresh()
{
    PackList &packs = ThePacks();
    packs.root = ModloaderRoot();
    packs.iniName = "modloader.ini";
    packs.names.clear();
    packs.enabled.clear();
    DIR *dir = packs.root.empty() ? NULL : opendir(packs.root.c_str());
    if (!dir)
        return 0;
    while (struct dirent *entry = readdir(dir)) {
        if (entry->d_name[0] == '.')
            continue;
        std::string path = packs.root + "/" + entry->d_name;
        struct stat info;
        if (stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode))
            packs.names.push_back(entry->d_name);
        else if (!strcasecmp(entry->d_name, "modloader.ini"))
            packs.iniName = entry->d_name;
    }
    closedir(dir);
    // GameFolder.packNames: String.CASE_INSENSITIVE_ORDER
    std::stable_sort(packs.names.begin(), packs.names.end(), LessNoCase);
    modformats::Settings settings = modformats::ParseModloaderIni(ReadPackIni(packs));
    for (size_t i = 0; i < packs.names.size(); i++)
        packs.enabled.push_back(settings.Enabled(packs.names[i]) ? 1 : 0);
    return (int)packs.names.size();
}

extern "C" int PortModPackCount()
{
    return (int)ThePacks().names.size();
}

extern "C" const char *PortModPackName(int index)
{
    PackList &packs = ThePacks();
    return index >= 0 && index < (int)packs.names.size() ? packs.names[index].c_str() : "";
}

extern "C" int PortModPackEnabled(int index)
{
    PackList &packs = ThePacks();
    return index >= 0 && index < (int)packs.enabled.size() ? packs.enabled[index] : 0;
}

extern "C" int PortModPacksApply(const unsigned char *wanted, int count)
{
    PackList &packs = ThePacks();
    if (packs.root.empty() || count != (int)packs.names.size())
        return -1;
    std::string contents = ReadPackIni(packs);
    modformats::Settings settings = modformats::ParseModloaderIni(contents);
    bool changed = false;
    // one pack at a time, as the launcher's switches write it
    for (int i = 0; i < count; i++) {
        bool on = wanted[i] != 0;
        if (on != settings.Enabled(packs.names[i])) {
            contents = modformats::SetModEnabled(contents, packs.names, packs.names[i], on);
            settings = modformats::ParseModloaderIni(contents);
            changed = true;
        }
    }
    if (!changed)
        return 0;
    std::string path = packs.root + "/" + packs.iniName, temporary = path + ".tmp";
    FILE *file = fopen(temporary.c_str(), "wb");
    if (!file)
        return -1;
    bool written = fwrite(contents.data(), 1, contents.size(), file) == contents.size();
    written = fflush(file) == 0 && written;
    written = fsync(fileno(file)) == 0 && written;
    fclose(file);
    if (!written || rename(temporary.c_str(), path.c_str()) != 0) {
        fprintf(stderr, "modloader: could not write %s: %s\n", path.c_str(), strerror(errno));
        unlink(temporary.c_str());
        return -1;
    }
    fprintf(stderr, "modloader: PENGATURAN MOD wrote %s\n", path.c_str());
    for (int i = 0; i < count; i++)
        packs.enabled[i] = wanted[i] ? 1 : 0;
    return 1;
}

extern "C" const char *PortModLoaderText(const char *key)
{
    Mods &mods = TheMods();
    if (!key || mods.text.empty())
        return NULL;
    std::map<std::string, const char *>::const_iterator it = mods.text.find(TextKey(key));
    return it != mods.text.end() ? it->second : NULL;
}

extern "C" void PortModLoaderSetText(const char *key, const char *value)
{
    if (key && *key && value)
        SetText(TextKey(key), std::string(value).substr(0, modformats::kMaxFxtText));
}

extern "C" void PortModLoaderRemoveText(const char *key)
{
    if (key)
        TheMods().text.erase(TextKey(key));
}

extern "C" const void *PortModLoaderSound(const char *archive, int bank, int sound, unsigned int *numBytes,
                                          unsigned short *frequency)
{
    Mods &mods = TheMods();
    if (mods.sfx.empty() || !archive)
        return NULL;
    std::map<std::string, SfxOverride>::iterator it = mods.sfx.find(SfxKey(archive, bank, sound));
    if (it == mods.sfx.end() || it->second.failed)
        return NULL;
    SfxOverride &entry = it->second;
    if (!entry.decoded) {
        std::string contents;
        const char *why = "cannot be read";
        if (!ReadAll(entry.path, contents) ||
            !modformats::DecodeWav((const unsigned char *)contents.data(), contents.size(), entry.sound, why)) {
            fprintf(stderr, "modloader: %s: %s, the game's sound is used\n", entry.path.c_str(), why);
            entry.failed = true;
            return NULL;
        }
        entry.decoded = true;
    }
    *numBytes = (unsigned int)(entry.sound.samples.size() * sizeof(int16_t));
    *frequency = entry.sound.rate;
    return &entry.sound.samples[0];
}

extern "C" int PortModLoaderHasSounds()
{
    return TheMods().sfx.empty() ? 0 : 1;
}
