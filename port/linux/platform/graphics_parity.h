// v1.1.0 (56) P11B: GTA EI graphics parity (docs/GRAPHICS_PARITY.md). Header-only C++98, so the host tests run the
// same code as the APK (tests/cpp/test_graphics_parity.cpp):
//
// - PC's brightness: CGamma::setGamma's ramp (osw.cpp, copied unchanged into osw_linux.cpp) for the menu's
//   brightness m_field3c, and the 8 bits the GL ES present pass looks up (rwmbr_os.cpp's PortRendererSetGammaRamp).
// - The present path the swap takes (rwmbr_gl.cpp): through the ramp's shader, FXAA's, a plain blit, or no back
//   buffer at all, and why. The gamma ramp is applied there exactly once, or not at all (no second pass anywhere).
// - The ramp's GL objects belong to one GL context: a new context (generation) forgets them and uploads the table
//   again. A shader that failed is not compiled again each frame (it was, before P11B).
// - gta_sa.set: where PC's settings file keeps the brightness, which the launcher's KECERAHAN reads and writes in
//   place (GameBrightness.java mirrors these numbers), and the launcher's one-time value (launcher.conf brightness=).
// - The [graphics-parity] lines: written at start, on a change (brightness, present path, context) or an error,
//   never each frame.
#ifndef GTAIND_GRAPHICS_PARITY_H
#define GTAIND_GRAPHICS_PARITY_H

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace graphics_parity
{

// Frontend.h's: BRIGHTNESS_MAX, BRIGHTNESS_DEFAULT (PC's and the game's Reset), BRIGHTNESS_GAMMA_SCALE
const int kBrightnessMin = 0;
const int kBrightnessMax = 384;
const int kBrightnessDefault = 256;
const float kGammaScale = 512.0f;

inline int ClampBrightness(long value)
{
    return value < kBrightnessMin ? kBrightnessMin : value > kBrightnessMax ? kBrightnessMax : (int)value;
}

// CGamma::setGamma(m_field3c / BRIGHTNESS_GAMMA_SCALE): fGamma *= 0.7, exponent 1 - fGamma + 0.2, each entry
// (WORD)(pow((i + 1) / 256, exponent) * 65535), the same for red, green and blue. Float maths as the game's.
inline float RampExponent(int brightness)
{
    float fGamma = (float)brightness / kGammaScale;
    fGamma *= 0.7f;
    return 1.0f - fGamma + 0.2f;
}

inline unsigned short RampEntry(int i, int brightness)
{
    float exponent = RampExponent(brightness);
    return (unsigned short)(pow((i + 1) * (1.0f / 256.0f), exponent) * 65535.0);
}

// rwmbr_os.cpp's: a 16-bit ramp entry as the 8 bits the present pass's table holds, rounded
inline unsigned char To8(unsigned short value)
{
    return (unsigned char)((value * 255u + 32767u) / 65535u);
}

// the 8-bit table for a brightness; true if it's the identity (the present pass then blits without it)
inline bool Table8(int brightness, unsigned char out[256])
{
    bool identity = true;
    for (int i = 0; i < 256; i++) {
        out[i] = To8(RampEntry(i, brightness));
        if (out[i] != i)
            identity = false;
    }
    return identity;
}

// ---- the present path (rwmbr_gl.cpp's OS_ScreenSwapBuffers / BlitThroughRamp) ----

enum PresentPath
{
    PRESENT_NO_BACK_BUFFER,  // GL ES 2.0 without glBlitFramebuffer: the game draws to the window, no ramp pass
    PRESENT_DIRECT,          // the identity ramp, FXAA off: the back buffer blitted to the window
    PRESENT_RAMP,            // through the gamma ramp's shader (one pass, the swap's own)
    PRESENT_FXAA_RAMP,       // through FXAA's shader, the ramp in the same pass
    PRESENT_FALLBACK         // a ramp to apply, but its shader failed: blitted without it
};

inline PresentPath Decide(bool backBuffer, bool identity, bool fxaa, bool shaderOk)
{
    if (!backBuffer)
        return PRESENT_NO_BACK_BUFFER;
    if (identity && !fxaa)
        return PRESENT_DIRECT;
    if (!shaderOk)
        return PRESENT_FALLBACK;
    return fxaa ? PRESENT_FXAA_RAMP : PRESENT_RAMP;
}

inline const char *PathName(PresentPath path)
{
    switch (path) {
    case PRESENT_NO_BACK_BUFFER: return "window (no back buffer)";
    case PRESENT_DIRECT: return "direct blit";
    case PRESENT_RAMP: return "gamma ramp pass";
    case PRESENT_FXAA_RAMP: return "FXAA + gamma ramp pass";
    default: return "direct blit (fallback)";
    }
}

// whether PC's brightness reaches the screen on this path
inline bool RampApplied(PresentPath path, bool identity)
{
    if (identity)
        return true;  // the identity changes nothing: there's nothing to apply
    return path == PRESENT_RAMP || path == PRESENT_FXAA_RAMP;
}

// why the brightness doesn't reach the screen, or "" when it does
inline const char *FallbackReason(PresentPath path, bool identity)
{
    if (RampApplied(path, identity))
        return "";
    if (path == PRESENT_NO_BACK_BUFFER)
        return "GL ES 2.0 tanpa glBlitFramebuffer: gamma ramp tidak dipasang";
    return "shader gamma ramp gagal: gambar tanpa gamma ramp";
}

// The ramp's GL objects and table, per GL context. A context generation the objects weren't made in: they're gone
// with the old context (not deleted: their names mean nothing in the new one), the table is uploaded again and a
// failed shader may be tried once more.
struct RampCache
{
    unsigned generation;    // the context the objects belong to (0: none yet)
    unsigned tableVersion;  // PortRendererGetGammaRamp's version in the table texture (~0u: none)
    bool failed;            // the ramp's program didn't build in this context: not tried again each frame

    RampCache() : generation(0), tableVersion(~0u), failed(false) {}
};

// true if the context changed (the caller forgets its GL names)
inline bool Invalidate(RampCache &cache, unsigned generation)
{
    if (cache.generation == generation)
        return false;
    cache.generation = generation;
    cache.tableVersion = ~0u;
    cache.failed = false;
    return true;
}

inline bool NeedsUpload(const RampCache &cache, unsigned version)
{
    return !cache.failed && cache.tableVersion != version;
}

// what the last [graphics-parity] present line said: a line only when it changes
struct PresentNote
{
    bool valid;
    int path;
    bool identity;
    bool fxaa;
    unsigned generation;

    PresentNote() : valid(false), path(-1), identity(true), fxaa(false), generation(0) {}
};

inline bool Changed(PresentNote &note, PresentPath path, bool identity, bool fxaa, unsigned generation)
{
    if (note.valid && note.path == (int)path && note.identity == identity && note.fxaa == fxaa &&
        note.generation == generation)
        return false;
    note.valid = true;
    note.path = (int)path;
    note.identity = identity;
    note.fxaa = fxaa;
    note.generation = generation;
    return true;
}

// ---- gta_sa.set (Frontend_PC.cpp's SaveSettings; checked on PC's own file) ----
//
// int32 version (6), then the controls: 4 ways x 59 actions x (int32 action, CControllerConfig's 8 bytes), then
// the mouse's float and 3 bools, 5 sound bytes, the brightness's int32 at 2848, ... Check1 (0x54) at 2862, Check2
// (0x1d) at 2883, Check3 (0x5f) at 2899, 2900 bytes in all.
const unsigned kSetLength = 2900;
const unsigned kSetVersionMin = 6;
const unsigned kSetControlWays = 4;
const unsigned kSetControlActions = 59;
const unsigned kSetControlRecord = 12;
const unsigned kSetBrightness = 2848;
const unsigned kSetCheck1 = 2862;
const unsigned kSetCheck2 = 2883;
const unsigned kSetCheck3 = 2899;

inline long ReadLe32(const unsigned char *d)
{
    unsigned long v = (unsigned long)d[0] | ((unsigned long)d[1] << 8) | ((unsigned long)d[2] << 16) |
                      ((unsigned long)d[3] << 24);
    return v >= 0x80000000ul ? (long)(v - 0x80000000ul) - 0x7fffffffl - 1 : (long)v;
}

// the brightness in a gta_sa.set the game itself would load (LoadSettings' checks), or -1
inline int SetFileBrightness(const unsigned char *d, unsigned long length)
{
    if (!d || length != kSetLength)
        return -1;
    if (ReadLe32(d) < (long)kSetVersionMin)
        return -1;
    if (d[kSetCheck1] != 0x54 || d[kSetCheck2] != 0x1d || d[kSetCheck3] != 0x5f)
        return -1;
    unsigned at = 4;
    for (unsigned way = 0; way < kSetControlWays; way++)
        for (unsigned action = 0; action < kSetControlActions; action++, at += kSetControlRecord)
            if (ReadLe32(d + at) != (long)action)
                return -1;
    long value = ReadLe32(d + kSetBrightness);
    if (value < kBrightnessMin || value > kBrightnessMax)
        return -1;
    return (int)value;
}

// launcher.conf's brightness= (GTASA_PORT_BRIGHTNESS): the launcher's value for a game with no gta_sa.set yet, which
// the game then saves itself. A number 0..384 or nothing.
inline bool ParseBrightness(const char *text, int *out)
{
    if (!text || !*text)
        return false;
    char *end = NULL;
    long v = strtol(text, &end, 10);
    if (!end || *end || v < kBrightnessMin || v > kBrightnessMax)
        return false;
    *out = (int)v;
    return true;
}

// TimeCycle.cpp's ambient scale for the brightness (CalcColoursForPoint, unchanged PC code): 1 at the default
inline float AmbientMult(int brightness)
{
    if (brightness < 256)
        return (float)brightness / 256.0f * 0.8f + 0.2f;
    return (float)(brightness - 256) / 128.0f + 1.0f;
}

// ---- timecyc.dat ----

// GTA Extreme Indonesia v7.1's data/timecyc.dat (read-only reference, P11B)
const char kEiTimecycSha256[] = "73012ca6ad6a70fdcd6629e7bfda129fa708ccddf6a1294ed0a1effc69285ed8";

// the data lines' count and their fewest and most values (CTimeCycle::Initialise skips '/' and empty lines; 23
// weathers x 8 hours = 184 lines of 52 values in EI's, where vanilla PC's lack the last one)
inline int TimecycLines(const char *text, int *fewest, int *most)
{
    int lines = 0;
    *fewest = 0;
    *most = 0;
    const char *p = text;
    while (p && *p) {
        const char *end = p;
        while (*end && *end != '\n')
            end++;
        const char *s = p;
        while (s < end && (*s == ' ' || *s == '\t' || *s == '\r'))
            s++;
        if (s < end && *s != '/') {
            int values = 0;
            bool in = false;
            for (const char *c = s; c < end; c++) {
                bool space = *c == ' ' || *c == '\t' || *c == '\r';
                if (!space && !in)
                    values++;
                in = !space;
            }
            if (values > 0) {
                if (lines == 0 || values < *fewest)
                    *fewest = values;
                if (values > *most)
                    *most = values;
                lines++;
            }
        }
        p = *end ? end + 1 : end;
    }
    return lines;
}

}  // namespace graphics_parity

#endif
