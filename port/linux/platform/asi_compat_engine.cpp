// EOL (65) P08/P09: Android/Linux engine wiring for asi_compat_engine.h.
#include "asi_compat_engine.h"
#include "adapter_services.h"
#include "plugin_runtime.h"

#include <stdio.h>
#include <stdlib.h>

#ifdef __ANDROID__
#include "cleo.h"
#include "cleo_input.h"
#endif

#include "Core/Timer.h"

namespace {

class GameServices : public asi_compat::Services {
public:
    virtual int Fps() { return (int)PortSvcFps(); }
    virtual bool KeyDown(int vk) {
#ifdef __ANDROID__
        return vk > 0 && vk < 256 && PortCleoIsVirtualKeyDown(vk) != 0;
#else
        (void)vk;
        return false;
#endif
    }
    virtual bool IsDyomTyping() {
#ifdef __ANDROID__
        return PortIsDyomTyping() != 0;
#else
        return false;
#endif
    }
    virtual void ForceWeather(int type) { PortSvcForceWeather(type); }
    virtual void ReleaseWeather() { PortSvcReleaseWeather(); }
    virtual void SetClock(int hour, int minute) { PortSvcSetClock(hour, minute); }
    virtual bool Infrared() { return PortSvcInfrared(); }
    virtual void SetInfrared(bool on) { PortSvcSetInfrared(on); }
    virtual float TimeScale() { return CTimer::GetTimeScale(); }
    virtual void SetTimeScale(float scale) { CTimer::SetTimeScale(scale); }
    virtual void DrawHudText(float x, float y, unsigned argb, float sizePx, const char *text) {
        d2d::List list;
        list.Begin();
        list.Text(x, y, argb, sizePx, text);
        PortSvcDraw(list);
    }
    virtual void ApplyHudColor(int slot, unsigned rgb) {
        if (slot >= 0 && slot < 3) {
            asi_visuals::current.hud = true;
            asi_visuals::current.rgb[slot] = rgb & 0xFFFFFFu;
        }
    }
    virtual void ApplyHudAlpha(int alpha) {
        if (alpha >= 0 && alpha <= 255) {
            asi_visuals::current.hud = true;
            asi_visuals::current.alpha = alpha;
        }
    }
    virtual void ApplyCameraOffset(int weaponIdx, int dist, int side, int lift) {
        if (weaponIdx >= 0 && weaponIdx < asi_visuals::COUNT) {
            asi_visuals::current.aim = true;
            asi_visuals::current.distance[weaponIdx] = dist;
            asi_visuals::current.side[weaponIdx] = side;
            asi_visuals::current.lift[weaponIdx] = lift;
        }
    }
    virtual void RestoreVisualDefaults() {
        asi_visuals::current = asi_visuals::Settings();
    }
    virtual void NoteStatus(const char *profileId, const char *state, const char *reason) {
        PortRuntimeNote("asi_profile", profileId ? profileId : "", state ? state : "", reason ? reason : "");
    }
    virtual void FlushStatus() {
        PortRuntimeFlush("asi_profile");
    }
};

asi_compat::Engine gEngine;
GameServices gServices;

} // namespace

extern "C" void PortAsiCompatInit(const char *profilePath, bool safeMode, bool loadPlugins) {
    gEngine.Reset();
    if (safeMode || !loadPlugins || !profilePath || !*profilePath) {
        return;
    }
    FILE *f = fopen(profilePath, "rb");
    if (!f) {
        fprintf(stderr, "[asi-compat] profile file missing: %s\n", profilePath);
        return;
    }
    char buf[32768];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;
    int loaded = gEngine.LoadBuffer(buf, safeMode, loadPlugins);
    if (loaded > 0) {
        gEngine.Activate(gServices);
        fprintf(stderr, "[asi-compat] activated %d validated profile(s)\n", loaded);
    }
}

extern "C" void PortAsiCompatFrame(bool inPlay, bool paused) {
    if (!gEngine.IsEnabled()) return;
    gEngine.OnFrame(inPlay, paused, gServices);
}

extern "C" void PortAsiCompatShutdown() {
    if (!gEngine.IsEnabled()) return;
    gEngine.Shutdown(gServices);
}
