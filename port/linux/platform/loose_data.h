// v1.0.3: PC modloader's std.data loads a pack's loose .ide and .ipl files (and the IDE/IPL lines of a pack's
// lines.txt) even when the pack ships no gta.dat: Saitama's modloader/Saitama/void.ide defines model 3225, and
// without it every CREATE_OBJECT 3225 failed and the script went on to use the -1 handle (opcode 0750, SIGSEGV).
//
// This is the planning half, standard C++98 only so the host tests run it as it is: given the enabled packs' files
// (in load order) and the game's own gta.dat / default.dat lines, it lists the gta.dat lines to merge in. modloader.cpp
// feeds them to data_merge.h's MergeLines, which puts each IDE before the first IPL and each IPL before EXIT.
//
// Rules:
//  - a loose file whose name the game's gta.dat / default.dat already loads (LAe.ide, procobj.ide) replaces that file
//    (modloader.cpp's byBase / byPath): it is not loaded a second time;
//  - a binary (streamed) .ipl goes into modloader.img, not here; files inside a folder named like an .img belong to
//    that image;
//  - one path is loaded once, however many times lines.txt, the loose scan or a mod's gta.dat names it;
//  - a lines.txt entry for a file that does not exist (a typo) is dropped, never handed to the game (CFileMgr::OpenFile
//    of a missing IDE crashes LoadObjectTypes);
//  - LoadLevel copies an IPL line into char filename[64] and LoadObjectTypes an IDE path into char strFilename[255],
//    and LoadLine turns commas into spaces: a path that does not fit, or holds a comma, is skipped and counted.
#pragma once

#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace port_loose_data {

// "Models\\Foo.IDE" -> "models/foo.ide"; "./" at the front and trailing spaces/dots of each component dropped
inline std::string NormalPath(const std::string &path)
{
    std::string lowered;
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
    size_t start = 0;
    for (;;) {
        size_t end = lowered.find('/', start);
        std::string part = lowered.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (part != "." && part != "..")
            while (!part.empty() && ((unsigned char)part[part.size() - 1] <= ' ' || part[part.size() - 1] == '.'))
                part.erase(part.size() - 1);
        if (!part.empty()) {
            if (!result.empty())
                result += '/';
            result += part;
        }
        if (end == std::string::npos)
            break;
        start = end + 1;
    }
    return result;
}

inline std::string BaseOf(const std::string &normal)
{
    size_t slash = normal.rfind('/');
    return slash == std::string::npos ? normal : normal.substr(slash + 1);
}

inline std::string Trim(const std::string &text)
{
    size_t start = 0, end = text.size();
    while (start < end && (unsigned char)text[start] <= ' ')
        start++;
    while (end > start && (unsigned char)text[end - 1] <= ' ')
        end--;
    return text.substr(start, end - start);
}

// "ide", "ipl" or "" by the file's extension (any case)
inline std::string KindOf(const std::string &path)
{
    std::string normal = NormalPath(path);
    if (normal.size() > 4 && normal[normal.size() - 4] == '.') {
        std::string ext = normal.substr(normal.size() - 3);
        if (ext == "ide" || ext == "ipl")
            return ext;
    }
    return std::string();
}

// A gta.dat-style line split into its directive (lower case) and path; false for a comment, a blank or another
// directive
inline bool ParseDataLine(const std::string &line, std::string &directive, std::string &path)
{
    std::string text = Trim(line);
    if (text.empty() || text[0] == '#' || text[0] == ';')
        return false;
    size_t end = 0;
    while (end < text.size() && (unsigned char)text[end] > ' ')
        end++;
    std::string word = text.substr(0, end);
    for (size_t i = 0; i < word.size(); i++)
        if (word[i] >= 'A' && word[i] <= 'Z')
            word[i] = (char)(word[i] - 'A' + 'a');
    if (word != "ide" && word != "ipl")
        return false;
    directive = word;
    path = Trim(text.substr(end));
    return !path.empty();
}

// What the game already loads: the normal paths and the base names of its gta.dat / default.dat IDE and IPL lines
struct Loaded {
    std::set<std::string> paths;
    std::set<std::string> names;

    void Add(const std::vector<std::string> &datLines)
    {
        for (size_t i = 0; i < datLines.size(); i++) {
            std::string directive, path;
            if (!ParseDataLine(datLines[i], directive, path))
                continue;
            std::string normal = NormalPath(path);
            paths.insert(normal);
            names.insert(BaseOf(normal));
        }
    }
};

// One enabled pack's input
struct Pack {
    // the pack's .ide / .ipl files, game-root relative as on disk ("modloader/Saitama/void.ide"), in load order;
    // the caller leaves out binary IPLs and files inside .img folders
    std::vector<std::string> looseFiles;
    // its lines.txt lines (all of them; only IDE/IPL lines are read), and the pack's game-root relative folder
    // ("modloader/Saitama"), for an entry written relative to the pack
    std::vector<std::string> linesTxt;
    std::string folder;
};

struct Plan {
    std::vector<std::string> lines;  // "IDE modloader\\Saitama\\void.ide", every IDE before every IPL
    int ides, ipls;
    int replacements;  // loose files that replace a game file of the same name
    int duplicates;    // a path named twice
    int missing;       // lines.txt entries for no file
    int unfit;         // paths too long for LoadLevel's buffers, or with a comma

    Plan() : ides(0), ipls(0), replacements(0), duplicates(0), missing(0), unfit(0) {}
};

const size_t kMaxIplPath = 60;   // LoadLevel: char filename[64] (strcpy of the line past "IPL ")
const size_t kMaxIdePath = 240;  // LoadObjectTypes: char strFilename[255]

inline std::string GamePathText(const std::string &path)
{
    std::string text = path;
    for (size_t i = 0; i < text.size(); i++)
        if (text[i] == '/')
            text[i] = '\\';
    return text;
}

// files: every file the game can open by a path, normal path -> path as on disk (game-root relative). A lines.txt
// entry is found in it as written (game-root relative, PC style) or relative to its pack's folder.
inline Plan PlanLooseData(const std::vector<Pack> &packs, const Loaded &game,
                          const std::map<std::string, std::string> &files)
{
    Plan plan;
    std::set<std::string> taken(game.paths);
    std::vector<std::string> ides, ipls;

    for (size_t p = 0; p < packs.size(); p++) {
        const Pack &pack = packs[p];
        std::vector<std::pair<std::string, bool> > wanted;  // (path as on disk, from lines.txt)
        for (size_t i = 0; i < pack.linesTxt.size(); i++) {
            std::string directive, path;
            if (!ParseDataLine(pack.linesTxt[i], directive, path))
                continue;
            if (KindOf(path) != directive) {
                plan.missing++;
                continue;
            }
            std::map<std::string, std::string>::const_iterator found = files.find(NormalPath(path));
            if (found == files.end() && !pack.folder.empty())
                found = files.find(NormalPath(pack.folder + "/" + path));
            if (found == files.end()) {
                plan.missing++;
                continue;
            }
            wanted.push_back(std::make_pair(found->second, true));
        }
        for (size_t i = 0; i < pack.looseFiles.size(); i++)
            wanted.push_back(std::make_pair(pack.looseFiles[i], false));

        for (size_t i = 0; i < wanted.size(); i++) {
            const std::string &path = wanted[i].first;
            std::string normal = NormalPath(path);
            std::string kind = KindOf(normal);
            if (kind.empty())
                continue;
            if (taken.find(normal) != taken.end()) {
                plan.duplicates++;
                continue;
            }
            // a loose file named like one the game loads is that file's replacement, already diverted by name
            if (!wanted[i].second && game.names.find(BaseOf(normal)) != game.names.end()) {
                plan.replacements++;
                taken.insert(normal);
                continue;
            }
            if (path.find(',') != std::string::npos || path.size() > (kind == "ipl" ? kMaxIplPath : kMaxIdePath)) {
                plan.unfit++;
                continue;
            }
            taken.insert(normal);
            std::string line = (kind == "ide" ? "IDE " : "IPL ") + GamePathText(path);
            if (kind == "ide")
                ides.push_back(line);
            else
                ipls.push_back(line);
        }
    }
    plan.ides = (int)ides.size();
    plan.ipls = (int)ipls.size();
    plan.lines = ides;
    plan.lines.insert(plan.lines.end(), ipls.begin(), ipls.end());
    return plan;
}

}  // namespace port_loose_data
