// v1.1.0 (55) P11: the native plugin API (pc_plugin_api.h, EXPERIMENTAL) on the game's side. asi_loader.cpp hands
// each plugin that exports GtaIndPluginGetApiVersion + GtaIndPluginInit its own function table (one per index, so a
// call knows whose it is without a context argument); the frame loop (osw_linux.cpp) calls PortPluginApiFrame.
// Nothing here gives a plugin a game pointer: text on the HUD (through the MoonLoader render queue, owners 40..47),
// the frame rate, game time, its own settings file and two callbacks.
#include "plugin_api.h"
#include "plugin_api_state.h"
#include "asi_clock.h"
#ifdef __ANDROID__
#include "cleo_input.h"
#include "cleo.h"
#endif

#include <stdio.h>

#include <string>

#include "Core/Timer.h"

extern "C" int PortFrameRate(void);
#ifdef __ANDROID__
extern "C" int PortMoonPluginText(int plugin, float x, float y, unsigned argb, float sizePx, const char *text);
#else
// the desktop build has no MoonLoader render queue: the lines are kept, not drawn
static int PortMoonPluginText(int, float, float, unsigned, float, const char *) { return 0; }
#endif

namespace
{
plugin_api::PluginApiState gState;
AsiClock clockLease;
bool inFrame = false;

int KeyDown(int vk)
{
#ifdef __ANDROID__
    return inFrame && vk > 0 && vk < 256 && !PortIsDyomTyping() && PortCleoIsVirtualKeyDown(vk);
#else
    (void)vk;
    return 0;
#endif
}
int SlowMotion(float scale) { return inFrame && clockLease.Request(scale); }

void LogFor(int i, const char *text)
{
    if (!gState.Valid(i) || !text)
        return;
    fprintf(stderr, "asi-api: %s: %.400s\n", gState.Get(i).name.c_str(), text);
}

template <int N> void Log(const char *text) { LogFor(N, text); }
template <int N> int HudText(int slot, float x, float y, unsigned argb, float size, const char *text)
{
    return gState.SetText(N, slot, x, y, argb, size, text) ? 1 : 0;
}
template <int N> void HudClear(int slot) { gState.ClearText(N, slot); }
int Fps() { return PortFrameRate(); }
unsigned GameTime() { return CTimer::m_snTimeInMilliseconds; }
template <int N> int ConfigInt(const char *key, int fallback) { return gState.ConfigInt(N, key, fallback); }
template <int N> int ConfigText(const char *key, char *out, int cap) { return gState.ConfigText(N, key, out, cap); }
template <int N> void OnFrame(GtaIndFrameCallback cb, void *user) { gState.SetFrame(N, cb, user); }
template <int N> void OnPause(GtaIndPauseCallback cb, void *user) { gState.SetPause(N, cb, user); }

template <int N> GtaIndPluginApi Table()
{
    GtaIndPluginApi t;
    t.size = sizeof(GtaIndPluginApi);
    t.version = GTAIND_PLUGIN_API_VERSION;
    t.log = Log<N>;
    t.hud_text = HudText<N>;
    t.hud_clear = HudClear<N>;
    t.fps = Fps;
    t.game_time_ms = GameTime;
    t.config_int = ConfigInt<N>;
    t.config_text = ConfigText<N>;
    t.on_frame = OnFrame<N>;
    t.on_pause = OnPause<N>;
    t.key_down = KeyDown;
    t.slow_motion = SlowMotion;
    return t;
}

GtaIndPluginApi gTables[plugin_api::MAX_PLUGINS] = {Table<0>(), Table<1>(), Table<2>(), Table<3>(),
                                                    Table<4>(), Table<5>(), Table<6>(), Table<7>()};

struct Calls
{
    void Frame(int, GtaIndFrameCallback cb, void *user) { inFrame = true; cb(user); inFrame = false; }
    void Pause(int, GtaIndPauseCallback cb, int paused, void *user) { cb(paused, user); }
};

std::string ReadSmall(const std::string &path)
{
    std::string text;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return text;
    char buf[4096];
    size_t n;
    while (text.size() < plugin_api::CONFIG_BYTES && (n = fread(buf, 1, sizeof(buf), f)) > 0)
        text.append(buf, n);
    fclose(f);
    return text;
}
}  // namespace

const GtaIndPluginApi *PortPluginApiRegister(const std::string &path, int *index)
{
    size_t slash = path.find_last_of('/');
    std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
    size_t dot = path.find_last_of('.');
    std::string ini = (dot != std::string::npos && (slash == std::string::npos || dot > slash) ? path.substr(0, dot)
                                                                                                : path) + ".ini";
    int i = gState.Register(name, ReadSmall(ini));
    if (index)
        *index = i;
    return i < 0 ? NULL : &gTables[i];
}

void PortPluginApiUnregister(int index)
{
    gState.Unregister(index);
}

int PortPluginApiCount()
{
    return gState.Count();
}

void PortPluginApiFrame(bool inPlay, bool paused)
{
    if (!gState.Count())
        return;  // no plugin took the API: one check a frame
    Calls calls;
    float restored = clockLease.Begin(CTimer::GetTimeScale(), inPlay && !paused);
    if (restored != CTimer::GetTimeScale()) CTimer::SetTimeScale(restored);
    gState.Frame(inPlay, paused, calls);
    float scaled = clockLease.End(CTimer::GetTimeScale());
    if (scaled != CTimer::GetTimeScale()) CTimer::SetTimeScale(scaled);
    if (!inPlay || paused)
        return;  // the queue is not committed while paused: nothing is added then
    for (int i = 0; i < plugin_api::MAX_PLUGINS; ++i) {
        if (!gState.Valid(i))
            continue;
        const plugin_api::Plugin &p = gState.Get(i);
        for (int s = 0; s < GTAIND_PLUGIN_HUD_SLOTS; ++s)
            if (p.slots[s].used)
                PortMoonPluginText(i, p.slots[s].x, p.slots[s].y, p.slots[s].argb, p.slots[s].size, p.slots[s].text);
    }
}
