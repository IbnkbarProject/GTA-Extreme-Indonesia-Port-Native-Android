// The launcher's Shadows setting, for Android: GateActivity writes "shadows=off|low|high" to launcher.conf and main.c
// passes it on as GTASA_PORT_SHADOWS. Desktop builds keep PC's full path.
//
// 0 off: neither the map's baked shadows nor the stored ones (object, tree, pole, light) are drawn, and no real-time
// shadow camera is rendered.
// 1 low (Android's default): ground contact textures, no real-time pool or static pass.
// 2 high: PC's own path: baked shadows, 16 real-time shadows, 64 x 64 resample, four blur passes, every frame.
//
// With no GTASA_PORT_SHADOWS, a GTASA_PORT_GFX_PRESET (perf_tuning.cpp) picks it: potato off, balanced low, high high.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern "C" int PortPerfPresetShadows();

static int ReadShadowQuality()
{
    const char *setting = getenv("GTASA_PORT_SHADOWS");
    if (setting == NULL || !*setting) {
        int preset = PortPerfPresetShadows();
        if (preset >= 0)
            return preset;
    }
#if defined(__ANDROID__)
    if (setting != NULL) {
        if (strcmp(setting, "off") == 0)
            return 0;
        if (strcmp(setting, "high") == 0)
            return 2;
    }
    return 1;
#else
    return 2;
#endif
}

// Phase 7H: read once (main.c sets the variables before the game starts): the shadow code asks per shadow.
// Publish UI changes once at the start of Idle. A caster and its renderer must see the same quality.
static int gPendingShadowQuality = -1;
static int gShadowQuality = -1;

extern "C" int PortShadowQuality()
{
    int quality = __atomic_load_n(&gShadowQuality, __ATOMIC_ACQUIRE);
    if (quality < 0) {
        int read = ReadShadowQuality();
        int expected = -1;
        // a live value set meanwhile wins over the launcher's
        if (__atomic_compare_exchange_n(&gShadowQuality, &expected, read, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
            quality = read;
        else
            quality = expected;
    }
    return quality;
}

extern "C" void PortSetShadowQuality(int quality)
{
    if (quality < 0)
        quality = 0;
    if (quality > 2)
        quality = 2;
    __atomic_store_n(&gPendingShadowQuality, quality, __ATOMIC_RELEASE);
}

extern "C" int PortRequestedShadowQuality()
{
    int pending = __atomic_load_n(&gPendingShadowQuality, __ATOMIC_ACQUIRE);
    return pending >= 0 ? pending : __atomic_load_n(&gShadowQuality, __ATOMIC_ACQUIRE);
}

extern "C" int PortBeginShadowFrame()
{
    int was = PortShadowQuality();
    int quality = __atomic_exchange_n(&gPendingShadowQuality, -1, __ATOMIC_ACQ_REL);
    if (quality < 0)
        quality = was;
    static bool logged = false;
    if (!logged || was != quality) {
        __atomic_store_n(&gShadowQuality, quality, __ATOMIC_RELEASE);
        static const char *const modes[] = {"off", "low-contact", "high"};
        fprintf(stderr, "[shadows] frame mode=%s cameras=%s\n", modes[quality], quality == 2 ? "on" : "off");
        logged = true;
    }
    return was != quality;
}
