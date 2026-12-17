// The launcher's Shadows setting, for Android: GateActivity writes "shadows=off|low|high" to launcher.conf and main.c
// passes it on as GTASA_PORT_SHADOWS. Desktop builds keep PC's full path.
//
// 0 off: neither the map's baked shadows nor the stored ones (object, tree, pole, light) are drawn, and no real-time
// shadow camera is rendered.
// 1 low (Android's default): the baked map shadows are skipped, the real-time shadow pool is 8 instead of 16, the
// resample is 32 x 32 with one blur pass and each shadow's camera updates every other frame.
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
// v1.0.0 (v43): the in-game PENGATURAN LAUNCHER changes it live (JNI, the UI thread), so it is atomic (the GCC builtins:
// this file is C++98). The callers ask every frame; CRealTimeShadowManager::Update rebuilds its pool when it changes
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
    PortShadowQuality();  // the launcher's value read first, so the log says what changed
    int was = __atomic_exchange_n(&gShadowQuality, quality, __ATOMIC_ACQ_REL);
    if (was != quality) {
        static const char *const names[3] = {"off", "low", "high"};
        fprintf(stderr, "[shadows] quality: %s -> %s (live)\n", was >= 0 && was <= 2 ? names[was] : "?", names[quality]);
    }
}
