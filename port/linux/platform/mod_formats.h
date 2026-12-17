// The file formats the modloader reads (modloader.cpp): PC modloader's
// modloader.ini, CLEO's .fxt text files and the .wav sounds of an SFX bank mod.
// Standard C++ only and nothing of the game's, so they can be checked on the PC
// against real mod files.
#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace modformats {

// ---- text helpers ----------------------------------------------------------

inline std::string Trim(const std::string &text)
{
    size_t start = 0, end = text.size();
    while (start < end && (unsigned char)text[start] <= ' ')
        start++;
    while (end > start && (unsigned char)text[end - 1] <= ' ')
        end--;
    return text.substr(start, end - start);
}

inline std::string Lower(std::string text)
{
    for (size_t i = 0; i < text.size(); i++)
        if (text[i] >= 'A' && text[i] <= 'Z')
            text[i] = (char)(text[i] - 'A' + 'a');
    return text;
}

// The lines of a whole file, without their CR/LF
inline std::vector<std::string> SplitLines(const std::string &all)
{
    std::vector<std::string> lines;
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
    return lines;
}

// '*' is any run of characters (slashes too), '?' is one. Both sides lowercase.
inline bool Glob(const std::string &pattern, const std::string &text)
{
    size_t p = 0, t = 0, star = std::string::npos, mark = 0;
    while (t < text.size()) {
        if (p < pattern.size() && pattern[p] == '*') {
            star = p++;
            mark = t;
        } else if (p < pattern.size() && (pattern[p] == '?' || pattern[p] == text[t])) {
            p++;
            t++;
        } else if (star != std::string::npos) {
            p = star + 1;
            t = ++mark;
        } else {
            return false;
        }
    }
    while (p < pattern.size() && pattern[p] == '*')
        p++;
    return p == pattern.size();
}

// ---- modloader.ini ---------------------------------------------------------
// The sections PC modloader's own documentation gives (modloader/.data/
// Profiles.md), of the profile [Folder.Config] names:
//
//   [Profiles.<p>.Config]       IgnoreAllMods, ExcludeAllMods
//   [Profiles.<p>.Priority]     MyMod = 50     (1-100, higher wins, 0 is off)
//   [Profiles.<p>.IgnoreMods]   MyMod          (also MyMod = 1)
//   [Profiles.<p>.IncludeMods]  MyMod          (what ExcludeAllMods lets in)
//   [Profiles.<p>.IgnoreFiles]  *.dff
//
// The older top-level [Priority]/[IgnoreMods] names are accepted too. Parents
// and ExclusiveMods are not: unsupported lists what a file asks for.

const int kDefaultPriority = 50;

struct Settings {
    std::string profile;
    bool ignoreAll;
    bool excludeAll;
    std::map<std::string, int> priority;
    std::vector<std::string> ignoreMods;   // lowercase names or wildcards
    std::vector<std::string> includeMods;
    std::vector<std::string> ignoreFiles;  // forward slashes
    std::vector<std::string> unsupported;

    Settings() : profile("default"), ignoreAll(false), excludeAll(false) {}

    int PriorityOf(const std::string &mod) const
    {
        std::map<std::string, int>::const_iterator it = priority.find(Lower(mod));
        return it != priority.end() ? it->second : kDefaultPriority;
    }

    static bool AnyMatches(const std::vector<std::string> &patterns, const std::string &name)
    {
        for (size_t i = 0; i < patterns.size(); i++)
            if (Glob(patterns[i], name))
                return true;
        return false;
    }

    // mod: a folder under modloader/, or a root file's name without extension
    bool Enabled(const std::string &mod) const
    {
        std::string name = Lower(mod);
        if (ignoreAll || PriorityOf(name) <= 0 || AnyMatches(ignoreMods, name))
            return false;
        return !excludeAll || AnyMatches(includeMods, name);
    }

    // inMod: the file's path inside its mod folder
    bool FileIgnored(const std::string &inMod) const
    {
        std::string path = Lower(inMod);
        size_t slash = path.rfind('/');
        std::string base = slash == std::string::npos ? path : path.substr(slash + 1);
        for (size_t i = 0; i < ignoreFiles.size(); i++)
            if (Glob(ignoreFiles[i], ignoreFiles[i].find('/') == std::string::npos ? base : path))
                return true;
        return false;
    }
};

inline bool Truthy(const std::string &value)
{
    std::string text = Lower(Trim(value));
    return !text.empty() && text != "0" && text != "false" && text != "no" && text != "off";
}

inline Settings ParseModloaderIni(const std::string &contents)
{
    Settings settings;
    std::vector<std::string> lines = SplitLines(contents);

    // the profile first: [Folder.Config] may come after the profile's sections
    std::string section;
    for (size_t i = 0; i < lines.size(); i++) {
        std::string text = Trim(lines[i]);
        if (!text.empty() && text[0] == '[') {
            size_t close = text.find(']');
            section = Lower(Trim(text.substr(1, close == std::string::npos ? std::string::npos : close - 1)));
            continue;
        }
        size_t equals = text.find('=');
        if (section == "folder.config" && equals != std::string::npos &&
            Lower(Trim(text.substr(0, equals))) == "profile") {
            std::string value = Lower(Trim(text.substr(equals + 1)));
            if (!value.empty())
                settings.profile = value;
        }
    }

    const std::string prefix = "profiles." + settings.profile + ".";
    section.clear();
    for (size_t i = 0; i < lines.size(); i++) {
        std::string text = Trim(lines[i]);
        if (text.empty() || text[0] == ';' || text[0] == '#')
            continue;
        if (text[0] == '[') {
            size_t close = text.find(']');
            section = Lower(Trim(text.substr(1, close == std::string::npos ? std::string::npos : close - 1)));
            continue;
        }
        size_t comment = text.find(';');
        if (comment != std::string::npos && (unsigned char)text[comment - 1] <= ' ')
            text = Trim(text.substr(0, comment));

        std::string part;
        if (section.compare(0, prefix.size(), prefix) == 0)
            part = section.substr(prefix.size());
        else if (section == "priority" || section == "ignoremods")
            part = section;
        else
            continue;

        size_t equals = text.find('=');
        std::string key = Lower(Trim(text.substr(0, equals)));
        std::string value = equals == std::string::npos ? std::string() : Trim(text.substr(equals + 1));
        if (key.empty())
            continue;

        if (part == "config") {
            if (key == "ignoreallmods" || key == "ignoreallfiles")
                settings.ignoreAll = Truthy(value);
            else if (key == "excludeallmods")
                settings.excludeAll = Truthy(value);
            else if (key == "parents" && !value.empty() && Lower(value) != "$none")
                settings.unsupported.push_back("Parents");
        } else if (part == "priority") {
            if (equals != std::string::npos)
                settings.priority[key] = (int)strtol(value.c_str(), NULL, 10);
        } else if (part == "ignoremods") {
            if (equals == std::string::npos || Truthy(value))
                settings.ignoreMods.push_back(key);
        } else if (part == "includemods") {
            if (equals == std::string::npos || Truthy(value))
                settings.includeMods.push_back(key);
        } else if (part == "ignorefiles") {
            std::string pattern = Lower(text);
            for (size_t c = 0; c < pattern.size(); c++)
                if (pattern[c] == '\\')
                    pattern[c] = '/';
            settings.ignoreFiles.push_back(pattern);
        } else if (part == "exclusivemods") {
            settings.unsupported.push_back("ExclusiveMods");
        }
    }
    return settings;
}

// ---- writing modloader.ini -------------------------------------------------
// The in-game PENGATURAN MOD screen switches packs the way the launcher does: SetModEnabled is GameFolder.java's
// setModEnabled line for line (the host test compares their bytes), so either side can write the file and the other
// reads it back unchanged. Names compare by ASCII case, as ParseModloaderIni's do.

// [Folder.Config]'s Profile as written (its case kept: a new section header uses it), "Default" without one
inline std::string ModloaderProfileName(const std::vector<std::string> &lines)
{
    std::string name = "Default", section;
    for (size_t i = 0; i < lines.size(); i++) {
        std::string text = Trim(lines[i]);
        if (!text.empty() && text[0] == '[') {
            size_t close = text.find(']');
            section = Lower(Trim(text.substr(1, close == std::string::npos ? std::string::npos : close - 1)));
            continue;
        }
        size_t equals = text.find('=');
        if (section == "folder.config" && equals != std::string::npos &&
            Lower(Trim(text.substr(0, equals))) == "profile" && !Trim(text.substr(equals + 1)).empty())
            name = Trim(text.substr(equals + 1));
    }
    return name;
}

inline std::string IniSectionName(const std::string &text)
{
    size_t close = text.find(']');
    return Lower(Trim(text.substr(1, close == std::string::npos ? std::string::npos : close - 1)));
}

inline std::string JoinIniLines(const std::vector<std::string> &lines, const std::string &end)
{
    std::string out;
    for (size_t i = 0; i < lines.size(); i++)
        out += lines[i] + end;
    return out;
}

// entry goes after the last entry of [Profiles.<profile>.<name>], which is added at the end if missing
inline void AddToIniSection(std::vector<std::string> &lines, const std::string &profile, const std::string &name,
                            const std::string &entry)
{
    std::string wanted = Lower("profiles." + profile + "." + name);
    long at = -1;
    bool inside = false;
    for (size_t i = 0; i < lines.size(); i++) {
        std::string text = Trim(lines[i]);
        if (!text.empty() && text[0] == '[') {
            inside = IniSectionName(text) == wanted;
            if (inside)
                at = (long)i + 1;
        } else if (inside && !text.empty()) {
            at = (long)i + 1;
        }
    }
    if (at < 0) {
        if (!lines.empty())
            lines.push_back(std::string());
        lines.push_back("[Profiles." + profile + "." + name + "]");
        at = (long)lines.size();
    }
    lines.insert(lines.begin() + at, entry);
}

// contents with one pack switched and every other pack left as it was. packs: modloader/'s sub folders (as
// PortModPacks lists them). The change goes into the active profile's IgnoreMods; what would defeat it
// (IgnoreAllMods, ExcludeAllMods, priority 0) is adjusted too. Every other line is kept, with the file's line ends.
inline std::string SetModEnabled(const std::string &contents, const std::vector<std::string> &packs,
                                 const std::string &pack, bool on)
{
    Settings settings = ParseModloaderIni(contents);
    std::set<std::string> wanted, unwantedSet;
    for (size_t i = 0; i < packs.size(); i++) {
        bool enable = Lower(packs[i]) == Lower(pack) ? on : settings.Enabled(packs[i]);
        (enable ? wanted : unwantedSet).insert(Lower(packs[i]));
    }

    std::string end = contents.find("\r\n") != std::string::npos || contents.empty() ? "\r\n" : "\n";
    std::vector<std::string> lines = SplitLines(contents);
    while (!lines.empty() && lines.back().empty())
        lines.pop_back();
    std::string profileName = ModloaderProfileName(lines);
    std::string prefix = "profiles." + settings.profile + ".";

    // drop what keeps a wanted pack off
    std::string section;
    for (size_t i = 0; i < lines.size(); i++) {
        std::string text = Trim(lines[i]);
        if (!text.empty() && text[0] == '[') {
            section = IniSectionName(text);
            continue;
        }
        if (text.empty() || text[0] == ';' || text[0] == '#')
            continue;
        std::string part = section.compare(0, prefix.size(), prefix) == 0 ? section.substr(prefix.size()) : section;
        size_t equals = text.find('=');
        std::string key = Lower(Trim(equals == std::string::npos ? text : text.substr(0, equals)));
        bool drop = false;
        if (part == "ignoremods") {
            for (std::set<std::string>::const_iterator it = wanted.begin(); it != wanted.end() && !drop; ++it)
                drop = Glob(key, *it);
        } else if (part == "priority") {
            drop = wanted.count(key) && settings.PriorityOf(key) <= 0;
        } else if (section == prefix + "config" && !wanted.empty() && settings.ignoreAll &&
                   (key == "ignoreallmods" || key == "ignoreallfiles")) {
            lines[i] = Trim(text.substr(0, equals == std::string::npos ? text.size() : equals)) + " = false";
        }
        if (drop)
            lines.erase(lines.begin() + i--);
    }

    Settings left = ParseModloaderIni(JoinIniLines(lines, end));
    for (size_t i = 0; i < packs.size(); i++) {
        std::string key = Lower(packs[i]);
        if (unwantedSet.count(key) && !Settings::AnyMatches(left.ignoreMods, key))
            AddToIniSection(lines, profileName, "IgnoreMods", key);
        else if (wanted.count(key) && left.excludeAll && !Settings::AnyMatches(left.includeMods, key))
            AddToIniSection(lines, profileName, "IncludeMods", key);
    }
    return JoinIniLines(lines, end);
}

// ---- .fxt ------------------------------------------------------------------

const size_t kMaxFxtText = 549;  // the game's longest text buffer, less the end

// "KEY the text" per line. Keys come back uppercased; a line with no text is
// dropped. Returns the entries in file order.
inline std::vector<std::pair<std::string, std::string> > ParseFxt(const std::string &contents)
{
    std::vector<std::pair<std::string, std::string> > entries;
    std::string all = contents;
    if (all.compare(0, 3, "\xef\xbb\xbf") == 0)
        all.erase(0, 3);
    std::vector<std::string> lines = SplitLines(all);
    for (size_t i = 0; i < lines.size(); i++) {
        std::string text = Trim(lines[i]);
        if (text.empty() || text[0] == '#' || text[0] == ';' || text.compare(0, 2, "//") == 0)
            continue;
        size_t end = 0;
        while (end < text.size() && (unsigned char)text[end] > ' ')
            end++;
        size_t start = end;
        while (start < text.size() && (unsigned char)text[start] <= ' ')
            start++;
        if (start == text.size())
            continue;
        std::string key = text.substr(0, end);
        for (size_t c = 0; c < key.size(); c++)
            if (key[c] >= 'a' && key[c] <= 'z')
                key[c] = (char)(key[c] - 'a' + 'A');
        entries.push_back(std::make_pair(key, text.substr(start, kMaxFxtText)));
    }
    return entries;
}

// ---- .wav ------------------------------------------------------------------
// The game's banks hold 16-bit mono PCM with a 16-bit sample rate, so that is
// what a mod's file is turned into.

struct Sound {
    std::vector<int16_t> samples;
    uint16_t rate;

    Sound() : rate(0) {}
};

inline uint32_t Get32(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

inline uint32_t Get16(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8);
}

// False, with why set, when the file is not PCM the port can turn into a sound
inline bool DecodeWav(const unsigned char *data, size_t size, Sound &out, const char *&why)
{
    why = "not a RIFF WAVE file";
    if (size < 12 || memcmp(data, "RIFF", 4) != 0 || memcmp(data + 8, "WAVE", 4) != 0)
        return false;

    uint32_t tag = 0, channels = 0, rate = 0, bits = 0;
    const unsigned char *pcm = NULL;
    size_t pcmBytes = 0;
    size_t at = 12;
    while (at + 8 <= size) {
        size_t length = Get32(data + at + 4);
        size_t left = size - at - 8;
        const unsigned char *body = data + at + 8;
        if (memcmp(data + at, "fmt ", 4) == 0 && length >= 16 && left >= 16) {
            tag = Get16(body);
            channels = Get16(body + 2);
            rate = Get32(body + 4);
            bits = Get16(body + 14);
            if (tag == 0xfffe && length >= 26 && left >= 26)
                tag = Get16(body + 24);  // WAVE_FORMAT_EXTENSIBLE's real format
        } else if (memcmp(data + at, "data", 4) == 0) {
            pcm = body;
            pcmBytes = length < left ? length : left;
        }
        if (length >= left)
            break;
        at += 8 + length + (length & 1);
    }

    why = "not uncompressed PCM";
    if (tag != 1 || (bits != 8 && bits != 16 && bits != 24 && bits != 32) || channels < 1 || channels > 8 || !rate)
        return false;
    why = "no sample data";
    size_t width = bits / 8;
    size_t frames = pcm ? pcmBytes / (width * channels) : 0;
    if (!frames)
        return false;
    why = "too long";
    if (frames > 16u * 1024 * 1024)
        return false;

    out.samples.resize(frames);
    for (size_t f = 0; f < frames; f++) {
        int32_t sum = 0;
        for (uint32_t c = 0; c < channels; c++) {
            const unsigned char *p = pcm + (f * channels + c) * width;
            // the top 16 bits of the sample; 8-bit PCM is unsigned
            int32_t value = bits == 8 ? ((int32_t)p[0] - 128) * 256 : (int16_t)Get16(p + width - 2);
            sum += value;
        }
        out.samples[f] = (int16_t)(sum / (int32_t)channels);
    }

    while (rate > 0xffff && out.samples.size() > 1) {
        size_t half = out.samples.size() / 2;
        for (size_t i = 0; i < half; i++)
            out.samples[i] = (int16_t)(((int32_t)out.samples[i * 2] + out.samples[i * 2 + 1]) / 2);
        out.samples.resize(half);
        rate /= 2;
    }
    out.rate = (uint16_t)rate;
    why = "";
    return true;
}

// "feet/bank_001/sound_002.wav" at the end of a lowercase path: the archive and
// the two 1-based numbers, PC modloader's std.bank layout
inline bool BankSoundPath(const std::string &path, std::string &archive, int &bank, int &sound)
{
    static const char *const archives[] = {"feet",   "genrl",  "pain_a", "script", "spc_ea",
                                           "spc_fa", "spc_ga", "spc_na", "spc_pa"};
    size_t file = path.rfind('/');
    if (file == std::string::npos || file == 0)
        return false;
    size_t folder = path.rfind('/', file - 1);
    if (folder == std::string::npos || folder == 0)
        return false;
    size_t top = path.rfind('/', folder - 1);
    top = top == std::string::npos ? 0 : top + 1;

    std::string name = path.substr(file + 1);
    std::string bankName = path.substr(folder + 1, file - folder - 1);
    archive = path.substr(top, folder - top);
    if (name.compare(0, 6, "sound_") != 0 || name.size() < 11 || name.compare(name.size() - 4, 4, ".wav") != 0 ||
        bankName.compare(0, 5, "bank_") != 0)
        return false;
    char *end = NULL;
    bank = (int)strtol(bankName.c_str() + 5, &end, 10);
    if (*end || bank < 1)
        return false;
    sound = (int)strtol(name.c_str() + 6, &end, 10);
    if (strcmp(end, ".wav") != 0 || sound < 1)
        return false;
    for (size_t i = 0; i < sizeof(archives) / sizeof(archives[0]); i++)
        if (archive == archives[i])
            return true;
    return false;
}

}  // namespace modformats
