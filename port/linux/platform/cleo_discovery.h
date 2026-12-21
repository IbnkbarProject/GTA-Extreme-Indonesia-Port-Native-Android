// v1.1.0 (56) P04 (REG-237..239): what the CLEO scan saw but did not start, said in port.log.
//
// User correction V56 #5: a script missing from the log ("found N scripts" and its list) means it was not found or
// not loaded in that session, not that it is not installed. v55 said nothing about a file it passed over, so the two
// could not be told apart. Now the scan notes every file it passes over and why:
//   near_miss      a script's name with something after the extension ("neon.cs.txt", "x.cs.bak", "x.cs ") or a
//                  renamed one: CLEO never loads it on PC either
//   archive        a .zip / .rar / .7z in a scanned folder: not extracted
//   too_deep       a folder past the scan's depth (8)
//   disabled_pack  a modloader/ pack modloader.ini switches off
//   game_root      a script in the game folder itself: CLEO/ and modloader/<mod>/ are scanned, not the root
//   duplicate      the same file name in two folders: both are started (informational)
// The launcher's policy refusals (disabled, pending approval, Safe Mode, ...) are logged by plugin_runtime.cpp. A
// script that started and later ended or stopped is noted in runtime_status ("ended", "runtime_error") and logged.
// Static: the folders, never whether anything ran (C++98, no game headers).
#pragma once

#include <ctype.h>
#include <stdio.h>
#include <string>
#include <vector>

namespace cleo_discovery
{

enum Kind
{
    NEAR_MISS,
    ARCHIVE,
    TOO_DEEP,
    DISABLED_PACK,
    GAME_ROOT,
    DUPLICATE,
    KIND_COUNT
};

static const int kMaxDepth = 8;
static const int kMaxListed = 16;  // lines a kind logs; the count goes on

inline const char *KindName(int kind)
{
    switch (kind)
    {
    case NEAR_MISS: return "near_miss";
    case ARCHIVE: return "archive";
    case TOO_DEEP: return "too_deep";
    case DISABLED_PACK: return "disabled_pack";
    case GAME_ROOT: return "game_root";
    case DUPLICATE: return "duplicate";
    default: return "?";
    }
}

inline std::string Lower(const std::string &s)
{
    std::string out(s);
    for (size_t i = 0; i < out.size(); ++i)
        out[i] = (char)tolower((unsigned char)out[i]);
    return out;
}

inline bool EndsWith(const std::string &s, const char *tail)
{
    std::string t(tail);
    return s.size() >= t.size() && s.compare(s.size() - t.size(), t.size(), t) == 0;
}

// the extensions cleo.cpp's ScriptExtension starts (any case)
inline bool IsScriptName(const std::string &name)
{
    std::string n = Lower(name);
    return EndsWith(n, ".cs") || EndsWith(n, ".cs3") || EndsWith(n, ".cs4") || EndsWith(n, ".csa") ||
           EndsWith(n, ".csi");
}

inline bool IsArchiveName(const std::string &name)
{
    std::string n = Lower(name);
    return EndsWith(n, ".zip") || EndsWith(n, ".rar") || EndsWith(n, ".7z");
}

// why a file that is not a script looks like one; NULL when it does not
inline const char *NearMissReason(const std::string &name)
{
    if (IsScriptName(name))
        return NULL;
    std::string n = Lower(name);
    // "x.cs " / "x.cs." : something invisible after the extension
    size_t end = n.size();
    while (end > 0 && (n[end - 1] == ' ' || n[end - 1] == '.' || n[end - 1] == '\t'))
        end--;
    if (end < n.size() && end > 0 && IsScriptName(n.substr(0, end)))
        return "spaces or dots after the extension";
    // "x.cs.txt", "x.cs.bak", "x.cs_", "x.cs~", "x.cs.disabled": renamed or switched off by hand
    static const char *const exts[] = {".cs3", ".cs4", ".csa", ".csi", ".cs"};
    for (size_t e = 0; e < sizeof(exts) / sizeof(exts[0]); ++e)
    {
        std::string ext(exts[e]);
        size_t at = n.rfind(ext);
        if (at == std::string::npos || at == 0)
            continue;
        size_t after = at + ext.size();
        if (after >= n.size())
            continue;
        char c = n[after];
        if (c == '.' || c == '_' || c == '~' || c == '-' || c == ' ' || c == '(')
            return "another extension after the script's (renamed or switched off)";
    }
    return NULL;
}

struct Entry
{
    int kind;
    std::string path, why;
};

class Report
{
public:
    Report() { Reset(); }

    void Reset()
    {
        for (int i = 0; i < KIND_COUNT; ++i)
            counts_[i] = 0;
        listed_.clear();
    }

    void Note(int kind, const std::string &path, const std::string &why)
    {
        if (kind < 0 || kind >= KIND_COUNT)
            return;
        if (counts_[kind]++ < kMaxListed)
        {
            Entry e;
            e.kind = kind;
            e.path = path;
            e.why = why;
            listed_.push_back(e);
        }
    }

    // a file the scan passed over (not a script, not policy): near_miss or archive; false for an ordinary file
    bool NoteFile(const std::string &path, const std::string &name)
    {
        if (IsArchiveName(name))
        {
            Note(ARCHIVE, path, "an archive is not extracted: extract the mod into the folder");
            return true;
        }
        const char *why = NearMissReason(name);
        if (why)
        {
            Note(NEAR_MISS, path, why);
            return true;
        }
        return false;
    }

    int Count(int kind) const { return kind >= 0 && kind < KIND_COUNT ? counts_[kind] : 0; }

    int Total() const
    {
        int n = 0;
        for (int i = 0; i < KIND_COUNT; ++i)
            if (i != DUPLICATE)
                n += counts_[i];
        return n;
    }

    const std::vector<Entry> &Listed() const { return listed_; }

    // the log's lines: each listed entry, a count per kind past the list, then the summary that says what a
    // missing script means
    std::vector<std::string> Lines(int found) const
    {
        std::vector<std::string> out;
        char buf[160];
        for (size_t i = 0; i < listed_.size(); ++i)
            out.push_back(std::string("not started (") + KindName(listed_[i].kind) + "): " + listed_[i].path + " - " +
                          listed_[i].why);
        for (int k = 0; k < KIND_COUNT; ++k)
            if (counts_[k] > kMaxListed)
            {
                snprintf(buf, sizeof(buf), "not started (%s): %d more", KindName(k), counts_[k] - kMaxListed);
                out.push_back(buf);
            }
        snprintf(buf, sizeof(buf),
                 "discovery: %d script%s found, %d file%s passed over; a script in neither list was not found "
                 "in CLEO/, cleo/ or modloader/",
                 found, found == 1 ? "" : "s", Total(), Total() == 1 ? "" : "s");
        out.push_back(buf);
        return out;
    }

private:
    int counts_[KIND_COUNT];
    std::vector<Entry> listed_;
};

}  // namespace cleo_discovery
