// perf_tuning.h: the launcher's GRAPHICS performance knobs (Phase 7D), for weak phone GPUs (Adreno 6xx, Mali-G5x).
//
// GateActivity writes them to launcher.conf, main.c passes them on as environment variables, and the guarded src/
// hooks read them here:
//   GTASA_PORT_GFX_PRESET  potato | balanced | high   the defaults of every knob below (unset: high, PC's own look)
//   GTASA_PORT_POSTFX      0 | 1    the full-screen post-effect copy passes (heat haze, radiosity, grain, SpeedFX,
//                                   the colour filter's copy) and FXAA; night / infrared vision and the camera flash
//                                   stay, a mission needs them
//   GTASA_PORT_PLANTS      0 | 1    CPlantMgr::Render, the ground grass
//   GTASA_PORT_REFLECTIONS 0 | 1    CCoronas::RenderReflections (wet roads) and the car paint's environment map pass
//   GTASA_PORT_DRAW_DIST   30..100  percent of the menu's draw distance (CRenderer's LOD distance scale)
//   GTASA_PORT_TRAFFIC     low | normal   low caps cars at 8 and peds at 12
//   GTASA_PORT_TEX_CAP     0 | 128..4096  the largest texture edge uploaded (UI, font, HUD, radar textures are kept)
//   GTASA_PORT_COLORFILTER 0 | 1    Phase 7E: with Post-FX off, the timecycle's colour filter drawn without the front-buffer
//                                   copy (two quads blended onto the frame); on in balanced and high, off in potato
// Phase 7E also: with Post-FX off (potato, balanced) there is no MSAA unless GTASA_PORT_MSAA asks for it (gta_sa.set's 8x took a
// Mali-G52 to 5 fps), and balanced caps the textures at 512 on a GPU with neither S3TC nor ATC (Mali, PowerVR), whose
// DXT textures are decoded to 16-bit ones four times their size.
// One knob's own variable wins over its preset's value. Bad values fall back to the preset's.
#pragma once

#include <stddef.h>

namespace perf {

enum Preset { PRESET_POTATO = 0, PRESET_BALANCED = 1, PRESET_HIGH = 2 };

struct Settings {
    int preset;
    bool postFx, plants, reflections;
    int drawDistPercent;  // 30..100
    bool lowTraffic;
    int texCap;           // 0: no cap
    int shadows;          // the preset's shadow quality (shadow_quality.cpp's 0 off, 1 low, 2 high)
    bool colorFilter;     // Phase 7E: the copy-free colour filter while Post-FX is off
    bool texCapSet;       // GTASA_PORT_TEX_CAP was given (so no automatic cap replaces it)
};

// Phase 7H: Android's one draw distance (percent), whatever the preset
#define NATIVE_DRAW_DIST_PERCENT 55

// the knobs of a preset
Settings PresetSettings(int preset);

// Phase 7H: the budgets' tier of a custom mix: everything heavy off is potato's; Post-FX off, reflections off, shadows
// off or a texture cap is balanced's; only the rest is high's
inline int CustomTier(bool postFx, bool plants, bool reflections, bool shadowsOff, bool texCapped)
{
    if (!postFx && !plants && !reflections)
        return PRESET_POTATO;
    if (!postFx || !reflections || shadowsOff || texCapped)
        return PRESET_BALANCED;
    return PRESET_HIGH;
}

// the knobs from these variables (each may be NULL); pure, for the host tests
Settings Parse(const char *preset, const char *postFx, const char *plants, const char *reflections,
               const char *drawDist, const char *traffic, const char *texCap, const char *colorFilter = NULL,
               const char *shadows = NULL);

// Phase 7E: whether MSAA may be used: only with Post-FX on (high's; potato and balanced have it off, and so does a
// custom mix that turned it off) unless GTASA_PORT_MSAA (msaaEnv) names a count
bool MsaaAllowed(const Settings &s, const char *msaaEnv);

// Phase 7E: the texture cap in force: the knob's, or 512 in balanced on a GPU without compressed DXT (S3TC or ATC)
// when the knob gives none
int EffectiveTexCap(const Settings &s, bool gpuHasCompressedDxt);

// the knobs this process runs with, read from the environment once
const Settings &Current();

// the edge sizes a w x h texture with these mip levels is uploaded at under the cap: *skip is how many of its top
// levels are dropped (each halves both edges), *outW/*outH the new top level's size. With too few levels to reach
// the cap (a single-level texture), *skip covers what it has, and *downsample is how many more halvings a CPU box
// filter must do. A cap of 0 changes nothing.
void CapTexture(int w, int h, int levels, int cap, int *skip, int *downsample, int *outW, int *outH);

// textures the cap never touches: the UI's (font, HUD, radar, frontend menus, loading screens, particles), whose
// texels are drawn about 1:1 and blur at once. The raster's or its TXD's name, either may be NULL.
bool TexCapExempt(const char *textureName, const char *txdName);

// the frame split's averages over frames (0 when there were none)
void SplitAverage(const double sum[3], unsigned frames, double *logicMs, double *renderMs, double *swapMs);

} // namespace perf

// the hooks' getters (C linkage, so a src/ file needs only these declarations)
extern "C" {
int PortPerfMovingFogCount();
int PortPerfPostFogLoops();
int PortPerfCloudCount();
void PortPerfGrassBudget(float *distance, float *density, int *count);
bool PortPerfPostFx();
bool PortPerfHeatHaze();              // Phase 7I
bool PortPerfCopyFreeColourFilter();  // Phase 7I
bool PortPerfPlants();
bool PortPerfReflections();
float PortPerfDrawDistScale();  // 0.30..1.0 (times the adaptive level's multiplier, 1.0 when it is off)
// v1.1.0 (55) P02: the experimental adaptive quality's ~1 s frame samples (osw_linux.cpp) and its level (0: off/none)
void PortPerfAdaptiveSample(double sampleMs, unsigned frames, bool suppressed);
int PortPerfAdaptiveLevel();
int PortPerfMaxCars(int wanted);
int PortPerfMaxPeds(int wanted);
// v1.0.0 (v43): Lalu Lintas live (the in-game PENGATURAN LAUNCHER, any thread): the caps above follow it at once, and the
// game's thread takes the change (1, *outLow 0/1; 0 when none waits) to set CPopulation / CCarCtrl's maxima
void PortSetLowTraffic(int low);
int PortConsumePendingTraffic(int *outLow);
int PortPerfTexCap();
// Phase 7H: SpeedFX on or off (Android: off unless GTASA_PORT_SPEEDFX=1), the radiosity's filter passes (Android: 1)
bool PortSpeedFxEnabled();
int PortPerfRadiosityPasses(int wanted);
// Phase 7E: the renderer says whether DXT textures upload compressed (RQES2Misc.cpp), for the automatic cap
void PortPerfSetGpuCompressedDxt(bool has);
bool PortPerfColorFilter();
// Phase 7E: PC's ColourFilter (frame + frame*c1*a1 + frame*c2*a2, from a copy of the frame) as at most two untextured
// quads blended (DESTCOLOR, ONE), each frame *= 1 + q: the quads' 0..255 colours, how many (0: nothing to draw). c1, c2
// are r, g, b, a in 0..255
int PortColourFilterNoCopy(const int c1[4], const int c2[4], int quad1[3], int quad2[3]);
bool PortPerfMsaaAllowed();
int PortPerfPresetShadows();    // -1 if no preset was given
void PortPerfLogOnce();
// the renderer's depth and blend states sent to GL again as its cache has them (GTASA_PORT_FADE_RESYNC=0: off)
void PortRenderResyncState();
void PortRegisterRenderResync(void (*fn)());
// Phase v44: the entities CVisibilityPlugins' full alpha entity list refused (main thread only), and the render
// queue's flushes, the main thread's waits for the queue's thread (rq/RenderQueue.cpp): both counted always, for the
// [perf] frame split line (osw_linux.cpp), which takes the counts since its last line
extern unsigned gPortAlphaDropped;
extern unsigned gPortQueueFlushes;
// the texture cap's hooks (RWMBR's texcreate.cpp)
bool PortPerfTexCapExempt(const char *textureName, const char *txdName);
void PortPerfCapTexture(int w, int h, int levels, int cap, int *skip, int *downsample, int *outW, int *outH);
void PortPerfNoteCappedTexture(int skippedLevels);
int PortPerfCappedTextures();
// the frame split: Main.cpp's Idle marks the stages, the [perf] line takes the averages since its last call
void PortFrameMark(int stage);
int PortPerfTakeFrameSplit(double *logicMs, double *renderMs, double *swapMs);
// v1.1.0 (56) P05: the renderer's model requests in the sky (aerial_policy.h): once a frame after ms_bInTheSky is
// set, then for each ENTITY_STREAM_MODEL while it is; launcher.conf aerial_trace=1 logs [aerial] lines (bounded)
void PortAerialFrame(bool pcInTheSky, float camX, float camY, float velX, float velY, long long memoryUsed,
                     long long memoryAvailable);
bool PortAerialActive();
bool PortAerialMayRequest(float x, float y, bool loaded);
}
