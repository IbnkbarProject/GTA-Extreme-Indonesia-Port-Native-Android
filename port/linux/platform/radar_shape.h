// v1.1.0 (56) P08: the minimap's shape, one answer for the mask, the border, the blips' clamp and the radar tap
// (docs/RADAR_SHAPE.md). Standard C++98 only: tests/cpp/test_radar_shape.cpp runs it as it is.
//
// The bug: the launcher wrote radarrect=1 for every installation (its old default), which squares the mask
// (Radar.cpp DrawRadarMask) and the blips' clamp (LimitRadarPoint), while hud.cpp draws hud.txd's "radardisc" round
// the radar whatever it looks like. GTA Extreme Indonesia's hud.txd has a square-cornered radardisc (read-only, v7.1
// models/hud.txd, 64 x 64 DXT3: opaque from the outer corner along both edges); a clean San Andreas has the round
// ring. A clean install showed a square map inside a round ring.
//
// The answer here:
//   configured  AUTO (the default), ROUND or SQUARE: launcher.conf radarshape= (old launchers: radarrect=1/0)
//   evidence    the radardisc texture of the hud.txd the game really opens (PortModLoaderFile: a mod's wins), and
//               radarrect.asi beside the game
//   resolved    AUTO: the disc's shape when it has one (square / round), else radarrect.asi -> square, else round
//               (the game's own look is the safe fallback)
//   border      the texture when its shape is the resolved one, else a thin native ring or square drawn on the
//               mask's own edge (no square ring round a round map, no round ring round a square one, never both)
#pragma once

#include <math.h>
#include <stddef.h>
#include <string.h>

namespace radar_shape
{

enum Config
{
    CONFIG_AUTO = 0,
    CONFIG_ROUND,
    CONFIG_SQUARE
};

enum Shape
{
    SHAPE_ROUND = 0,
    SHAPE_SQUARE
};

enum Disc
{
    DISC_UNKNOWN = 0,  // read, but no clear shape (or a format not decoded here)
    DISC_ROUND,
    DISC_SQUARE,
    DISC_MISSING  // no hud.txd, or no radardisc in it
};

enum Border
{
    BORDER_TEXTURE = 0,  // hud.txd's radardisc, as the game draws it
    BORDER_NATIVE_RING,
    BORDER_NATIVE_SQUARE
};

enum Reason
{
    REASON_CHOSEN = 0,    // the player's ROUND / SQUARE
    REASON_DISC_SQUARE,   // AUTO: the radardisc is square
    REASON_DISC_ROUND,    // AUTO: the radardisc is round
    REASON_ASI,           // AUTO: no clear disc, radarrect.asi is there
    REASON_FALLBACK       // AUTO: nothing known: the game's round look
};

inline bool SameText(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
    {
        char x = *a, y = *b;
        if (x >= 'A' && x <= 'Z')
            x = (char)(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z')
            y = (char)(y - 'A' + 'a');
        if (x != y)
            return false;
    }
    return *a == *b;
}

// launcher.conf's radarshape (GTASA_PORT_RADARSHAPE), else the old radarrect (GTASA_PORT_RADARRECT). A value that is
// neither is AUTO (a broken file never forces a shape); nothing at all is AUTO too
inline Config ConfigFrom(const char *shape, const char *legacyRect)
{
    if (shape && *shape)
    {
        if (SameText(shape, "round"))
            return CONFIG_ROUND;
        if (SameText(shape, "square"))
            return CONFIG_SQUARE;
        return CONFIG_AUTO;  // "auto", or anything broken
    }
    if (legacyRect && *legacyRect)
    {
        if (!strcmp(legacyRect, "1"))
            return CONFIG_SQUARE;
        if (!strcmp(legacyRect, "0"))
            return CONFIG_ROUND;
    }
    return CONFIG_AUTO;
}

struct Result
{
    Shape shape;
    Border border;
    Reason reason;
};

inline Result Resolve(Config config, Disc disc, bool radarRectAsi)
{
    Result r;
    if (config == CONFIG_ROUND)
    {
        r.shape = SHAPE_ROUND;
        r.reason = REASON_CHOSEN;
    }
    else if (config == CONFIG_SQUARE)
    {
        r.shape = SHAPE_SQUARE;
        r.reason = REASON_CHOSEN;
    }
    else if (disc == DISC_SQUARE)
    {
        r.shape = SHAPE_SQUARE;
        r.reason = REASON_DISC_SQUARE;
    }
    else if (disc == DISC_ROUND)
    {
        r.shape = SHAPE_ROUND;
        r.reason = REASON_DISC_ROUND;
    }
    else if (radarRectAsi)
    {
        r.shape = SHAPE_SQUARE;
        r.reason = REASON_ASI;
    }
    else
    {
        r.shape = SHAPE_ROUND;
        r.reason = REASON_FALLBACK;
    }
    // A square disc has transparent padding and PC quarter-sprite margins that do not
    // follow the scaled mask. Draw its border directly at the transformed edges.
    // Use the active disc for AUTO detection, but never superimpose its
    // art over the generated outline (padding varies between installs).
    r.border = r.shape == SHAPE_ROUND ? BORDER_NATIVE_RING : BORDER_NATIVE_SQUARE;
    return r;
}

inline const char *ConfigName(Config c)
{
    return c == CONFIG_ROUND ? "round" : c == CONFIG_SQUARE ? "square" : "auto";
}

inline const char *ShapeName(Shape s)
{
    return s == SHAPE_SQUARE ? "square" : "round";
}

inline const char *DiscName(Disc d)
{
    switch (d)
    {
    case DISC_ROUND:
        return "round";
    case DISC_SQUARE:
        return "square";
    case DISC_MISSING:
        return "missing";
    default:
        return "unknown";
    }
}

inline const char *BorderName(Border b)
{
    return b == BORDER_TEXTURE ? "texture" : b == BORDER_NATIVE_RING ? "native ring" : "native square";
}

inline const char *ReasonText(Reason r)
{
    switch (r)
    {
    case REASON_CHOSEN:
        return "chosen in the launcher";
    case REASON_DISC_SQUARE:
        return "hud.txd radardisc is square";
    case REASON_DISC_ROUND:
        return "hud.txd radardisc is round";
    case REASON_ASI:
        return "radarrect.asi, radardisc not clear";
    default:
        return "nothing known: the game's round radar";
    }
}

// the launcher's words for the reason (user/radar_shape.txt, RadarShapeSetting.status)
inline const char *ReasonLabel(Reason r)
{
    switch (r)
    {
    case REASON_CHOSEN:
        return "dipilih di launcher";
    case REASON_DISC_SQUARE:
        return "radardisc hud.txd kotak";
    case REASON_DISC_ROUND:
        return "radardisc hud.txd bulat";
    case REASON_ASI:
        return "radarrect.asi, radardisc tidak jelas";
    default:
        return "tidak dikenal, bulat bawaan game";
    }
}

// ---- the radardisc's shape -----------------------------------------------------------------------------------------

// hud.cpp draws the texture as the radar's top-left quarter (its other three quarters mirrored): (0, 0) is the outer
// corner, (w - 1, h - 1) the radar's centre. A round ring's outer edge meets the diagonal about 0.29 of the way in
// (1 - 1/sqrt 2), a square frame's where it meets the edges. alpha: w * h bytes, row by row
inline Disc ClassifyAlpha(const unsigned char *alpha, int w, int h)
{
    if (!alpha || w < 8 || h < 8)
        return DISC_UNKNOWN;
    const int kOpaque = 128;
    int n = w < h ? w : h;
    int diagonal = -1, top = -1, left = -1;
    for (int k = 0; k < n && diagonal < 0; k++)
        if (alpha[k * w + k] >= kOpaque)
            diagonal = k;
    for (int y = 0; y < h && top < 0; y++)
        if (alpha[y * w + (w - 1)] >= kOpaque)
            top = y;
    for (int x = 0; x < w && left < 0; x++)
        if (alpha[(h - 1) * w + x] >= kOpaque)
            left = x;
    if (diagonal < 0 || top < 0 || left < 0)
        return DISC_UNKNOWN;  // no edge on one of the three lines
    int edge = top > left ? top : left;
    int gap = diagonal - edge;
    if (gap * 100 >= n * 15)
        return DISC_ROUND;
    if (gap * 100 <= n * 6 && gap * 100 >= -n * 6)
        return DISC_SQUARE;
    return DISC_UNKNOWN;
}

// ---- a PC hud.txd's radardisc (RenderWare texture dictionary, D3D8 / D3D9 native textures) --------------------------

inline unsigned Read32(const unsigned char *p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

inline unsigned Read16(const unsigned char *p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8);
}

const int kMaxSide = 512;

// DXT1/3/5 alpha of one 4 x 4 block into out (w wide); dxt: 1, 3 or 5
inline void BlockAlpha(const unsigned char *b, int dxt, unsigned char *out, int w, int h, int bx, int by)
{
    unsigned char a[16];
    if (dxt == 1)
    {
        unsigned c0 = Read16(b), c1 = Read16(b + 2), bits = Read32(b + 4);
        for (int k = 0; k < 16; k++)
            a[k] = (c0 <= c1 && ((bits >> (2 * k)) & 3) == 3) ? 0 : 255;
    }
    else if (dxt == 3)
    {
        for (int k = 0; k < 16; k++)
            a[k] = (unsigned char)(((b[k / 2] >> ((k & 1) * 4)) & 15) * 17);
    }
    else
    {
        unsigned a0 = b[0], a1 = b[1], table[8];
        table[0] = a0;
        table[1] = a1;
        if (a0 > a1)
            for (int i = 0; i < 6; i++)
                table[2 + i] = ((6 - i) * a0 + (i + 1) * a1) / 7;
        else
        {
            for (int i = 0; i < 4; i++)
                table[2 + i] = ((4 - i) * a0 + (i + 1) * a1) / 5;
            table[6] = 0;
            table[7] = 255;
        }
        unsigned lo = Read32(b + 2), hi = Read16(b + 6);
        for (int k = 0; k < 16; k++)
        {
            int bit = 3 * k;
            unsigned index = bit < 30 ? (lo >> bit) & 7 : bit == 30 ? ((lo >> 30) | (hi << 2)) & 7 : (hi >> (bit - 32)) & 7;
            a[k] = (unsigned char)table[index];
        }
    }
    for (int k = 0; k < 16; k++)
    {
        int x = bx + (k & 3), y = by + (k >> 2);
        if (x < w && y < h)
            out[y * w + x] = a[k];
    }
}

// The radardisc's alpha (w * h into alpha, at most kMaxSide square), or false: from the first texture called name in
// a TXD. Decodes DXT1/3/5, 8888, 1555, 4444, 888 (opaque) and 8-bit palettes; anything else is false (DISC_UNKNOWN)
inline bool FindAlpha(const unsigned char *data, size_t size, const char *name, unsigned char *alpha, int *outW,
                      int *outH, bool *found)
{
    *found = false;
    if (!data || size < 12 || Read32(data) != 0x16)
        return false;
    size_t end = 12 + (size_t)Read32(data + 4);
    if (end > size)
        end = size;
    size_t at = 12;
    while (at + 12 <= end)
    {
        unsigned type = Read32(data + at), length = Read32(data + at + 4);
        size_t body = at + 12, next = body + length;
        if (next > end || next < body)
            return false;
        if (type == 0x15 && body + 12 <= next && Read32(data + body) == 1)
        {
            size_t s = body + 12, sEnd = s + Read32(data + body + 4);
            if (sEnd > next || s + 92 > sEnd)
                return false;
            char texName[33];
            memcpy(texName, data + s + 8, 32);
            texName[32] = 0;
            if (SameText(texName, name))
            {
                *found = true;
                unsigned platform = Read32(data + s), format = Read32(data + s + 72), d3d = Read32(data + s + 76);
                int w = (int)Read16(data + s + 80), h = (int)Read16(data + s + 82);
                int depth = data[s + 84];
                int compression = data[s + 87];
                if (w <= 0 || h <= 0 || w > kMaxSide || h > kMaxSide || (platform != 8 && platform != 9))
                    return false;
                int dxt = 0;
                if (platform == 9 && (d3d == 0x31545844u || d3d == 0x33545844u || d3d == 0x35545844u))
                    dxt = d3d == 0x31545844u ? 1 : d3d == 0x33545844u ? 3 : 5;  // 'DXT1', 'DXT3', 'DXT5'
                else if (platform == 8 && compression)
                    dxt = compression;
                if (dxt != 0 && dxt != 1 && dxt != 3 && dxt != 5)
                    return false;
                size_t p = s + 88;
                const unsigned char *palette = NULL;
                if (!dxt && (format & 0x2000))
                {
                    palette = data + p;
                    p += 256 * 4;
                }
                else if (!dxt && (format & 0x4000))
                    return false;  // 4-bit palettes: not a radardisc anyone ships
                if (p + 4 > sEnd)
                    return false;
                size_t bytes = Read32(data + p);
                const unsigned char *px = data + p + 4;
                if (p + 4 + bytes > sEnd)
                    return false;
                *outW = w;
                *outH = h;
                if (dxt)
                {
                    size_t block = dxt == 1 ? 8 : 16, need = (size_t)((w + 3) / 4) * (size_t)((h + 3) / 4) * block;
                    if (bytes < need)
                        return false;
                    size_t i = 0;
                    for (int by = 0; by < h; by += 4)
                        for (int bx = 0; bx < w; bx += 4, i += block)
                            BlockAlpha(px + i, dxt, alpha, w, h, bx, by);
                    return true;
                }
                unsigned kind = format & 0xF00;
                size_t bpp = palette ? 1 : depth == 32 ? 4 : depth == 16 ? 2 : depth == 24 ? 3 : 0;
                if (!bpp || bytes < (size_t)w * h * bpp)
                    return false;
                for (int i = 0; i < w * h; i++)
                {
                    const unsigned char *q = px + i * bpp;
                    unsigned char a;
                    if (palette)
                        a = palette[q[0] * 4 + 3];
                    else if (kind == 0x500 && bpp == 4)
                        a = q[3];  // 8888: B G R A
                    else if (kind == 0x100 && bpp == 2)
                        a = (Read16(q) & 0x8000) ? 255 : 0;  // 1555
                    else if (kind == 0x300 && bpp == 2)
                        a = (unsigned char)(((Read16(q) >> 12) & 15) * 17);  // 4444
                    else if ((kind == 0x600 || kind == 0x200) && (bpp == 4 || bpp == 3 || bpp == 2))
                        a = 255;  // 888 / 565: no alpha
                    else
                        return false;
                    alpha[i] = a;
                }
                return true;
            }
        }
        at = next;
    }
    return false;
}

// hud.txd's bytes -> the radardisc's shape
inline Disc ClassifyTxd(const unsigned char *data, size_t size)
{
    static unsigned char alpha[kMaxSide * kMaxSide];
    int w = 0, h = 0;
    bool found = false;
    if (!data || !size)
        return DISC_MISSING;
    if (!FindAlpha(data, size, "radardisc", alpha, &w, &h, &found))
        return found ? DISC_UNKNOWN : DISC_MISSING;
    return ClassifyAlpha(alpha, w, h);
}

// ---- geometry, in the radar's own space (CRadar::TransformRadarPointToScreenSpace's -1 .. 1) ------------------------

// the mask's quarter circles: this many steps of a quarter (PC: 6; 16 keeps the polygon within 0.2% of the circle)
const int kArcSteps = 16;

// the j-th point (0 .. kArcSteps) of a corner's quarter circle; corner: CRadar's radarCorners order, (-1, 1), (1, 1),
// (1, -1), (-1, -1)
inline void ArcPoint(int corner, int j, float *x, float *y)
{
    static const float kCx[4] = {-1.0f, 1.0f, 1.0f, -1.0f};
    static const float kCy[4] = {1.0f, 1.0f, -1.0f, -1.0f};
    float angle = j * (3.14159265f * 0.5f) / kArcSteps;
    *x = (float)cos(angle) * kCx[corner & 3];
    *y = (float)sin(angle) * kCy[corner & 3];
}

// a point on the minimap (the radar tap): inside the circle, or the square
inline bool OnRadar(float x, float y, Shape shape)
{
    if (shape == SHAPE_SQUARE)
        return x >= -1.0f && x <= 1.0f && y >= -1.0f && y <= 1.0f;
    return x * x + y * y <= 1.0f;
}

// the native ring's k-th point (0 .. 4 * kArcSteps, the last the first again), anticlockwise from (1, 0): the same
// angles as the mask's quarter circles (ArcPoint), so the ring's inner edge is the mask's own polygon
inline void RingPoint(int k, float *x, float *y)
{
    const int steps = 4 * kArcSteps;
    float angle = (k % steps) * (2.0f * 3.14159265f) / steps;
    *x = (float)cos(angle);
    *y = (float)sin(angle);
}

// an inner point (screen space) moved t pixels away from the centre: the ring's outer edge
inline void Outward(float cx, float cy, float ix, float iy, float t, float *ox, float *oy)
{
    float dx = ix - cx, dy = iy - cy;
    float length = (float)sqrt(dx * dx + dy * dy);
    float grow = length > 0.0f ? t / length : 0.0f;
    *ox = ix + dx * grow;
    *oy = iy + dy * grow;
}

// Darken the map itself underneath the icons. Keep the centre readable,
// then ramp into the disc's inner shadow. Alpha is independent of render scale.
inline int ShadeAlpha(float x, float y)
{
    float opacity = 52.0f + (x*x + y*y) * 104.0f;
    return opacity >= 178.f ? 178 : (int)(opacity + 0.5f);
}

// Thin square frame, heavier circular bezel, scaled at the actual HUD height.
inline float BorderPixels(float screenHeight, int kind)
{
    float t = (kind == BORDER_NATIVE_SQUARE ? 2.0f : 6.0f) * screenHeight / 720.0f;
    return t < 1.0f ? 1.0f : t;
}

}  // namespace radar_shape
