// v1.0.3 (v52): block-level merger for GTA SA data/animgrp.dat across multiple ModLoader packs.
// Pure C++98 so host unit tests compile and verify it directly.
//
// Format of data/animgrp.dat (parsed by CAnimManager::ReadAnimAssociationDefinitions):
//   <groupName>, <ifpBlock>, <type>, <count>
//       <anim0>
//       ...
//   end
//
// When two or more packs ship data/animgrp.dat (e.g., Saitama + DBALL Z + GTA EI base), whole-file
// replacement drops every pack's custom walkstyles except the last. Merging by block name
// (case-insensitive) preserves the game's base walkstyles, applies pack overrides in load order,
// and appends every pack's new custom groups.
#pragma once

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

#include <map>
#include <string>
#include <vector>

namespace port_animgrp_merge {

static const size_t kMaxGroupNameLen = 15;  // ANIM_GROUP_NAME_LENGTH - 1
static const size_t kMaxBlockNameLen = 15;  // ANIM_BLOCK_NAME_LENGTH - 1
static const size_t kMaxAnimNameLen = 23;   // ANIM_NAME_LENGTH - 1
static const int kMaxAnimsPerGroup = 191;   // sizeof(aStdAnimDescs) / sizeof(aStdAnimDescs[0])

struct Block {
    std::string name;
    std::string block;
    std::string type;
    std::vector<std::string> anims;
};

inline std::string Lower(const std::string &s)
{
    std::string out = s;
    for (size_t i = 0; i < out.size(); i++) {
        unsigned char c = (unsigned char)out[i];
        if (c >= 'A' && c <= 'Z')
            out[i] = (char)(c - 'A' + 'a');
    }
    return out;
}

// Strips leading/trailing whitespace and inline # / ; / // comments, then splits tokens on commas and whitespace
// (matching CFileLoader::LoadLine which turns commas and tabs into spaces).
inline void Tokenise(const std::string &line, std::vector<std::string> &tokens)
{
    tokens.clear();
    size_t len = line.size();
    for (size_t i = 0; i < len; i++) {
        char c = line[i];
        if (c == '#' || c == ';') {
            len = i;
            break;
        }
        if (c == '/' && i + 1 < len && line[i + 1] == '/') {
            len = i;
            break;
        }
    }
    size_t i = 0;
    while (i < len) {
        while (i < len && (isspace((unsigned char)line[i]) || line[i] == ','))
            i++;
        if (i >= len)
            break;
        size_t start = i;
        while (i < len && !isspace((unsigned char)line[i]) && line[i] != ',')
            i++;
        tokens.push_back(line.substr(start, i - start));
    }
}

inline bool ParseInt(const std::string &tok, int &out)
{
    if (tok.empty())
        return false;
    char *end = NULL;
    long v = strtol(tok.c_str(), &end, 10);
    if (!end || *end != '\0')
        return false;
    out = (int)v;
    return true;
}

inline bool EqualBlocks(const Block &a, const Block &b)
{
    if (Lower(a.name) != Lower(b.name) || Lower(a.block) != Lower(b.block) || Lower(a.type) != Lower(b.type))
        return false;
    if (a.anims.size() != b.anims.size())
        return false;
    for (size_t i = 0; i < a.anims.size(); i++) {
        if (Lower(a.anims[i]) != Lower(b.anims[i]))
            return false;
    }
    return true;
}

inline void ParseBlocks(const std::vector<std::string> &lines, std::vector<Block> &out)
{
    out.clear();
    bool inBlock = false;
    bool validBlock = false;
    int expectedCount = 0;
    Block cur;
    std::vector<std::string> toks;

    for (size_t i = 0; i < lines.size(); i++) {
        Tokenise(lines[i], toks);
        if (toks.empty())
            continue;
        if (!inBlock) {
            if (toks.size() >= 4) {
                int count = 0;
                if (ParseInt(toks[3], count) && count > 0 && count <= kMaxAnimsPerGroup &&
                    toks[0].size() <= kMaxGroupNameLen && toks[1].size() <= kMaxBlockNameLen) {
                    cur = Block();
                    cur.name = toks[0];
                    cur.block = toks[1];
                    cur.type = toks[2];
                    expectedCount = count;
                    validBlock = true;
                } else {
                    validBlock = false;
                }
                inBlock = true;
            }
        } else {
            if (Lower(toks[0]) == "end") {
                if (validBlock && !cur.anims.empty()) {
                    out.push_back(cur);
                }
                inBlock = false;
                validBlock = false;
                expectedCount = 0;
            } else if (validBlock) {
                if ((int)cur.anims.size() < expectedCount && toks[0].size() <= kMaxAnimNameLen)
                    cur.anims.push_back(toks[0]);
            }
        }
    }
}

struct MergeStats {
    int totalGroups;
    int addedGroups;
    int replacedGroups;
    MergeStats() : totalGroups(0), addedGroups(0), replacedGroups(0) {}
};

// Merges modFiles into baseLines in load order.
// Returns true iff at least one group was added or modified relative to baseLines,
// replacing baseLines with the canonical merged animgrp.dat lines.
inline bool MergeAnimGrp(std::vector<std::string> &baseLines,
                         const std::vector<std::vector<std::string> > &modFiles,
                         MergeStats *statsOut = NULL)
{
    MergeStats stats;
    std::vector<Block> merged;
    ParseBlocks(baseLines, merged);

    std::map<std::string, size_t> indexByName;
    for (size_t i = 0; i < merged.size(); i++)
        indexByName[Lower(merged[i].name)] = i;

    bool changed = false;
    for (size_t m = 0; m < modFiles.size(); m++) {
        std::vector<Block> modBlocks;
        ParseBlocks(modFiles[m], modBlocks);
        for (size_t b = 0; b < modBlocks.size(); b++) {
            const Block &blk = modBlocks[b];
            std::string key = Lower(blk.name);
            std::map<std::string, size_t>::iterator it = indexByName.find(key);
            if (it == indexByName.end()) {
                indexByName[key] = merged.size();
                merged.push_back(blk);
                stats.addedGroups++;
                changed = true;
            } else if (!EqualBlocks(merged[it->second], blk)) {
                merged[it->second] = blk;
                stats.replacedGroups++;
                changed = true;
            }
        }
    }

    stats.totalGroups = (int)merged.size();
    if (statsOut)
        *statsOut = stats;
    if (!changed)
        return false;

    std::vector<std::string> out;
    out.push_back("# Merged animgrp.dat (GTA Extreme Indonesia Android Port)");
    for (size_t i = 0; i < merged.size(); i++) {
        const Block &blk = merged[i];
        char header[128];
        snprintf(header, sizeof(header), "%s, %s, %s, %d", blk.name.c_str(), blk.block.c_str(),
                 blk.type.c_str(), (int)blk.anims.size());
        out.push_back(header);
        for (size_t a = 0; a < blk.anims.size(); a++)
            out.push_back(std::string("\t") + blk.anims[a]);
        out.push_back("end");
        out.push_back("");
    }
    baseLines.swap(out);
    return true;
}

}  // namespace port_animgrp_merge
