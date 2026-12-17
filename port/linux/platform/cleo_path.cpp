// See cleo_path.h.
#include "cleo_path.h"

#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>

#include <unordered_map>
#include <vector>

// win32.cpp: backslashes to slashes, each component matched without case
std::string ResolvePath(const char *path);

namespace {

// The name's components, without "." and empty ones; false for one that could
// leave the folder it is joined to.
bool Split(const char *name, std::vector<std::string> &parts)
{
    if (!name || !*name || name[0] == '/' || name[0] == '\\' || (name[1] == ':'))
        return false;
    std::string part;
    for (const char *p = name;; p++)
    {
        if (*p && *p != '/' && *p != '\\')
        {
            part += *p;
            continue;
        }
        if (part == "..")
            return false;
        if (!part.empty() && part != ".")
            parts.push_back(part);
        part.clear();
        if (!*p)
            break;
    }
    return !parts.empty();
}

std::string Join(const std::string &folder, const std::vector<std::string> &parts, size_t first = 0)
{
    std::string out = folder;
    for (size_t i = first; i < parts.size(); i++)
    {
        if (!out.empty() && out[out.size() - 1] != '/')
            out += '/';
        out += parts[i];
    }
    return out;
}

bool Exists(const std::string &path)
{
    struct stat info;
    return stat(path.c_str(), &info) == 0;
}

// The CLEO folder of a script that belongs to a modloader pack, else ""
std::string PackCleoFolder(const std::string &scriptFolder)
{
    std::vector<std::string> parts;
    std::string folder = scriptFolder;
    bool inPack = false;
    size_t start = 0, cleoEnd = std::string::npos;
    while (start <= folder.size())
    {
        size_t end = folder.find('/', start);
        if (end == std::string::npos)
            end = folder.size();
        std::string part = folder.substr(start, end - start);
        if (strcasecmp(part.c_str(), "modloader") == 0)
            inPack = true;
        else if (inPack && strcasecmp(part.c_str(), "cleo") == 0)
            cleoEnd = end;
        start = end + 1;
    }
    return cleoEnd == std::string::npos ? std::string() : folder.substr(0, cleoEnd);
}

// An audio stream's file name (CLEO's 0AAC/0AC1 take MP3, WAV and OGG)
bool IsSoundName(const std::string &name)
{
    size_t dot = name.rfind('.');
    if (dot == std::string::npos)
        return false;
    const char *ext = name.c_str() + dot + 1;
    return strcasecmp(ext, "mp3") == 0 || strcasecmp(ext, "wav") == 0 || strcasecmp(ext, "ogg") == 0;
}

// name (any case) in one of folder's immediate subfolders, the first in directory order whose name matches
bool FindInSubfolders(const std::string &folder, const std::string &name, std::string &out)
{
    DIR *dir = opendir(folder.c_str());
    if (!dir)
        return false;
    bool found = false;
    while (struct dirent *sub = readdir(dir))
    {
        if (sub->d_name[0] == '.')
            continue;
        std::string subPath = folder + "/" + sub->d_name;
        struct stat info;
        if (stat(subPath.c_str(), &info) != 0 || !S_ISDIR(info.st_mode))
            continue;
        DIR *inner = opendir(subPath.c_str());
        if (!inner)
            continue;
        while (struct dirent *file = readdir(inner))
        {
            if (strcasecmp(file->d_name, name.c_str()) == 0)
            {
                out = subPath + "/" + file->d_name;
                found = true;
                break;
            }
        }
        closedir(inner);
        if (found)
            break;
    }
    closedir(dir);
    return found;
}

std::string UserDir()
{
    const char *user = getenv("GTASA_USER_DIR");
    return user && *user ? std::string(user) : std::string("user");
}

}  // namespace

std::string PortCleoNumberDir(int number)
{
    return number ? UserDir() : std::string();
}

bool PortCleoNamedDir(const std::string &currentDir, const char *name, std::string &out)
{
    // a script may name the game's or the user's folder itself
    if (!name || !*name || strcmp(name, ".") == 0)
    {
        out.clear();
        return true;
    }
    std::vector<std::string> parts;
    if (!Split(name, parts))
        return false;
    out = Join(currentDir, parts);
    return true;
}

namespace {

// The resolution itself: up to four ResolvePath walks, each a directory scan per component on Android's FUSE
// storage. exists: the path it gives names something now
bool ResolveUncached(const std::string &currentDir, const std::string &scriptFolder, const std::vector<std::string> &parts,
                     bool write, std::string &out, bool &exists)
{
    bool game = currentDir.empty();
    std::string first = ResolvePath(Join(currentDir, parts).c_str());

    // PC modloader gives a pack's scripts the pack's own CLEO folder
    if (game && parts.size() > 1 && strcasecmp(parts[0].c_str(), "cleo") == 0)
    {
        std::string pack = PackCleoFolder(scriptFolder);
        if (!pack.empty())
        {
            std::string candidate = ResolvePath(Join(pack, parts, 1).c_str());
            if (Exists(candidate))
            {
                out = candidate;
                exists = true;
                return true;
            }
        }
    }

    bool firstExists = Exists(first);
    if (!write && game && !firstExists)
    {
        std::string candidate = ResolvePath(Join("CLEO", parts).c_str());
        if (Exists(candidate))
        {
            out = candidate;
            exists = true;
            return true;
        }
        if (!scriptFolder.empty())
        {
            candidate = ResolvePath(Join(scriptFolder, parts).c_str());
            if (Exists(candidate))
            {
                out = candidate;
                exists = true;
                return true;
            }
        }
        // v1.0.1: a name relative to the script's modloader pack's cleo folder (CLEO's own folder on PC, where
        // modloader puts the pack's cleo/): a script in a subfolder of it names its siblings from the top, DBALL Z's
        // cleo/DBall/Goku/AURA/GOKUAA_S.GOKU starting "DBALL\GOKU\SMOKE\GOKUA_S.GOKU"
        if (!scriptFolder.empty())
        {
            std::string pack = PackCleoFolder(scriptFolder);
            if (!pack.empty() && pack != scriptFolder)
            {
                candidate = ResolvePath(Join(pack, parts).c_str());
                if (Exists(candidate))
                {
                    out = candidate;
                    exists = true;
                    return true;
                }
            }
        }
        // Phase 7E: a pack's sound under another folder of its own cleo/ than the one its scripts name. Madara Uchia
        // Jutsu Pack's scripts load CLEO\IVKYO\COMIENZO.MP3 and CLEO\IVKYO\GOLPE4.MP3 while the pack ships them in
        // cleo/madara/ (and no IVKYO folder at all, on PC too)
        if (parts.size() > 1 && strcasecmp(parts[0].c_str(), "cleo") == 0 && IsSoundName(parts.back()))
        {
            std::string pack = PackCleoFolder(scriptFolder);
            if (!pack.empty() && FindInSubfolders(ResolvePath(pack.c_str()), parts.back(), candidate))
            {
                out = candidate;
                exists = true;
                return true;
            }
        }
    }
    out = first;
    exists = firstExists;
    return true;
}

// Read lookups, found or not, for kCacheTtlNs. A script that polls 0AAB on a missing file every frame (Madara's
// Chibaku Tense on two MP3s the pack never shipped) cost about 17 ms a frame on MuMu in log 6 without this.
// Anything a script writes, makes, moves or deletes clears it all, and so does PortCleoReset.
struct CacheEntry
{
    std::string path;
    bool exists;
    unsigned long long expires;
};

const unsigned long long kCacheTtlNs = 4000000000ull;
const size_t kCacheMax = 512;

std::unordered_map<std::string, CacheEntry> gCache;
unsigned long long gCacheHits, gCacheMisses;

unsigned long long MonotonicNs()
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (unsigned long long)now.tv_sec * 1000000000ull + (unsigned long long)now.tv_nsec;
}

unsigned long long (*gClock)() = MonotonicNs;

std::string CacheKey(const std::string &currentDir, const std::string &scriptFolder, const std::vector<std::string> &parts)
{
    std::string key = currentDir;
    key += '\x1f';
    key += scriptFolder;
    key += '\x1f';
    for (size_t i = 0; i < parts.size(); i++)
    {
        if (i)
            key += '/';
        for (size_t c = 0; c < parts[i].size(); c++)
        {
            char ch = parts[i][c];
            key += (ch >= 'A' && ch <= 'Z') ? (char)(ch - 'A' + 'a') : ch;
        }
    }
    return key;
}

}  // namespace

bool PortCleoResolvePathEx(const std::string &currentDir, const std::string &scriptFolder, const char *name, bool write,
                           std::string &out, bool *exists)
{
    std::vector<std::string> parts;
    if (!Split(name, parts))
        return false;

    bool found = false;
    if (write)
    {
        // the file system is about to change: nothing cached may be trusted after this
        PortCleoPathCacheInvalidate();
        ResolveUncached(currentDir, scriptFolder, parts, true, out, found);
    }
    else
    {
        std::string key = CacheKey(currentDir, scriptFolder, parts);
        unsigned long long now = gClock();
        std::unordered_map<std::string, CacheEntry>::iterator it = gCache.find(key);
        if (it != gCache.end() && now < it->second.expires)
        {
            gCacheHits++;
            out = it->second.path;
            found = it->second.exists;
        }
        else
        {
            gCacheMisses++;
            ResolveUncached(currentDir, scriptFolder, parts, false, out, found);
            if (gCache.size() >= kCacheMax && it == gCache.end())
                gCache.clear();
            CacheEntry &entry = gCache[key];
            entry.path = out;
            entry.exists = found;
            entry.expires = now + kCacheTtlNs;
        }
    }
    if (exists)
        *exists = found;
    return true;
}

bool PortCleoResolvePath(const std::string &currentDir, const std::string &scriptFolder, const char *name, bool write,
                         std::string &out)
{
    return PortCleoResolvePathEx(currentDir, scriptFolder, name, write, out, NULL);
}

void PortCleoPathCacheInvalidate() { gCache.clear(); }

void PortCleoPathCacheStats(unsigned long long *hits, unsigned long long *misses, bool reset)
{
    if (hits)
        *hits = gCacheHits;
    if (misses)
        *misses = gCacheMisses;
    if (reset)
        gCacheHits = gCacheMisses = 0;
}

void PortCleoPathCacheSetClock(unsigned long long (*clock)())
{
    gClock = clock ? clock : MonotonicNs;
    gCache.clear();
}
