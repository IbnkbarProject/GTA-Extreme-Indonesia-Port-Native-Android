// ModLoader's data-file merge (PC modloader's std.data), its in-memory half: modloader.cpp reads the game's file and
// the mods' copies, this merges their lines, and modloader.cpp writes the result. Standard C++98 only (the game builds
// with -std=gnu++98), so the host tests run it as it is.
//
// v1.0.0 (v42): a mod's new gta.dat / default.dat line goes where GTA SA reads that directive, not at the end of the
// file. CFileLoader::LoadLevel reads the file top to bottom and calls MatchAllModelStrings just before its first IPL,
// so an IDE line after the first IPL defines models too late, and an IMG line after the IDEs registers its image after
// the models are listed. A new IMG goes after the last IMG (or before the first IDE), a new IDE before the first IPL,
// anything else before EXIT (or at the end).
#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace port_data_merge {

inline std::string TrimText(const std::string &text)
{
    size_t start = 0, end = text.size();
    while (start < end && (unsigned char)text[start] <= ' ')
        start++;
    while (end > start && (unsigned char)text[end - 1] <= ' ')
        end--;
    return text.substr(start, end - start);
}

inline std::string LowerText(std::string text)
{
    for (size_t i = 0; i < text.size(); i++)
        if (text[i] >= 'A' && text[i] <= 'Z')
            text[i] = (char)(text[i] - 'A' + 'a');
    return text;
}

inline bool SkippedLine(const std::string &line)
{
    std::string text = TrimText(line);
    return text.empty() || text[0] == ';' || text[0] == '#';
}

// The line's key: the first token, so a mod's INFERNUS line replaces the
// game's INFERNUS line. gta.dat's directives are keyed by the whole line.
inline std::string MergeKey(const std::string &line)
{
    std::string text = TrimText(line);
    if (!text.empty() && text[0] == '$')
        text.erase(0, 1);
    size_t end = 0;
    while (end < text.size() && (unsigned char)text[end] > ' ' && text[end] != ',' && text[end] != ';')
        end++;
    return LowerText(text.substr(0, end));
}

// A whole-line key for gta.dat/default.dat: case, leading and trailing spaces
// and runs of spaces do not make two directives different, so a mod shipping a
// complete gta.dat does not add the game's own IDE/IPL/IMG lines a second time.
inline std::string LineKey(const std::string &line)
{
    std::string text = TrimText(line);
    std::string key;
    bool space = false;
    for (size_t i = 0; i < text.size(); i++) {
        unsigned char c = (unsigned char)text[i];
        if (c <= ' ') {
            space = !key.empty();
            continue;
        }
        if (space) {
            key += ' ';
            space = false;
        }
        key += (char)(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    }
    return key;
}

// A gta.dat line's directive, lower case ("img", "ide", "ipl", "exit", ...); "" for a blank or comment line
inline std::string Directive(const std::string &line)
{
    if (SkippedLine(line))
        return std::string();
    std::string text = TrimText(line);
    size_t end = 0;
    while (end < text.size() && (unsigned char)text[end] > ' ')
        end++;
    return LowerText(text.substr(0, end));
}

// Where a new gta.dat / default.dat line goes in lines (an index to insert before)
inline size_t GtaDatInsertPos(const std::vector<std::string> &lines, const std::string &line)
{
    const size_t none = (size_t)-1;
    size_t lastImg = none, firstIde = none, lastIde = none, firstIpl = none, firstExit = none;
    for (size_t i = 0; i < lines.size(); i++) {
        std::string directive = Directive(lines[i]);
        if (directive == "img")
            lastImg = i;
        else if (directive == "ide") {
            if (firstIde == none)
                firstIde = i;
            lastIde = i;
        } else if (directive == "ipl") {
            if (firstIpl == none)
                firstIpl = i;
        } else if (directive == "exit") {
            if (firstExit == none)
                firstExit = i;
        }
    }
    size_t end = firstExit != none ? firstExit : lines.size();
    std::string directive = Directive(line);
    if (directive == "img") {
        if (lastImg != none)
            return lastImg + 1;
        if (firstIde != none)
            return firstIde;
        if (firstIpl != none)
            return firstIpl;
        return end;
    }
    if (directive == "ide") {
        if (firstIpl != none)
            return firstIpl;
        if (lastIde != none)
            return lastIde + 1;
        return end;
    }
    return end;
}

// Merges each mod's lines (in load order) into lines: a line whose key the file has replaces that line, a new one is
// added (for gta.dat / default.dat, gtaDatOrder, where LoadLevel reads its directive; else at the end). False when no
// mod line differs from the game's.
inline bool MergeLines(std::vector<std::string> &lines, const std::vector<std::vector<std::string> > &modFiles,
                       bool wholeLineKey, bool gtaDatOrder)
{
    std::map<std::string, size_t> index;
    for (size_t i = 0; i < lines.size(); i++) {
        if (SkippedLine(lines[i]))
            continue;
        std::string key = wholeLineKey ? LineKey(lines[i]) : MergeKey(lines[i]);
        if (!key.empty() && index.find(key) == index.end())
            index[key] = i;
    }

    bool changed = false;
    for (size_t m = 0; m < modFiles.size(); m++) {
        const std::vector<std::string> &modLines = modFiles[m];
        for (size_t i = 0; i < modLines.size(); i++) {
            if (SkippedLine(modLines[i]))
                continue;
            std::string key = wholeLineKey ? LineKey(modLines[i]) : MergeKey(modLines[i]);
            if (key.empty())
                continue;
            std::map<std::string, size_t>::iterator it = index.find(key);
            if (it != index.end()) {
                if (lines[it->second] != modLines[i])
                    changed = true;
                lines[it->second] = modLines[i];
                continue;
            }
            size_t at = gtaDatOrder ? GtaDatInsertPos(lines, modLines[i]) : lines.size();
            if (at > lines.size())
                at = lines.size();
            lines.insert(lines.begin() + (std::ptrdiff_t)at, modLines[i]);
            for (std::map<std::string, size_t>::iterator shift = index.begin(); shift != index.end(); ++shift)
                if (shift->second >= at)
                    shift->second++;
            index[key] = at;
            changed = true;
        }
    }
    return changed;
}

}  // namespace port_data_merge
