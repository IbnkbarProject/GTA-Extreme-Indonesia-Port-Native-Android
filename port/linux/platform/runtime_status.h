// v1.1.0 (55) P05: what the game really did with each plugin and script this session, for the launcher's Plugin
// Manager: <game>/.gtaind/runtime_status.json. It names the session (launch.json's sessionId), the installation,
// the build (versionCode, libmain's build-id) and Safe Mode, then one entry per file: kind (asi, cleo, lua), path
// (relative to the game folder), state (loaded, running, failed, disabled, pending_approval, ...) and a reason.
// The launcher shows a state only when the sessionId is the one it launched; a file found is never "loaded" by
// itself. Bounded (kMaxEntries, then a dropped count). C++98, no game headers: host-tested.
#ifndef GTAIND_RUNTIME_STATUS_H
#define GTAIND_RUNTIME_STATUS_H

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

namespace runtime_status
{

static const size_t kMaxEntries = 1024;
static const size_t kMaxText = 512;

inline std::string Quote(const std::string &text)
{
    std::string out = "\"";
    size_t n = text.size() > kMaxText ? kMaxText : text.size();
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)text[i];
        if (c == '"' || c == '\\') {
            out += '\\';
            out += (char)c;
        } else if (c == '\n') {
            out += "\\n";
        } else if (c == '\r') {
            out += "\\r";
        } else if (c == '\t') {
            out += "\\t";
        } else if (c < 0x20) {
            char buf[8];
            sprintf(buf, "\\u%04x", c);
            out += buf;
        } else {
            out += (char)c;
        }
    }
    return out + "\"";
}

struct Entry
{
    std::string kind, path, state, reason;
};

class Collector
{
  public:
    Collector() : dropped_(0) {}

    void Clear()
    {
        entries_.clear();
        dropped_ = 0;
    }

    // a file's state: the last note for (kind, path) wins
    void Note(const char *kind, const std::string &path, const char *state, const std::string &reason)
    {
        for (size_t i = 0; i < entries_.size(); i++) {
            if (entries_[i].kind == kind && entries_[i].path == path) {
                entries_[i].state = state;
                entries_[i].reason = reason;
                return;
            }
        }
        if (entries_.size() >= kMaxEntries) {
            dropped_++;
            return;
        }
        Entry e;
        e.kind = kind;
        e.path = path;
        e.state = state;
        e.reason = reason;
        entries_.push_back(e);
    }

    size_t Size() const { return entries_.size(); }
    unsigned Dropped() const { return dropped_; }
    const Entry &At(size_t i) const { return entries_[i]; }

    std::string Json(const std::string &session, const std::string &installation, int versionCode,
                     const std::string &buildId, bool safeMode, const std::string &stage, long long writtenAt) const
    {
        std::string out = "{\n  \"schemaVersion\": 1,\n  \"sessionId\": " + Quote(session) +
                          ",\n  \"installationId\": " + Quote(installation);
        char buf[96];
        sprintf(buf, ",\n  \"versionCode\": %d", versionCode);
        out += buf;
        out += ",\n  \"buildId\": " + Quote(buildId);
        out += std::string(",\n  \"safeMode\": ") + (safeMode ? "true" : "false");
        out += ",\n  \"stage\": " + Quote(stage);
        sprintf(buf, ",\n  \"writtenAt\": %lld,\n  \"dropped\": %u,\n  \"entries\": [", writtenAt, dropped_);
        out += buf;
        for (size_t i = 0; i < entries_.size(); i++) {
            const Entry &e = entries_[i];
            out += i ? ",\n    " : "\n    ";
            out += "{\"kind\": " + Quote(e.kind) + ", \"path\": " + Quote(e.path) + ", \"state\": " +
                   Quote(e.state) + ", \"reason\": " + Quote(e.reason) + "}";
        }
        out += entries_.empty() ? "]\n}\n" : "\n  ]\n}\n";
        return out;
    }

  private:
    std::vector<Entry> entries_;
    unsigned dropped_;
};

}  // namespace runtime_status

#endif
