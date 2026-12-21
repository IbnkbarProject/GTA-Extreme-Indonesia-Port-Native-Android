// v1.1.0 (56) P10: the cacmods adapter (asi_adapters.h kCacmodsFeatures): cacmods.asi's features this game can give,
// written natively over adapter_services.h; cacmods.asi itself is never loaded. Decisions in cacmods_policy.h.
// OFF by default (launcher.conf cacmods=1, only for an installation whose cacmods.asi matches the fingerprint), never in
// Safe Mode, one check a frame while off.
#include "adapter_services.h"
#include "cacmods_policy.h"

#include <stdio.h>

#if defined(__GNUC__)
#define ADAPTER_ATOMIC_XCHG(p, v) __atomic_exchange_n((p), (v), __ATOMIC_ACQ_REL)
#define ADAPTER_ATOMIC_CAS(p, e, v) __atomic_compare_exchange_n((p), (e), (v), false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)
#define ADAPTER_ATOMIC_STORE(p, v) __atomic_store_n((p), (v), __ATOMIC_RELEASE)
#define ADAPTER_ATOMIC_LOAD(p) __atomic_load_n((p), __ATOMIC_ACQUIRE)
#endif

namespace {

cacmods::Adapter gCacmods;
int gState;      // 0: not read; 1: off; 2: on. Written by the game thread only (once), read by the UI thread
// up to 8 commands from the UI thread: one int each, 0 = empty
int gQueue[8];
d2d::List gDraw;

// the game thread only: the first call reads launcher.conf's keys and configures the adapter
bool On()
{
    if (gState == 0)
    {
        cacmods::Config c = cacmods::Parse(
            PortSvcEnv("GTASA_PORT_CACMODS"), PortSvcEnv("GTASA_PORT_CACMODS_WEATHER"),
            PortSvcEnv("GTASA_PORT_CACMODS_HOUR"), PortSvcEnv("GTASA_PORT_CACMODS_MINUTE"),
            PortSvcEnv("GTASA_PORT_CACMODS_LOCK"), PortSvcEnv("GTASA_PORT_CACMODS_THERMAL"),
            PortSvcEnv("GTASA_PORT_CACMODS_DAMAGE"), PortSvcEnv("GTASA_PORT_CACMODS_DAMAGE_MS"),
            PortSvcEnv("GTASA_PORT_CACMODS_FPS"));
        gCacmods.Configure(c);
        bool safe = PortSvcSafeMode();
        ADAPTER_ATOMIC_STORE(&gState, gCacmods.Enabled(safe) ? 2 : 1);  // published after Configure
        if (c.enabled) {
            char line[160];
            snprintf(line, sizeof(line), "%s (weather %d, hour %d:%02d%s, thermal %d, damage %d %dms, fps %d)",
                     safe ? "blocked by Safe Mode" : "on", c.weather, c.hour, c.minute, c.lockTime ? " locked" : "",
                     c.thermal ? 1 : 0, c.damage ? 1 : 0, c.damageMs, c.liveFps ? 1 : 0);
            PortSvcLog("cacmods", line);
        }
    }
    return gState == 2;
}

void Apply(const cacmods::Actions &a)
{
    if (a.forceWeather >= 0)
        PortSvcForceWeather(a.forceWeather);
    else if (a.releaseWeather)
        PortSvcReleaseWeather();
    if (a.setHour >= 0)
        PortSvcSetClock(a.setHour, a.setMinute);
    if (a.infrared >= 0)
        PortSvcSetInfrared(a.infrared != 0);
}

}  // namespace

// the UI thread (the cheat menu opening): only reads; before the game's first frame the adapter is not on yet
extern "C" int PortAdapterActive() { return ADAPTER_ATOMIC_LOAD(&gState) == 2 ? 1 : 0; }

extern "C" void PortAdapterCommand(int command)
{
    if (command <= 0)
        return;
    for (int i = 0; i < 8; i++)
    {
        int empty = 0;
        if (ADAPTER_ATOMIC_CAS(&gQueue[i], &empty, command))
            return;
    }
    // a full queue drops the tap (eight taps inside one frame)
}

void PortAdapterFrame(bool inPlay, bool paused)
{
    if (!On())
        return;
    if (!inPlay || paused)
        return;
    int hour, minute;
    PortSvcClock(&hour, &minute);
    for (int i = 0; i < 8; i++)
    {
        int command = ADAPTER_ATOMIC_XCHG(&gQueue[i], 0);
        if (command)
            gCacmods.Command(command, hour);
    }
    unsigned now = PortSvcGameMs();
    Apply(gCacmods.Frame(now, PortSvcForcedWeather(), hour, minute, PortSvcInfrared()));
    // the HUD lines, at the left a third of the way down (clear of the radar and the money)
    const cacmods::Config &c = gCacmods.config();
    char lines[cacmods::HISTORY + 1][48];
    int n = 0;
    if (c.liveFps)
        cacmods::Adapter::FpsLine(PortSvcFps(), lines[n++], 48);
    if (c.damage)
        n += gCacmods.DamageLines(now, lines + n, cacmods::HISTORY);
    if (n == 0)
        return;
    gDraw.Begin();
    const float x = 0.012f, y = 0.30f, size = 18.0f;
    gDraw.Push();
    gDraw.SetAlpha(0.85f);
    for (int i = 0; i < n; i++)
        gDraw.Text(x, y + 0.035f * i, size, i == 0 && c.liveFps ? 0xFF7CFC9Au : 0xFFFFD27Fu, lines[i]);
    gDraw.Pop();
    PortSvcDraw(gDraw);
}

void PortAdapterDamage(float amount, float victimHealth, bool killed)
{
    if (gState != 2)
        return;  // off (or not read yet: the first frame reads it)
    gCacmods.Damage(amount, victimHealth, killed, PortSvcGameMs());
}
