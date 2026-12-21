// v1.0.4 (v54): one basename, two kinds of TXD (modloader.cpp's scan). C++98 with the STL, no game header:
// host-tested.
//
// The scan keys modloader.img's entries (mods.models) and its file name matches (mods.byBase) by the lower-case base
// name, the last file in priority order winning. A .txd in models/txd/ is a dictionary the game loads by its path
// (CTxdStore::LoadTxd of a script's or a HUD's sprites); a .txd inside a pack's .img folder is the streamed model TXD
// of that name. With both in the packs under one name the later took both keys: the Saitama pack's
// gta3.img/Saitama.txd (the character's six textures) and models/txd/saitama.txd (its five sprites) fought over
// "saitama.txd", and the streamed slot "saitama" could get the sprites. Only that proven conflict changes here:
//  - mods.models[name] (what is packed and streamed) is the .img folder's file, the last of them in priority order;
//  - mods.byBase[name] (a file name match) is the models/txd file, the last of them;
//  - mods.byPath keeps both (models/txd/<name> is the standalone one by its own path).
// Every other case is v53's: a models/txd TXD with no .img folder TXD of its name stays packable (a pack that relies
// on that keeps working), and other basename clashes (DFF, COL, IFP, IPL, a TXD of two .img folders, of two packs)
// follow the packs' priority as before.
#pragma once

#include <map>
#include <string>
#include <vector>

namespace port_modloader_policy {
// The EI data includes a second copy of this optional pack under Important Files.
// Only gate that subtree when the standalone pack is present and explicitly off.
inline bool HiddenSpbuCopy(const std::string &lowerRelative, bool installed, bool enabled)
{
    static const char prefix[] = "important files/mushala di spbu/";
    return installed && !enabled && lowerRelative.compare(0, sizeof(prefix)-1, prefix) == 0;
}


// the signature's policy version: an image packed by an older rule is made again once
static const char *const kPackPolicyVersion = "pack-policy-v54-standalone-txd";

inline bool EndsWith(const std::string &text, const char *suffix)
{
    std::string::size_type n = 0;
    while (suffix[n])
        n++;
    return text.size() >= n && text.compare(text.size() - n, n, suffix) == 0;
}

// a game path (lower case, '/' separated, as modloader.cpp's GamePathOf gives it) of a dictionary loaded by its path
inline bool IsStandaloneTxdPath(const std::string &gamePath)
{
    return gamePath.size() > 11 && gamePath.compare(0, 11, "models/txd/") == 0 && EndsWith(gamePath, ".txd");
}

struct TxdCandidates
{
    std::string imageFile;       // the last .txd of this name inside an .img folder (packable)
    std::string standaloneFile;  // the last .txd of this name at models/txd/
};

// one scanned file, in priority order: inImageFolder from InsideImageFolder, packable from Packable
inline void NoteTxdCandidate(std::map<std::string, TxdCandidates> &candidates, const std::string &lowerName,
                             const std::string &file, const std::string &gamePath, bool inImageFolder, bool packable)
{
    if (!EndsWith(lowerName, ".txd"))
        return;
    if (inImageFolder && packable)
        candidates[lowerName].imageFile = file;
    else if (!inImageFolder && IsStandaloneTxdPath(gamePath))
        candidates[lowerName].standaloneFile = file;
}

// the proven conflict for one name: true and models / byBase set when both kinds are there
inline bool ResolveTxdConflict(const TxdCandidates &c, std::string &model, std::string &byBase)
{
    if (c.imageFile.empty() || c.standaloneFile.empty())
        return false;
    model = c.imageFile;
    byBase = c.standaloneFile;
    return true;
}

// applies ResolveTxdConflict to the scan's maps; the number of names it settled
inline int ApplyTxdConflicts(const std::map<std::string, TxdCandidates> &candidates,
                             std::map<std::string, std::string> &models, std::map<std::string, std::string> &byBase,
                             std::map<std::string, std::string> *settled)
{
    int n = 0;
    for (std::map<std::string, TxdCandidates>::const_iterator it = candidates.begin(); it != candidates.end(); ++it) {
        std::string model, base;
        if (!ResolveTxdConflict(it->second, model, base))
            continue;
        models[it->first] = model;
        byBase[it->first] = base;
        if (settled)
            (*settled)[it->first] = model + " | " + base;
        n++;
    }
    return n;
}

// ---- v1.1.0 (55) P07: modloader.img's signature -------------------------------------------------------------
// The image is packed again only when this changes (modloader.img.stamp). It is what goes into the image and
// nothing else: the rule's version, then each packed name with the file it comes from, its size and time, in name
// order (mods.models). A profile is no input of its own: switching profile A -> B changes the packed files (an
// enabled pack's, the winner of a name by priority) and so the signature; back to A gives A's signature again and A's
// image is valid as it is. Two profiles packing the same files share one image, which is the same image.

inline void MixText(unsigned long long &hash, const std::string &text)
{
    for (size_t i = 0; i < text.size(); i++) {
        hash ^= (unsigned char)text[i];
        hash *= 1099511628211ULL;
    }
    hash ^= (unsigned char)'\n';
    hash *= 1099511628211ULL;
}

inline void MixValue(unsigned long long &hash, unsigned long long value)
{
    for (int i = 0; i < 8; i++) {
        hash ^= (value >> (i * 8)) & 0xff;
        hash *= 1099511628211ULL;
    }
}

struct PackedFile
{
    std::string name;  // the lower-case name it is streamed by
    std::string path;  // the mod file
    unsigned long long size;
    unsigned long long mtime;
};

// files: mods.models' entries in name order, each stat()ed (a file that cannot be is left out by the caller)
inline unsigned long long PackSignature(const char *policyVersion, const std::vector<PackedFile> &files)
{
    unsigned long long signature = 1469598103934665603ULL;
    MixText(signature, "gtasa-port-modloader-2");
    MixText(signature, policyVersion);
    for (size_t i = 0; i < files.size(); i++) {
        MixText(signature, files[i].name);
        MixText(signature, files[i].path);
        MixValue(signature, files[i].size);
        MixValue(signature, files[i].mtime);
    }
    return signature;
}

}  // namespace port_modloader_policy
