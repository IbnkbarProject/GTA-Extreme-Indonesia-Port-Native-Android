// v1.1.0 (55) P05: which plugins (.so/.asi), CLEO scripts and Lua scripts may run, decided BEFORE dlopen and before
// a script starts. The launcher's Plugin Manager writes <game>/.gtaind/plugins.conf:
//
//   gtaind-plugins 1
//   approve <sha256 hex> <path relative to the game folder>
//   disable <path relative to the game folder>
//
// No file: the v1.0.4 behaviour (everything found is run; an installation the launcher never prepared). A file
// without the header line is not trusted: nothing external runs (fail closed, said in the log and the status). With
// a file: a disabled path never runs; an approved path runs only while its bytes still have the approved hash
// (CHANGED otherwise); anything else waits for the player's approval (PENDING). Safe Mode (launch.json, P08) runs
// nothing external. Paths compare without case and with '/' separators. C++98, no game headers: host-tested
// (tests/cpp/test_plugin_policy.cpp) and mirrored in Java (PluginPolicyFile.java) with the same fixtures.
#ifndef GTAIND_PLUGIN_POLICY_H
#define GTAIND_PLUGIN_POLICY_H

#include <stddef.h>
#include <string.h>

#include <string>
#include <vector>

namespace plugin_policy
{

enum Decision
{
    LOAD,            // run it
    DISABLED,        // the player switched it off
    PENDING,         // never approved: waits for the player
    CHANGED,         // approved once, its bytes differ now
    SAFE_MODE,       // a Safe Mode launch runs nothing external
    INVALID_POLICY,  // plugins.conf is there but not readable as one: nothing external runs
    UNREADABLE       // the file could not be hashed (gone, unreadable, past the size limit)
};

inline const char *DecisionName(Decision d)
{
    switch (d) {
        case LOAD: return "allowed";
        case DISABLED: return "disabled";
        case PENDING: return "pending_approval";
        case CHANGED: return "changed_since_approval";
        case SAFE_MODE: return "safe_mode";
        case INVALID_POLICY: return "invalid_policy";
        default: return "unreadable";
    }
}

static const size_t kMaxEntries = 4096;
static const size_t kMaxPath = 1024;

// "./CLEO\\x.cs", "CLEO//X.CS" -> "cleo/x.cs"; a path outside the folder ("..") -> ""
inline std::string NormalizeRel(const std::string &path)
{
    std::string out;
    std::string part;
    std::vector<std::string> parts;
    for (size_t i = 0; i <= path.size(); i++) {
        char c = i < path.size() ? path[i] : '/';
        if (c == '\\')
            c = '/';
        if (c != '/') {
            part += (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
            continue;
        }
        if (part.empty() || part == ".") {
            part.clear();
            continue;
        }
        if (part == "..")
            return "";
        parts.push_back(part);
        part.clear();
    }
    for (size_t i = 0; i < parts.size(); i++) {
        if (i)
            out += '/';
        out += parts[i];
    }
    return out.size() > kMaxPath ? std::string() : out;
}

// path relative to the game folder: a relative path is the loader's (the working folder is the game's); an absolute
// one must sit under root (absolute too). "" when it is not under root.
inline std::string RelativeTo(const std::string &root, const std::string &path)
{
    bool absolute = !path.empty() && (path[0] == '/' || path[0] == '\\');
    if (!absolute)
        return NormalizeRel(path);
    std::string r = NormalizeRel(root), np = NormalizeRel(path);
    if (root.empty() || (root[0] != '/' && root[0] != '\\') || r.empty())
        return "";
    if (np.size() <= r.size() || np.compare(0, r.size(), r) != 0 || np[r.size()] != '/')
        return "";
    return np.substr(r.size() + 1);
}

inline bool IsHex64(const std::string &s)
{
    if (s.size() != 64)
        return false;
    for (size_t i = 0; i < 64; i++) {
        char c = s[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
            return false;
    }
    return true;
}

struct Approval
{
    std::string path;  // normalized
    std::string sha;   // lowercase hex
};

struct Policy
{
    bool present;    // plugins.conf exists
    bool valid;      // and has the header line
    bool safeMode;   // this launch is a Safe Mode one
    std::vector<Approval> approved;
    std::vector<std::string> disabled;
    int ignoredLines;

    Policy() : present(false), valid(false), safeMode(false), ignoredLines(0) {}
};

inline std::string Trim(const std::string &s)
{
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r'))
        a++;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r'))
        b--;
    return s.substr(a, b - a);
}

// text: plugins.conf's bytes (present = the file is there)
inline Policy Parse(const char *text, size_t size, bool present)
{
    Policy p;
    p.present = present;
    if (!present || !text)
        return p;
    size_t start = 0;
    bool first = true;
    for (size_t i = 0; i <= size; i++) {
        if (i < size && text[i] != '\n')
            continue;
        std::string line = Trim(std::string(text + start, i - start));
        start = i + 1;
        if (first) {
            // the header must be the first line (a BOM is not written by the launcher)
            first = false;
            if (line != "gtaind-plugins 1")
                return p;
            p.valid = true;
            continue;
        }
        if (line.empty() || line[0] == '#')
            continue;
        if (line.compare(0, 8, "approve ") == 0) {
            std::string rest = Trim(line.substr(8));
            size_t space = rest.find(' ');
            std::string sha = space == std::string::npos ? rest : rest.substr(0, space);
            std::string path = space == std::string::npos ? "" : NormalizeRel(Trim(rest.substr(space + 1)));
            for (size_t k = 0; k < sha.size(); k++)
                if (sha[k] >= 'A' && sha[k] <= 'F')
                    sha[k] = (char)(sha[k] - 'A' + 'a');
            if (!IsHex64(sha) || path.empty() || p.approved.size() >= kMaxEntries) {
                p.ignoredLines++;
                continue;
            }
            Approval a;
            a.path = path;
            a.sha = sha;
            p.approved.push_back(a);
        } else if (line.compare(0, 8, "disable ") == 0) {
            std::string path = NormalizeRel(Trim(line.substr(8)));
            if (path.empty() || p.disabled.size() >= kMaxEntries) {
                p.ignoredLines++;
                continue;
            }
            p.disabled.push_back(path);
        } else {
            p.ignoredLines++;
        }
    }
    return p;
}

// rel: the file's path relative to the game folder (any form); sha: its hash, or NULL when it could not be hashed
inline Decision Decide(const Policy &p, const std::string &rel, const char *sha)
{
    if (p.safeMode)
        return SAFE_MODE;
    if (!p.present)
        return LOAD;
    if (!p.valid)
        return INVALID_POLICY;
    std::string path = NormalizeRel(rel);
    for (size_t i = 0; i < p.disabled.size(); i++)
        if (p.disabled[i] == path)
            return DISABLED;
    if (!sha)
        return UNREADABLE;
    bool known = false;
    for (size_t i = 0; i < p.approved.size(); i++) {
        if (p.approved[i].path != path)
            continue;
        known = true;
        if (p.approved[i].sha == sha)
            return LOAD;
    }
    return known ? CHANGED : PENDING;
}

// whether Decide needs the file's hash (a hash is only read when it can change the answer)
inline bool NeedsHash(const Policy &p)
{
    return !p.safeMode && p.present && p.valid;
}

}  // namespace plugin_policy

#endif
