// v1.0.1: effect_loader_check.h
#include "effect_loader_check.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <vector>

namespace {

bool LessNoCase(const std::string &a, const std::string &b)
{
    int order = strcasecmp(a.c_str(), b.c_str());
    return order != 0 ? order < 0 : a < b;
}

bool EndsWithNoCase(const std::string &name, const char *tail)
{
    size_t n = strlen(tail);
    return name.size() >= n && strcasecmp(name.c_str() + name.size() - n, tail) == 0;
}

// a folder's entries (no hidden ones), split into folders and files, each in name order
void List(const std::string &folder, std::vector<std::string> &dirs, std::vector<std::string> &files)
{
    dirs.clear();
    files.clear();
    DIR *dir = opendir(folder.c_str());
    if (!dir)
        return;
    while (struct dirent *entry = readdir(dir))
    {
        if (entry->d_name[0] == '.')
            continue;
        std::string path = folder + "/" + entry->d_name;
        struct stat info;
        if (stat(path.c_str(), &info) != 0)
            continue;
        if (S_ISDIR(info.st_mode))
            dirs.push_back(entry->d_name);
        else if (S_ISREG(info.st_mode))
            files.push_back(entry->d_name);
    }
    closedir(dir);
    std::sort(dirs.begin(), dirs.end(), LessNoCase);
    std::sort(files.begin(), files.end(), LessNoCase);
}

void CollectEffects(const std::string &folder, int depth, size_t maxFiles, std::vector<std::string> &pngs,
                    std::vector<std::string> &fxs)
{
    if (depth > 8)
        return;
    std::vector<std::string> dirs, files;
    List(folder, dirs, files);
    for (size_t i = 0; i < files.size(); i++)
    {
        if (EndsWithNoCase(files[i], ".png") && pngs.size() < maxFiles)
            pngs.push_back(folder + "/" + files[i]);
        else if (EndsWithNoCase(files[i], ".fxs") && fxs.size() < maxFiles)
            fxs.push_back(folder + "/" + files[i]);
    }
    for (size_t i = 0; i < dirs.size(); i++)
        CollectEffects(folder + "/" + dirs[i], depth + 1, maxFiles, pngs, fxs);
}

// a pack's models/effects/ folders, at any depth (a nested modloader/<pack>/ copy too)
void FindPackEffects(const std::string &folder, const std::string &name, int depth, size_t maxFiles,
                     std::vector<std::string> &pngs, std::vector<std::string> &fxs)
{
    if (depth > 10)
        return;
    std::vector<std::string> dirs, files;
    List(folder, dirs, files);
    for (size_t i = 0; i < dirs.size(); i++)
    {
        std::string path = folder + "/" + dirs[i];
        if (strcasecmp(name.c_str(), "models") == 0 && strcasecmp(dirs[i].c_str(), "effects") == 0)
            CollectEffects(path, 0, maxFiles, pngs, fxs);
        else
            FindPackEffects(path, dirs[i], depth + 1, maxFiles, pngs, fxs);
    }
}

// the file's lines without their CR LF
void SplitLines(const char *text, size_t length, std::vector<std::string> &lines, bool *tooLong)
{
    *tooLong = false;
    size_t start = 0;
    while (start < length)
    {
        size_t end = start;
        while (end < length && text[end] != '\n')
            end++;
        size_t stop = end;
        while (stop > start && (text[stop - 1] == '\r'))
            stop--;
        if (stop - start > PORT_FXS_MAX_LINE)
            *tooLong = true;
        lines.push_back(std::string(text + start, stop - start));
        start = end + 1;
    }
}

void Tokens(const std::string &line, std::vector<std::string> &out)
{
    out.clear();
    size_t i = 0;
    while (i < line.size())
    {
        while (i < line.size() && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r'))
            i++;
        size_t start = i;
        while (i < line.size() && line[i] != ' ' && line[i] != '\t' && line[i] != '\r')
            i++;
        if (i > start)
            out.push_back(line.substr(start, i - start));
    }
}

bool Fail(std::string *reason, const char *why, size_t line)
{
    if (reason)
    {
        char text[160];
        snprintf(text, sizeof(text), "%s (line %u)", why, (unsigned)(line + 1));
        *reason = text;
    }
    return false;
}

}  // namespace

bool PortFxsCheck(const char *text, size_t length, int *version, std::string *name, std::string *reason)
{
    if (!text || length == 0)
        return Fail(reason, "empty", 0);
    for (size_t i = 0; i < length; i++)
        if (text[i] == 0)
            return Fail(reason, "not text", 0);
    std::vector<std::string> lines;
    bool tooLong = false;
    SplitLines(text, length, lines, &tooLong);
    if (tooLong)
        return Fail(reason, "a line longer than the game reads", 0);
    std::vector<std::string> tokens;
    if (lines.size() < 4)
        return Fail(reason, "too short", 0);
    Tokens(lines[0], tokens);
    if (tokens.size() != 1 || tokens[0] != "FX_SYSTEM_DATA:")
        return Fail(reason, "no FX_SYSTEM_DATA: header", 0);
    Tokens(lines[1], tokens);
    char *end = NULL;
    long v = tokens.size() == 1 ? strtol(tokens[0].c_str(), &end, 10) : -1;
    if (tokens.size() != 1 || !end || *end || v < PORT_FXS_MIN_VERSION || v > PORT_FXS_MAX_VERSION)
        return Fail(reason, "an unknown version", 1);

    std::string systemName;
    int prims = -1;
    for (size_t i = 2; i < lines.size(); i++)
    {
        Tokens(lines[i], tokens);
        for (size_t t = 0; t < tokens.size(); t++)
        {
            // FxSystemBP_c::Load's FILENAME and TXDNAME values go to a 128-byte buffer, everything else to 32 bytes
            bool wide = t == 1 && (tokens[0] == "FILENAME:" || tokens[0] == "TXDNAME:");
            if (tokens[t].size() > (wide ? 127u : 31u))
                return Fail(reason, "a word longer than the game's buffer", i);
        }
        if (tokens.empty())
            continue;
        if (tokens[0] == "NAME:" && systemName.empty())
        {
            if (tokens.size() < 2)
                return Fail(reason, "a NAME: with no name", i);
            systemName = tokens[1];
        }
        else if (tokens[0] == "NUM_PRIMS:" && prims < 0)
        {
            long n = tokens.size() == 2 ? strtol(tokens[1].c_str(), &end, 10) : -1;
            if (tokens.size() != 2 || *end || n < 1 || n > PORT_FXS_MAX_PRIMS)
                return Fail(reason, "NUM_PRIMS out of range", i);
            prims = (int)n;
        }
    }
    if (systemName.empty())
        return Fail(reason, "no NAME:", 2);
    if (prims < 0)
        return Fail(reason, "no NUM_PRIMS:", 2);
    if (version)
        *version = (int)v;
    if (name)
        *name = systemName;
    return true;
}

void PortFxFindFiles(const std::string &gameEffects, const std::string &modloaderRoot, int (*enabled)(const char *),
                     size_t maxFiles, std::vector<std::string> &pngs, std::vector<std::string> &fxs)
{
    if (!gameEffects.empty())
        CollectEffects(gameEffects, 0, maxFiles, pngs, fxs);
    if (modloaderRoot.empty())
        return;
    std::vector<std::string> packs, files;
    List(modloaderRoot, packs, files);
    for (size_t i = 0; i < packs.size(); i++)
    {
        if (enabled && !enabled(packs[i].c_str()))
            continue;
        FindPackEffects(modloaderRoot + "/" + packs[i], packs[i], 0, maxFiles, pngs, fxs);
    }
}

bool PortFxTextureName(const std::string &fileName, std::string *stem)
{
    size_t slash = fileName.find_last_of("/\\");
    std::string base = slash == std::string::npos ? fileName : fileName.substr(slash + 1);
    if (base.size() < 5 || strcasecmp(base.c_str() + base.size() - 4, ".png") != 0)
        return false;
    std::string s = base.substr(0, base.size() - 4);
    if (s.empty() || s.size() > 31)
        return false;
    if (stem)
        *stem = s;
    return true;
}
