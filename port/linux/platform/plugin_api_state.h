// v1.1.0 (55) P11: the native plugin API's decisions and state, without the game (host-tested by
// tests/cpp/test_asi_plugin_api.cpp). asi_loader.cpp asks PlanAsiLoad what to call after dlopen; plugin_api.cpp keeps
// one PluginApiState for every plugin that took the API (pc_plugin_api.h).
#ifndef GTAIND_PLUGIN_API_STATE_H
#define GTAIND_PLUGIN_API_STATE_H

#include "pc_plugin_api.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include <string>

namespace plugin_api {

// ---- what to call after dlopen ----

struct AsiExports
{
    bool initializeAsi;   // InitializeASI
    bool getApiVersion;   // GtaIndPluginGetApiVersion
    bool apiInit;         // GtaIndPluginInit
    unsigned apiVersion;  // what GtaIndPluginGetApiVersion returned (when exported)
};

struct AsiPlan
{
    bool callApi;         // GtaIndPluginInit(table)
    bool callInitialize;  // InitializeASI(), exactly as before v55
    bool failed;          // nothing to call: noted "failed" with reason
    const char *reason;   // why the API path was not taken ("" when it was, or the plugin has none)
};

inline unsigned Major(unsigned version)
{
    return version >> 16;
}

// InitializeASI is never made to depend on the API: a plugin built for v1.0.x loads as it did
inline AsiPlan PlanAsiLoad(const AsiExports &e)
{
    AsiPlan p;
    p.callInitialize = e.initializeAsi;
    p.callApi = false;
    p.reason = "";
    if (e.getApiVersion && e.apiInit) {
        if (Major(e.apiVersion) == GTAIND_PLUGIN_API_MAJOR)
            p.callApi = true;
        else
            p.reason = "plugin API major version not supported";
    } else if (e.getApiVersion || e.apiInit) {
        p.reason = "plugin API exports incomplete (needs GtaIndPluginGetApiVersion and GtaIndPluginInit)";
    }
    p.failed = !p.callApi && !p.callInitialize;
    if (p.failed && !*p.reason)
        p.reason = "no InitializeASI export";
    return p;
}

// ---- the plugins that took the API ----

enum
{
    MAX_PLUGINS = 8,  // plugin_api.cpp has one function table per index
    MAX_CONFIG = 64,  // keys per plugin
    CONFIG_BYTES = 16384
};

struct Slot
{
    bool used;
    float x, y, size;
    unsigned argb;
    char text[GTAIND_PLUGIN_HUD_TEXT + 1];
};

struct Plugin
{
    bool used;
    std::string name;  // the file name, for the log
    Slot slots[GTAIND_PLUGIN_HUD_SLOTS];
    std::string keys[MAX_CONFIG], values[MAX_CONFIG];
    int configCount;
    GtaIndFrameCallback frame;
    void *frameUser;
    GtaIndPauseCallback pause;
    void *pauseUser;
};

inline bool FiniteIn(float v, float lo, float hi)
{
    return v == v && v >= lo && v <= hi;
}

inline std::string TrimText(const std::string &t)
{
    size_t a = t.find_first_not_of(" \t\r\n");
    if (a == std::string::npos)
        return std::string();
    size_t b = t.find_last_not_of(" \t\r\n");
    return t.substr(a, b - a + 1);
}

class PluginApiState
{
public:
    PluginApiState()
    {
        Clear();
    }

    void Clear()
    {
        for (int i = 0; i < MAX_PLUGINS; ++i)
            Reset(plugins_[i]);
        paused_ = false;
    }

    // a plugin that is about to get the table: its index, or -1 when every table is taken. config: the text of its
    // <name>.ini (empty when there is none), key=value lines; [sections], ';' and '#' lines are skipped
    int Register(const std::string &name, const std::string &config)
    {
        for (int i = 0; i < MAX_PLUGINS; ++i) {
            if (plugins_[i].used)
                continue;
            Plugin &p = plugins_[i];
            Reset(p);
            p.used = true;
            p.name = name;
            ParseConfig(p, config.size() > CONFIG_BYTES ? config.substr(0, CONFIG_BYTES) : config);
            return i;
        }
        return -1;
    }

    // a plugin whose GtaIndPluginInit refused: its table index is free again, nothing of it is called
    void Unregister(int i)
    {
        if (Valid(i))
            Reset(plugins_[i]);
    }

    bool Valid(int i) const
    {
        return i >= 0 && i < MAX_PLUGINS && plugins_[i].used;
    }

    const Plugin &Get(int i) const
    {
        return plugins_[i];
    }

    int Count() const
    {
        int n = 0;
        for (int i = 0; i < MAX_PLUGINS; ++i)
            n += plugins_[i].used;
        return n;
    }

    bool SetText(int i, int slot, float x, float y, unsigned argb, float size, const char *text)
    {
        if (!Valid(i) || slot < 0 || slot >= GTAIND_PLUGIN_HUD_SLOTS || !text || !*text || !FiniteIn(x, 0, 1)
            || !FiniteIn(y, 0, 1) || !FiniteIn(size, 8, 96))
            return false;
        Slot &s = plugins_[i].slots[slot];
        s.used = true;
        s.x = x;
        s.y = y;
        s.size = size;
        s.argb = argb;
        size_t n = 0;
        // one printable line
        for (; text[n] && n < GTAIND_PLUGIN_HUD_TEXT; ++n)
            s.text[n] = (unsigned char)text[n] < 32 ? ' ' : text[n];
        s.text[n] = 0;
        return true;
    }

    void ClearText(int i, int slot)
    {
        if (Valid(i) && slot >= 0 && slot < GTAIND_PLUGIN_HUD_SLOTS)
            plugins_[i].slots[slot].used = false;
    }

    int ConfigInt(int i, const char *key, int fallback) const
    {
        const std::string *v = Find(i, key);
        if (!v || v->empty())
            return fallback;
        char *end = NULL;
        errno = 0;
        long n = strtol(v->c_str(), &end, 0);  // a 32-bit long (armeabi-v7a) saturates: ERANGE
        if (!end || *end || errno == ERANGE || n > 2147483647L || n < -2147483647L - 1)
            return fallback;
        return (int)n;
    }

    int ConfigText(int i, const char *key, char *out, int cap) const
    {
        const std::string *v = Find(i, key);
        if (!v)
            return -1;
        if (out && cap > 0) {
            size_t n = v->size() < (size_t)(cap - 1) ? v->size() : (size_t)(cap - 1);
            memcpy(out, v->data(), n);
            out[n] = 0;
        }
        return (int)v->size();
    }

    void SetFrame(int i, GtaIndFrameCallback cb, void *user)
    {
        if (!Valid(i))
            return;
        plugins_[i].frame = cb;
        plugins_[i].frameUser = cb ? user : NULL;
    }

    void SetPause(int i, GtaIndPauseCallback cb, void *user)
    {
        if (!Valid(i))
            return;
        plugins_[i].pause = cb;
        plugins_[i].pauseUser = cb ? user : NULL;
    }

    // the frame: the pause callbacks when the pause changed, then (in play, not paused) the frame callbacks
    template <class Sink>
    void Frame(bool inPlay, bool paused, Sink &sink)
    {
        if (paused != paused_) {
            paused_ = paused;
            for (int i = 0; i < MAX_PLUGINS; ++i)
                if (plugins_[i].used && plugins_[i].pause)
                    sink.Pause(i, plugins_[i].pause, paused ? 1 : 0, plugins_[i].pauseUser);
        }
        if (!inPlay || paused)
            return;
        for (int i = 0; i < MAX_PLUGINS; ++i)
            if (plugins_[i].used && plugins_[i].frame)
                sink.Frame(i, plugins_[i].frame, plugins_[i].frameUser);
    }

private:
    static void Reset(Plugin &p)
    {
        p.used = false;
        p.name.clear();
        memset(p.slots, 0, sizeof(p.slots));
        for (int k = 0; k < MAX_CONFIG; ++k) {
            p.keys[k].clear();
            p.values[k].clear();
        }
        p.configCount = 0;
        p.frame = NULL;
        p.frameUser = NULL;
        p.pause = NULL;
        p.pauseUser = NULL;
    }

    static void ParseConfig(Plugin &p, const std::string &text)
    {
        size_t at = 0;
        while (at < text.size() && p.configCount < MAX_CONFIG) {
            size_t end = text.find('\n', at);
            std::string line = TrimText(text.substr(at, end == std::string::npos ? std::string::npos : end - at));
            at = end == std::string::npos ? text.size() : end + 1;
            if (line.empty() || line[0] == ';' || line[0] == '#' || line[0] == '[')
                continue;
            size_t eq = line.find('=');
            if (eq == std::string::npos)
                continue;
            std::string key = TrimText(line.substr(0, eq));
            if (key.empty())
                continue;
            bool known = false;
            for (int k = 0; k < p.configCount; ++k)
                if (p.keys[k] == key) {
                    p.values[k] = TrimText(line.substr(eq + 1));  // a later line wins
                    known = true;
                }
            if (known)
                continue;
            p.keys[p.configCount] = key;
            p.values[p.configCount] = TrimText(line.substr(eq + 1));
            ++p.configCount;
        }
    }

    const std::string *Find(int i, const char *key) const
    {
        if (!Valid(i) || !key)
            return NULL;
        for (int k = 0; k < plugins_[i].configCount; ++k)
            if (plugins_[i].keys[k] == key)
                return &plugins_[i].values[k];
        return NULL;
    }

    Plugin plugins_[MAX_PLUGINS];
    bool paused_;
};

}  // namespace plugin_api

#endif
