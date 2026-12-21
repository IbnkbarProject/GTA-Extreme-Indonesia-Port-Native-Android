// perf_tuning.cpp: the launcher's GRAPHICS performance knobs (Phase 7D). See perf_tuning.h.
#include "perf_tuning.h"
#include "adaptive_quality.h"
#include "aerial_policy.h"  // v1.1.0 (56) P05

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

extern "C" int PortShadowQuality();  // shadow_quality.cpp
static adaptive_quality::Controller &Adaptive();  // v1.1.0 (55) P02: below

namespace perf {

// Phase 7H: Android's draw distance is the same native optimum for every preset (the launcher no longer offers a
// choice; GTASA_PORT_DRAW_DIST still overrides it). A desktop build keeps the presets' own
#if defined(__ANDROID__) || defined(PORT_PERF_MOBILE_TEST)
static const int kPresetDrawDist[3] = {NATIVE_DRAW_DIST_PERCENT, NATIVE_DRAW_DIST_PERCENT, NATIVE_DRAW_DIST_PERCENT};
#else
static const int kPresetDrawDist[3] = {55, 100, 100};
#endif

Settings PresetSettings(int preset)
{
    Settings s;
    s.preset = preset;
    s.texCapSet = false;
    switch (preset) {
    case PRESET_POTATO:
        s.postFx = false;
        s.plants = false;
        s.reflections = false;
        s.drawDistPercent = kPresetDrawDist[PRESET_POTATO];
        s.lowTraffic = true;
        s.texCap = 512;
        s.shadows = 0;
        s.colorFilter = false;
        break;
    case PRESET_BALANCED:
        s.postFx = false;
        s.plants = true;
        s.reflections = true;
        s.drawDistPercent = kPresetDrawDist[PRESET_BALANCED];
        s.lowTraffic = false;
        s.texCap = 0;
        s.shadows = 1;
        s.colorFilter = true;
        break;
    default:
        s.preset = PRESET_HIGH;
        s.postFx = true;
        s.plants = true;
        s.reflections = true;
        s.drawDistPercent = kPresetDrawDist[PRESET_HIGH];
        s.lowTraffic = false;
        s.texCap = 0;
        s.shadows = 2;
        s.colorFilter = true;
        break;
    }
    return s;
}

namespace {

bool Equals(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return false;
    }
    return *a == *b;
}

// "1"/"on"/"true"/"yes" or "0"/"off"/"false"/"no"; anything else keeps the fallback
bool Flag(const char *value, bool fallback)
{
    if (!value || !*value)
        return fallback;
    if (Equals(value, "1") || Equals(value, "on") || Equals(value, "true") || Equals(value, "yes"))
        return true;
    if (Equals(value, "0") || Equals(value, "off") || Equals(value, "false") || Equals(value, "no"))
        return false;
    return fallback;
}

bool Int(const char *value, int *out)
{
    if (!value || !*value)
        return false;
    char *end = NULL;
    long v = strtol(value, &end, 10);
    if (end == value || *end != '\0' || v < -1000000 || v > 1000000)
        return false;
    *out = (int)v;
    return true;
}

// a name's case-folded copy, for the exemption test
void Lower(const char *in, char *out, size_t size)
{
    size_t i = 0;
    for (; in && in[i] && i + 1 < size; i++)
        out[i] = (char)tolower((unsigned char)in[i]);
    out[i] = '\0';
}

bool StartsWith(const char *s, const char *prefix)
{
    return strncmp(s, prefix, strlen(prefix)) == 0;
}

} // namespace

Settings Parse(const char *preset, const char *postFx, const char *plants, const char *reflections,
               const char *drawDist, const char *traffic, const char *texCap, const char *colorFilter,
               const char *shadows)
{
    // no preset at all: PC's own look (a desktop build). Phase 7G: a named preset that is not one of the three (the
    // launcher's "custom", written as soon as one knob differs from its preset) starts from balanced, never from high:
    // 7F's KENTANG + normal traffic ran with high's 72 moving fog, 5 fog loops, 64 clouds and MSAA
    int which = PRESET_HIGH;
    bool custom = false;
    if (preset && *preset) {
        if (Equals(preset, "potato") || Equals(preset, "kentang") || Equals(preset, "low"))
            which = PRESET_POTATO;
        else if (Equals(preset, "balanced") || Equals(preset, "seimbang") || Equals(preset, "medium"))
            which = PRESET_BALANCED;
        else if (Equals(preset, "high") || Equals(preset, "tinggi"))
            which = PRESET_HIGH;
        else {
            which = PRESET_BALANCED;
            custom = true;
        }
    }
    Settings s = PresetSettings(which);
    s.postFx = Flag(postFx, s.postFx);
    s.plants = Flag(plants, s.plants);
    s.reflections = Flag(reflections, s.reflections);
    int v;
    if (Int(drawDist, &v) && v >= 30 && v <= 150)
        s.drawDistPercent = v;
    if (traffic && *traffic) {
        if (Equals(traffic, "low"))
            s.lowTraffic = true;
        else if (Equals(traffic, "normal") || Equals(traffic, "high"))
            s.lowTraffic = false;
    }
    if (Int(texCap, &v)) {
        if (v == 0) {
            s.texCap = 0;
            s.texCapSet = true;
        } else if (v >= 128 && v <= 4096 && (v & (v - 1)) == 0) {
            s.texCap = v;
            s.texCapSet = true;
        }
    }
    if (custom) {
        // the hidden budgets (fog, clouds, grass, the colour filter's default, the shadows' default) follow the
        // tier the knobs amount to: everything heavy off is potato's, Post-FX off balanced's, else high's
        // Phase 7H: high's budgets only for a mix that is high's in all but a knob that costs nothing: Post-FX on with
        // reflections off, shadows off or a texture cap is balanced's (v37's custom with Post-FX on ran high's 72
        // moving fog, 5 loops and 64 clouds whatever else was off)
        bool shadowsOff = shadows && (Equals(shadows, "off") || Equals(shadows, "0"));
        int tier = CustomTier(s.postFx, s.plants, s.reflections, shadowsOff, s.texCapSet && s.texCap > 0);
        Settings t = PresetSettings(tier);
        s.preset = tier;
        s.shadows = t.shadows;
        s.colorFilter = t.colorFilter;
    }
    s.colorFilter = Flag(colorFilter, s.colorFilter);
    return s;
}

bool MsaaAllowed(const Settings &s, const char *msaaEnv)
{
#if defined(__ANDROID__)
    // Phase 7G: never on a phone unless GTASA_PORT_MSAA asks for more than one sample: a PC gta_sa.set's 4x/8x took
    // TINGGI (Post-FX on) to 20 fps on an Adreno 610
    (void)s;
    if (!msaaEnv || !*msaaEnv)
        return false;
    char *end = NULL;
    long samples = strtol(msaaEnv, &end, 10);
    return end != msaaEnv && samples > 1;
#else
    if (msaaEnv && *msaaEnv)
        return true;  // asked for by name: GTASA_PORT_MSAA's count is used as it is
    return s.postFx;
#endif
}

int EffectiveTexCap(const Settings &s, bool gpuHasCompressedDxt)
{
    if (s.texCap > 0)
        return s.texCap;
    // balanced with the Full chip (no GTASA_PORT_TEX_CAP from an old launcher either) on a GPU that decodes every DXT
    // texture to 16 bits, 4x DXT1's size: 512, as potato has. A 0 the launcher wrote is the Full chip, so it counts
    // as no cap given
    if (s.preset == PRESET_BALANCED && !gpuHasCompressedDxt)
        return 512;
    return 0;
}

const Settings &Current()
{
    static Settings settings;
    static bool read = false;
    if (!read) {
        settings = Parse(getenv("GTASA_PORT_GFX_PRESET"), getenv("GTASA_PORT_POSTFX"), getenv("GTASA_PORT_PLANTS"),
                         getenv("GTASA_PORT_REFLECTIONS"), getenv("GTASA_PORT_DRAW_DIST"),
                         getenv("GTASA_PORT_TRAFFIC"), getenv("GTASA_PORT_TEX_CAP"),
                         getenv("GTASA_PORT_COLORFILTER"), getenv("GTASA_PORT_SHADOWS"));
        read = true;
    }
    return settings;
}

void CapTexture(int w, int h, int levels, int cap, int *skip, int *downsample, int *outW, int *outH)
{
    int s = 0, d = 0;
    if (levels < 1)
        levels = 1;
    if (cap > 0 && w > 0 && h > 0) {
        int cw = w, ch = h;
        while (cw > cap || ch > cap) {
            if (s + 1 < levels)
                s++;
            else
                d++;
            cw = cw > 1 ? cw / 2 : 1;
            ch = ch > 1 ? ch / 2 : 1;
        }
        w = cw;
        h = ch;
    }
    if (skip)
        *skip = s;
    if (downsample)
        *downsample = d;
    if (outW)
        *outW = w;
    if (outH)
        *outH = h;
}

bool TexCapExempt(const char *textureName, const char *txdName)
{
    static const char *const txds[] = {"fonts", "hud", "radar", "frontend", "fronten", "loadsc", "particle",
                                       "intro", "outro", "ld_", "menu", "mobilemenu", "splash", "title", "font"};
    static const char *const names[] = {"font", "radar", "hud", "loadsc", "splash", "title", "back", "mouse",
                                        "crosshair", "siteM16", "sitem16", "arrow", "skip", "ld_", "menu"};
    char lower[64];
    if (txdName && *txdName) {
        Lower(txdName, lower, sizeof(lower));
        for (const char *t : txds) {
            if (StartsWith(lower, t))
                return true;
        }
    }
    if (textureName && *textureName) {
        Lower(textureName, lower, sizeof(lower));
        for (const char *n : names) {
            char ln[32];
            Lower(n, ln, sizeof(ln));
            if (StartsWith(lower, ln))
                return true;
        }
    }
    return false;
}

void SplitAverage(const double sum[3], unsigned frames, double *logicMs, double *renderMs, double *swapMs)
{
    double n = frames ? (double)frames : 1.0;
    *logicMs = frames ? sum[0] / n : 0.0;
    *renderMs = frames ? sum[1] / n : 0.0;
    *swapMs = frames ? sum[2] / n : 0.0;
}

} // namespace perf

extern "C" {

int PortPerfMovingFogCount()
{
    // Phase 7H: on Android v37's 16 / 48 / 72 halved where it showed (a custom high ran 15-28 fps)
#if defined(__ANDROID__) || defined(PORT_PERF_MOBILE_TEST)
    static const int counts[] = {12, 24, 48};
#else
    static const int counts[] = {16, 48, 72};
#endif
    static const char *flag = getenv("GTASA_PORT_FOG_FX");
    return flag && !strcmp(flag, "0") ? 0 : counts[perf::Current().preset];
}

int PortPerfPostFogLoops()
{
    const perf::Settings &s = perf::Current();
#if defined(__ANDROID__) || defined(PORT_PERF_MOBILE_TEST)
    return s.preset == perf::PRESET_POTATO ? 0 : s.preset == perf::PRESET_HIGH && s.postFx ? 3 : 2;
#else
    return s.preset == perf::PRESET_POTATO ? 0 : s.preset == perf::PRESET_HIGH && s.postFx ? 5 : 3;
#endif
}

int PortPerfCloudCount()
{
#if defined(__ANDROID__) || defined(PORT_PERF_MOBILE_TEST)
    static const int counts[] = {0, 20, 36};
#else
    static const int counts[] = {0, 36, 64};
#endif
    return counts[perf::Current().preset];
}

void PortPerfGrassBudget(float *distance, float *density, int *count)
{
    const perf::Settings &s = perf::Current();
    bool high = s.preset == perf::PRESET_HIGH;
#if defined(__ANDROID__) || defined(PORT_PERF_MOBILE_TEST)
    // v1.0.3 (v51): grass blades are now frame-sorted, proportionally allocated across all visible triangles, and
    // batched per texture through RwIm3D (~4-10 GL draw calls instead of 480 separate RpAtomicRender calls). That
    // lets every preset cover the full hillside cleanly while running faster than v50's unbatched 140/320/480.
    bool potato = s.preset == perf::PRESET_POTATO;
    *distance = high ? 1.00f : potato ? 0.65f : 0.85f;
    *density = high ? 0.70f : potato ? 0.40f : 0.55f;
    *count = !s.plants ? 0 : high ? 1350 : potato ? 420 : 850;
    *density *= adaptive_quality::GrassDensityScale(Adaptive().Level());
#else
    *distance = high ? 0.85f : 0.65f;
    *density = high ? 0.75f : 0.50f;
    *count = !s.plants ? 0 : high ? 420 : 220;
#endif
}

// Phase 7H: SpeedFX (the speed blur's copies of the frame) only with GTASA_PORT_SPEEDFX=1 on Android (launcher.conf
// speedfx=1; a v37 tester saw bright slabs at the screen's sides at speed); a desktop build keeps PC's
bool PortSpeedFxEnabled()
{
    static int enabled = -1;
    if (enabled < 0) {
        const char *v = getenv("GTASA_PORT_SPEEDFX");
#if defined(__ANDROID__)
        enabled = v && !strcmp(v, "1") ? 1 : 0;
#else
        enabled = v && !strcmp(v, "0") ? 0 : 1;
#endif
    }
    return enabled != 0;
}

// Phase 7H: the radiosity's filter passes (PC 2), one on Android, where each is a full-screen pass
int PortPerfRadiosityPasses(int wanted)
{
#if defined(__ANDROID__)
    return wanted > 1 ? 1 : wanted;
#else
    return wanted;
#endif
}

bool PortPerfPostFx() { return perf::Current().postFx; }

// Phase 7I: the weather's and the jet exhausts' heat haze (a second full copy of the frame after the post effects) only
// in the high preset on Android; a script's heat haze and the underwater wobble are always drawn
bool PortPerfHeatHaze()
{
#if defined(__ANDROID__) || defined(PORT_PERF_MOBILE_TEST)
    return perf::Current().preset == perf::PRESET_HIGH;
#else
    return true;
#endif
}

// Phase 7I: Android's Post-FX may skip the frame's copy into the front buffer when nothing this frame reads it but the
// colour filter (drawn then without the copy, PortColourFilterNoCopy): one full-screen blit and tile resolve less
bool PortPerfCopyFreeColourFilter()
{
#if defined(__ANDROID__) || defined(PORT_PERF_MOBILE_TEST)
    const char *v = getenv("GTASA_PORT_POSTFX_COPYFREE");
    return !(v && !strcmp(v, "0"));
#else
    return false;
#endif
}
bool PortPerfPlants() { return perf::Current().plants; }
bool PortPerfReflections() { return perf::Current().reflections; }
// v1.1.0 (55) P02: EXPERIMENTAL adaptive quality (adaptive_quality.h), OFF unless launcher.conf adaptive_quality=1
static adaptive_quality::Controller &Adaptive()
{
    static adaptive_quality::Controller controller;
    static bool read = false;
    if (!read) {
        read = true;
        const char *v = getenv("GTASA_PORT_ADAPTIVE");
        controller.Reset(v && !strcmp(v, "1"));
    }
    return controller;
}

void PortPerfAdaptiveSample(double sampleMs, unsigned frames, bool suppressed)
{
    adaptive_quality::Controller &c = Adaptive();
    if (!c.Sample(sampleMs, frames, suppressed))
        return;
    int level = c.Level();
    fprintf(stderr, "[perf] adaptive quality (experimental): level %d, draw distance x%.2f, grass density x%.2f "
                    "(change %u)\n",
            level, adaptive_quality::DrawDistScale(level), adaptive_quality::GrassDensityScale(level), c.Changes());
}

int PortPerfAdaptiveLevel() { return Adaptive().Level(); }

float PortPerfDrawDistScale()
{
    return perf::Current().drawDistPercent / 100.0f * adaptive_quality::DrawDistScale(Adaptive().Level());
}

// v1.0.0 (v43): Lalu Lintas, live. The launcher's value (Current()) is where it starts; the in-game PENGATURAN LAUNCHER
// (JNI, the UI thread) changes it and leaves a pending change, which the game's thread takes (osw_linux.cpp) and puts
// into CPopulation / CCarCtrl. The caps below follow the live value, so a later re-init (a new game, a load) keeps it
static int gLiveLowTraffic = -1;     // -1: not read yet, else 0/1
static int gPendingLowTraffic = -1;  // -1: no change waiting, else 0/1

static bool LiveLowTraffic()
{
    int low = __atomic_load_n(&gLiveLowTraffic, __ATOMIC_ACQUIRE);
    if (low < 0) {
        int expected = -1;
        int read = perf::Current().lowTraffic ? 1 : 0;
        low = __atomic_compare_exchange_n(&gLiveLowTraffic, &expected, read, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)
                  ? read
                  : expected;
    }
    return low != 0;
}

void PortSetLowTraffic(int low)
{
    int value = low ? 1 : 0;
    bool was = LiveLowTraffic();
    __atomic_store_n(&gLiveLowTraffic, value, __ATOMIC_RELEASE);
    __atomic_store_n(&gPendingLowTraffic, value, __ATOMIC_RELEASE);
    if (was != (value != 0))
        fprintf(stderr, "[perf] traffic: %s requested (live)\n", value ? "low" : "normal");
}

int PortConsumePendingTraffic(int *outLow)
{
    int pending = __atomic_exchange_n(&gPendingLowTraffic, -1, __ATOMIC_ACQ_REL);
    if (pending < 0)
        return 0;
    if (outLow)
        *outLow = pending;
    return 1;
}

int PortPerfMaxCars(int wanted)
{
    return LiveLowTraffic() && wanted > 8 ? 8 : wanted;
}

int PortPerfMaxPeds(int wanted)
{
    return LiveLowTraffic() && wanted > 12 ? 12 : wanted;
}

// whether DXT uploads compressed: assumed so until the renderer says (it does at its start, before the world loads)
static bool gpuCompressedDxt = true;

void PortPerfSetGpuCompressedDxt(bool has)
{
    gpuCompressedDxt = has;
    if (!has && perf::EffectiveTexCap(perf::Current(), false) != perf::Current().texCap)
        fprintf(stderr, "[perf] no S3TC or ATC on this GPU: balanced caps world textures at 512 (DXT is decoded "
                        "to 16-bit on the CPU)\n");
}

int PortPerfTexCap() { return perf::EffectiveTexCap(perf::Current(), gpuCompressedDxt); }

bool PortPerfColorFilter() { return perf::Current().colorFilter; }

int PortColourFilterNoCopy(const int c1[4], const int c2[4], int quad1[3], int quad2[3])
{
    // the gain per channel PC's two passes add, s = c1*a1 + c2*a2 (each in 0..1). One quad gives 1 + q with q <= 1
    // (a vertex colour's range); past that, the second q2 = (s - q1) / (1 + q1) makes (1 + q1)(1 + q2) = 1 + s exactly
    int passes = 0;
    for (int i = 0; i < 3; i++) {
        double s = (c1[i] * (double)c1[3] + c2[i] * (double)c2[3]) / (255.0 * 255.0);
        if (s < 0.0)
            s = 0.0;
        double q1 = s > 1.0 ? 1.0 : s;
        double q2 = (s - q1) / (1.0 + q1);
        quad1[i] = (int)(q1 * 255.0 + 0.5);
        quad2[i] = (int)(q2 * 255.0 + 0.5);
        if (quad1[i] > 0 && passes < 1)
            passes = 1;
        if (quad2[i] > 0)
            passes = 2;
    }
    return passes;
}

bool PortPerfMsaaAllowed()
{
    static int allowed = -1;
    if (allowed < 0) {
        allowed = perf::MsaaAllowed(perf::Current(), getenv("GTASA_PORT_MSAA")) ? 1 : 0;
        if (!allowed)
#if defined(__ANDROID__)
            fprintf(stderr, "[perf] MSAA off on Android (single-sampled back buffer; the game's Antialiasing setting "
                            "is not used; GTASA_PORT_MSAA=N with N > 1 asks for it)\n");
#else
            fprintf(stderr, "[perf] MSAA off with Post-FX off (the game's Antialiasing setting is not used; "
                            "GTASA_PORT_MSAA asks for it)\n");
#endif
    }
    return allowed != 0;
}

int PortPerfPresetShadows()
{
    const char *preset = getenv("GTASA_PORT_GFX_PRESET");
    return preset && *preset ? perf::Current().shadows : -1;
}

void PortPerfLogOnce()
{
    static bool logged = false;
    if (logged)
        return;
    logged = true;
    const perf::Settings &s = perf::Current();
    static const char *const names[] = {"potato", "balanced", "high"};
    float distance, density;
    int count;
    PortPerfGrassBudget(&distance, &density, &count);
    static const char *const shadowNames[] = {"off", "low", "high"};
    int shadows = PortShadowQuality();
    const char *given = getenv("GTASA_PORT_GFX_PRESET");
    fprintf(stderr, "[perf] preset %s%s: post-fx %s, plants %s, reflections %s, draw distance %d%%, traffic %s, "
                    "texture cap %d, colour filter %s, moving fog %d post loops %d clouds %d grass %.2f/%.2f/%d, "
                    "shadows=%s, msaa %s\n",
            names[s.preset], given && perf::Equals(given, "custom") ? " (derived from custom)" : "",
            s.postFx ? "on" : "off", s.plants ? "on" : "off", s.reflections ? "on" : "off",
            s.drawDistPercent, s.lowTraffic ? "low" : "normal", PortPerfTexCap(),
            s.postFx ? "in the post-fx" : s.colorFilter ? "copy-free" : "off",
            PortPerfMovingFogCount(), PortPerfPostFogLoops(), PortPerfCloudCount(), distance, density, count,
            shadowNames[shadows < 0 ? 0 : shadows > 2 ? 2 : shadows], PortPerfMsaaAllowed() ? "allowed" : "off");
    fprintf(stderr, "[perf] adaptive quality (experimental): %s\n", Adaptive().Enabled() ? "on" : "off");
}


unsigned gPortAlphaDropped;
unsigned gPortQueueFlushes;

// the renderer's state resync (RWMBR's barstate.cpp registers it; other renderers have none)
static void (*renderResync)() = NULL;

void PortRegisterRenderResync(void (*fn)()) { renderResync = fn; }

void PortRenderResyncState()
{
    static int enabled = -1;
    if (enabled < 0) {
        const char *v = getenv("GTASA_PORT_FADE_RESYNC");
        enabled = !(v && strcmp(v, "0") == 0);
        fprintf(stderr, "[render] fading-list state resync %s\n", enabled ? "on" : "off (GTASA_PORT_FADE_RESYNC=0)");
    }
    if (enabled && renderResync)
        renderResync();
}


bool PortPerfTexCapExempt(const char *textureName, const char *txdName)
{
    return perf::TexCapExempt(textureName, txdName);
}

void PortPerfCapTexture(int w, int h, int levels, int cap, int *skip, int *downsample, int *outW, int *outH)
{
    perf::CapTexture(w, h, levels, cap, skip, downsample, outW, outH);
}

// how many textures the cap made smaller, for the [perf] line
static int cappedTextures = 0;

void PortPerfNoteCappedTexture(int skippedLevels)
{
    if (skippedLevels > 0 && cappedTextures++ == 0)
        fprintf(stderr, "[perf] texture cap %d: mipmapped textures past it are loaded smaller\n", PortPerfTexCap());
}

int PortPerfCappedTextures() { return cappedTextures; }


// ---- the frame split ----
// Idle's marks (Main.cpp): the logic is CGame::Process and the audio, the render what the main thread spends drawing
// (with the threaded render queue, queuing commands), the swap RwCameraShowRaster, which waits for the render thread
// to finish the frame and for the GPU's buffer: a big swap share is the GPU or the render thread, a big render share
// the main thread's own drawing, a big logic share the game
static double frameMarks[4];
static double splitSum[3];
static unsigned splitFrames;

static double NowMs()
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

void PortFrameMark(int stage)
{
    if (stage < 0 || stage > 3)
        return;
    frameMarks[stage] = NowMs();
    if (stage == 3 && frameMarks[0] > 0.0 && frameMarks[1] >= frameMarks[0] && frameMarks[2] >= frameMarks[1] &&
        frameMarks[3] >= frameMarks[2]) {
        splitSum[0] += frameMarks[1] - frameMarks[0];
        splitSum[1] += frameMarks[2] - frameMarks[1];
        splitSum[2] += frameMarks[3] - frameMarks[2];
        splitFrames++;
        frameMarks[0] = 0.0;
    }
}

int PortPerfTakeFrameSplit(double *logicMs, double *renderMs, double *swapMs)
{
    int frames = (int)splitFrames;
    perf::SplitAverage(splitSum, splitFrames, logicMs, renderMs, swapMs);
    splitSum[0] = splitSum[1] = splitSum[2] = 0.0;
    splitFrames = 0;
    return frames;
}


// ---- v1.1.0 (56) P05: in the sky (aerial_policy.h) ----
static aerial_policy::Policy gAerial;
static int gAerialTrace = -1;  // launcher.conf aerial_trace=1 (main.c: GTASA_PORT_AERIAL_TRACE)
static unsigned gAerialLines;
static double gAerialLastReport;
static const unsigned kAerialMaxLines = 600;  // a session
static const double kAerialReportMs = 2000.0;

static void AerialLog(const char *line)
{
    if (gAerialLines >= kAerialMaxLines)
        return;
    if (++gAerialLines == kAerialMaxLines)
        fprintf(stderr, "[aerial] %s (trace limit reached: no more this session)\n", line);
    else
        fprintf(stderr, "[aerial] %s\n", line);
}

static void AerialCounts(char *buf, size_t size, long long used, long long available)
{
    snprintf(buf, size, "near %u ahead %u touch %u far %u budget %u memory %u ground %u; streaming %lld/%lld MB",
             gAerial.Count(aerial_policy::NEAR), gAerial.Count(aerial_policy::AHEAD),
             gAerial.Count(aerial_policy::TOUCH), gAerial.Count(aerial_policy::FAR_AWAY),
             gAerial.Count(aerial_policy::NO_BUDGET), gAerial.Count(aerial_policy::MEMORY),
             gAerial.Count(aerial_policy::GROUND), used >> 20, available >> 20);
}

void PortAerialFrame(bool pcInTheSky, float camX, float camY, float velX, float velY, long long memoryUsed,
                     long long memoryAvailable)
{
    if (gAerialTrace < 0) {
        const char *v = getenv("GTASA_PORT_AERIAL_TRACE");
        gAerialTrace = v && !strcmp(v, "1") ? 1 : 0;
        if (gAerialTrace)
            AerialLog("trace on (launcher.conf aerial_trace=1): sky enter/leave and a 2 s summary while up there");
    }
    aerial_policy::Frame f;
    f.pcInTheSky = pcInTheSky;
    f.camX = camX;
    f.camY = camY;
    f.velX = velX;
    f.velY = velY;
    f.memoryUsed = memoryUsed;
    f.memoryAvailable = memoryAvailable;
    double now = NowMs();
    f.nowMs = (unsigned long long)now;
    bool changed = gAerial.Begin(f);
    if (!gAerialTrace)
        return;
    char counts[200], line[320];
    if (changed) {
        AerialCounts(counts, sizeof(counts), memoryUsed, memoryAvailable);
        snprintf(line, sizeof(line), "%s at (%.0f, %.0f), speed %.0f m/s; since last: %s",
                 gAerial.Active() ? "in the sky" : "left the sky", camX, camY,
                 aerial_policy::Policy::Sqrt(velX * velX + velY * velY), counts);
        AerialLog(line);
        gAerial.ClearCounts();
        gAerialLastReport = now;
    } else if (gAerial.Active() && now - gAerialLastReport >= kAerialReportMs) {
        AerialCounts(counts, sizeof(counts), memoryUsed, memoryAvailable);
        snprintf(line, sizeof(line), "2 s: %s", counts);
        AerialLog(line);
        gAerial.ClearCounts();
        gAerialLastReport = now;
    }
}

bool PortAerialActive() { return gAerial.Active(); }

bool PortAerialMayRequest(float x, float y, bool loaded)
{
    return aerial_policy::Requests(gAerial.Decide(x, y, loaded));
}

}
