// v1.1.0 (56) P08 (REG-254..259): port/linux/platform/radar_shape.h, the minimap's one shape for the mask, the border,
// the blips' clamp and the radar tap, and its guarded call sites (Radar.cpp, hud.cpp, gtaind_mods.cpp, osw_linux.cpp).
#include "harness.h"
#include "radar_shape.h"
#include "gtaind_formats.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

namespace
{

typedef std::vector<unsigned char> Bytes;

std::string Read(const std::string &path)
{
    std::string text;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return text;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        text.append(buf, n);
    fclose(f);
    return text;
}

std::string Text(const std::string &path)
{
    std::string raw = Read(path), out;
    for (size_t i = 0; i < raw.size(); i++)
        if (raw[i] != '\r')
            out += raw[i];
    return out;
}

std::string Game(const char *rel)  // relative to src/
{
    const char *root = getenv("GTAIND_GAME_SRC");
    return Text(std::string(root ? root : "../../src") + "/" + rel);
}

std::string Platform(const char *name)
{
    const char *root = getenv("GTAIND_PLATFORM_SRC");
    return Text(std::string(root ? root : ".") + "/" + name);
}

bool Has(const std::string &text, const char *what)
{
    return text.find(what) != std::string::npos;
}

std::string Between(const std::string &text, const std::string &from, const std::string &to)
{
    size_t a = text.find(from);
    if (a == std::string::npos)
        return "";
    size_t b = text.find(to, a + from.size());
    return b == std::string::npos ? "" : text.substr(a, b - a);
}

// ---- synthetic radardisc quarters (outer corner at 0, 0; the radar's centre at w, w) -------------------------------

enum Look
{
    RING,         // the game's round ring
    FRAME,        // a square frame (GTA Extreme Indonesia's)
    FRAME_INSET,  // a square frame two pixels in from the edges
    EMPTY,
    SOLID,
    CHAMFER  // a frame with cut corners: neither round nor square
};

std::vector<unsigned char> Alpha(Look look, int w)
{
    std::vector<unsigned char> a(w * w, 0);
    for (int y = 0; y < w; y++)
        for (int x = 0; x < w; x++)
        {
            float dx = (float)(w - x), dy = (float)(w - y), d = (float)sqrt(dx * dx + dy * dy);
            bool on = false;
            if (look == RING)
                on = d <= w - 1 && d >= w - 7;
            else if (look == FRAME)
                on = x >= 1 && y >= 1 && (x <= 6 || y <= 6);
            else if (look == FRAME_INSET)
                on = x >= 3 && y >= 3 && (x <= 8 || y <= 8);
            else if (look == SOLID)
                on = true;
            else if (look == CHAMFER)
                on = x >= 1 && y >= 1 && (x <= 6 || y <= 6) && x + y >= w / 5;
            a[y * w + x] = on ? 255 : 0;
        }
    return a;
}

void Put32(Bytes &b, unsigned v)
{
    for (int i = 0; i < 4; i++)
        b.push_back((unsigned char)(v >> (8 * i)));
}

void Put16(Bytes &b, unsigned v)
{
    b.push_back((unsigned char)v);
    b.push_back((unsigned char)(v >> 8));
}

Bytes Chunk(unsigned type, const Bytes &payload)
{
    Bytes b;
    Put32(b, type);
    Put32(b, (unsigned)payload.size());
    Put32(b, 0x1803FFFF);
    b.insert(b.end(), payload.begin(), payload.end());
    return b;
}

enum Format
{
    F_DXT1,
    F_DXT3,
    F_DXT5,
    F_8888,
    F_1555,
    F_4444,
    F_PAL8,
    F_D3D8_DXT3,
    F_565  // no alpha
};

// one texture: name, a w x w alpha in the format
Bytes Texture(const char *name, Format format, const std::vector<unsigned char> &alpha, int w)
{
    Bytes s;
    bool d3d8 = format == F_D3D8_DXT3;
    Put32(s, d3d8 ? 8 : 9);
    Put32(s, 0x1102);
    char n[32] = {0}, m[32] = {0};
    strncpy(n, name, 31);
    s.insert(s.end(), n, n + 32);
    s.insert(s.end(), m, m + 32);
    unsigned raster = 0x500, d3d = 21;
    int depth = 32, compression = 0;
    switch (format)
    {
    case F_DXT1: raster = 0x100; d3d = 0x31545844u; depth = 16; compression = 8; break;
    case F_DXT3: raster = 0x300; d3d = 0x33545844u; depth = 16; compression = 9; break;
    case F_DXT5: raster = 0x300; d3d = 0x35545844u; depth = 16; compression = 9; break;
    case F_8888: raster = 0x500; d3d = 21; depth = 32; break;
    case F_1555: raster = 0x100; d3d = 25; depth = 16; break;
    case F_4444: raster = 0x300; d3d = 26; depth = 16; break;
    case F_PAL8: raster = 0x2500; d3d = 41; depth = 8; break;
    case F_D3D8_DXT3: raster = 0x300; d3d = 1; depth = 16; compression = 3; break;
    case F_565: raster = 0x200; d3d = 23; depth = 16; break;
    }
    Put32(s, raster);
    Put32(s, d3d);
    Put16(s, (unsigned)w);
    Put16(s, (unsigned)w);
    s.push_back((unsigned char)depth);
    s.push_back(1);
    s.push_back(4);
    s.push_back((unsigned char)compression);
    Bytes pixels;
    if (format == F_PAL8)
    {
        for (int i = 0; i < 256; i++)
        {
            s.push_back(0);
            s.push_back(0);
            s.push_back(0);
            s.push_back(i == 1 ? 255 : 0);
        }
        for (int i = 0; i < w * w; i++)
            pixels.push_back(alpha[i] ? 1 : 0);
    }
    else if (format == F_8888)
        for (int i = 0; i < w * w; i++)
        {
            pixels.push_back(0);
            pixels.push_back(0);
            pixels.push_back(0);
            pixels.push_back(alpha[i]);
        }
    else if (format == F_1555 || format == F_4444 || format == F_565)
        for (int i = 0; i < w * w; i++)
            Put16(pixels, format == F_1555 ? (alpha[i] ? 0x8000u : 0u) : format == F_4444 ? (alpha[i] ? 0xF000u : 0u)
                                                                                           : 0x1234u);
    else
        for (int by = 0; by < w; by += 4)
            for (int bx = 0; bx < w; bx += 4)
            {
                if (format == F_DXT1)
                {
                    // c0 <= c1: index 3 transparent, 0 opaque
                    Put16(pixels, 0);
                    Put16(pixels, 1);
                    unsigned bits = 0;
                    for (int k = 0; k < 16; k++)
                        if (!alpha[(by + k / 4) * w + bx + k % 4])
                            bits |= 3u << (2 * k);
                    Put32(pixels, bits);
                    continue;
                }
                if (format == F_DXT5)
                {
                    pixels.push_back(255);  // a0
                    pixels.push_back(0);    // a1: index 1 = 0
                    unsigned long long bits = 0;
                    for (int k = 0; k < 16; k++)
                        if (!alpha[(by + k / 4) * w + bx + k % 4])
                            bits |= 1ull << (3 * k);
                    for (int i = 0; i < 6; i++)
                        pixels.push_back((unsigned char)(bits >> (8 * i)));
                }
                else
                {
                    for (int k = 0; k < 16; k += 2)
                    {
                        unsigned lo = alpha[(by + k / 4) * w + bx + k % 4] ? 15 : 0;
                        unsigned hi = alpha[(by + (k + 1) / 4) * w + bx + (k + 1) % 4] ? 15 : 0;
                        pixels.push_back((unsigned char)(lo | (hi << 4)));
                    }
                }
                Put16(pixels, 0);
                Put16(pixels, 0);
                Put32(pixels, 0);
            }
    Put32(s, (unsigned)pixels.size());
    s.insert(s.end(), pixels.begin(), pixels.end());
    return Chunk(0x15, Chunk(1, s));
}

Bytes Dictionary(const std::vector<Bytes> &textures)
{
    Bytes head;
    Put16(head, (unsigned)textures.size());
    Put16(head, 0);
    Bytes body = Chunk(1, head);
    for (size_t i = 0; i < textures.size(); i++)
        body.insert(body.end(), textures[i].begin(), textures[i].end());
    Bytes ext;
    Bytes e = Chunk(3, ext);
    body.insert(body.end(), e.begin(), e.end());
    return Chunk(0x16, body);
}

radar_shape::Disc Classify(const Bytes &b)
{
    return radar_shape::ClassifyTxd(b.empty() ? NULL : &b[0], b.size());
}

}  // namespace

int main()
{
    using namespace radar_shape;

    CASE("configured shape: launcher.conf radarshape, the old radarrect, a broken value", "REG-254");
    {
        CHECK_EQ(ConfigFrom("auto", NULL), (int)CONFIG_AUTO);
        CHECK_EQ(ConfigFrom("round", "1"), (int)CONFIG_ROUND);  // the new key wins over the old
        CHECK_EQ(ConfigFrom("SQUARE", "0"), (int)CONFIG_SQUARE);
        CHECK_EQ(ConfigFrom("Round", NULL), (int)CONFIG_ROUND);
        CHECK_EQ(ConfigFrom("bulat??", "1"), (int)CONFIG_AUTO);  // broken: AUTO, never the old key's forced square
        CHECK_EQ(ConfigFrom("", "1"), (int)CONFIG_SQUARE);       // an old launcher.conf: as before
        CHECK_EQ(ConfigFrom(NULL, "0"), (int)CONFIG_ROUND);
        CHECK_EQ(ConfigFrom(NULL, "x"), (int)CONFIG_AUTO);
        CHECK_EQ(ConfigFrom(NULL, NULL), (int)CONFIG_AUTO);
        CHECK(std::string(ConfigName(CONFIG_SQUARE)) == "square" && std::string(ShapeName(SHAPE_ROUND)) == "round");
    }

    CASE("resolve: AUTO by evidence, ROUND / SQUARE as chosen, the border never doubled or mismatched", "REG-255");
    {
        // AUTO
        Result r = Resolve(CONFIG_AUTO, DISC_SQUARE, true);  // GTA Extreme Indonesia
        CHECK(r.shape == SHAPE_SQUARE && r.border == BORDER_NATIVE_SQUARE && r.reason == REASON_DISC_SQUARE);
        r = Resolve(CONFIG_AUTO, DISC_ROUND, false);  // a clean San Andreas
        CHECK(r.shape == SHAPE_ROUND && r.border == BORDER_NATIVE_RING && r.reason == REASON_DISC_ROUND);
        r = Resolve(CONFIG_AUTO, DISC_ROUND, true);  // radarrect.asi left over, a round custom HUD: the art wins
        CHECK(r.shape == SHAPE_ROUND && r.border == BORDER_NATIVE_RING);
        r = Resolve(CONFIG_AUTO, DISC_UNKNOWN, true);
        CHECK(r.shape == SHAPE_SQUARE && r.border == BORDER_NATIVE_SQUARE && r.reason == REASON_ASI);
        r = Resolve(CONFIG_AUTO, DISC_MISSING, false);
        CHECK(r.shape == SHAPE_ROUND && r.border == BORDER_NATIVE_RING && r.reason == REASON_FALLBACK);
        r = Resolve(CONFIG_AUTO, DISC_UNKNOWN, false);
        CHECK(r.shape == SHAPE_ROUND && r.border == BORDER_NATIVE_RING);
        // chosen
        r = Resolve(CONFIG_ROUND, DISC_SQUARE, true);  // round on GTA EI: a native ring, not the square texture
        CHECK(r.shape == SHAPE_ROUND && r.border == BORDER_NATIVE_RING && r.reason == REASON_CHOSEN);
        r = Resolve(CONFIG_SQUARE, DISC_ROUND, false);  // square on a clean game: a native square, no round ring
        CHECK(r.shape == SHAPE_SQUARE && r.border == BORDER_NATIVE_SQUARE && r.reason == REASON_CHOSEN);
        r = Resolve(CONFIG_SQUARE, DISC_SQUARE, false);
        CHECK(r.border == BORDER_NATIVE_SQUARE);
        r = Resolve(CONFIG_ROUND, DISC_ROUND, true);
        CHECK(r.border == BORDER_NATIVE_RING);
        // every combination: the texture only when its shape is the radar's, else the native border of the radar's
        int combos = 0;
        for (int c = 0; c < 3; c++)
            for (int d = 0; d < 4; d++)
                for (int a = 0; a < 2; a++)
                {
                    Result x = Resolve((Config)c, (Disc)d, a != 0);
                    CHECK(x.border == (x.shape == SHAPE_ROUND ? BORDER_NATIVE_RING
                                                                                          : BORDER_NATIVE_SQUARE));
                    combos++;
                }
        CHECK_EQ(combos, 24);
        CHECK(std::string(ReasonText(REASON_DISC_SQUARE)).find("square") != std::string::npos);
        CHECK(std::string(BorderName(BORDER_NATIVE_RING)) == "native ring" && std::string(DiscName(DISC_MISSING)) == "missing");
    }

    CASE("the radardisc's shape from its alpha and from a TXD in every format a PC hud.txd uses", "REG-256");
    {
        int sides[] = {16, 32, 64, 128};
        for (int i = 0; i < 4; i++)
        {
            int w = sides[i];
            CHECK_EQ(ClassifyAlpha(&Alpha(RING, w)[0], w, w), (int)DISC_ROUND);
            CHECK_EQ(ClassifyAlpha(&Alpha(FRAME, w)[0], w, w), (int)DISC_SQUARE);
            CHECK_EQ(ClassifyAlpha(&Alpha(EMPTY, w)[0], w, w), (int)DISC_UNKNOWN);
            CHECK_EQ(ClassifyAlpha(&Alpha(SOLID, w)[0], w, w), (int)DISC_SQUARE);
        }
        CHECK_EQ(ClassifyAlpha(&Alpha(FRAME_INSET, 64)[0], 64, 64), (int)DISC_SQUARE);
        CHECK_EQ(ClassifyAlpha(&Alpha(CHAMFER, 64)[0], 64, 64), (int)DISC_UNKNOWN);
        CHECK_EQ(ClassifyAlpha(NULL, 64, 64), (int)DISC_UNKNOWN);
        CHECK_EQ(ClassifyAlpha(&Alpha(RING, 64)[0], 4, 4), (int)DISC_UNKNOWN);  // too small to tell

        Format formats[] = {F_DXT1, F_DXT3, F_DXT5, F_8888, F_1555, F_4444, F_PAL8, F_D3D8_DXT3};
        for (int f = 0; f < 8; f++)
        {
            std::vector<Bytes> round, square;
            round.push_back(Texture("radar_north", F_8888, Alpha(SOLID, 16), 16));
            round.push_back(Texture("radardisc", formats[f], Alpha(RING, 64), 64));
            square.push_back(Texture("RadarDisc", formats[f], Alpha(FRAME, 64), 64));  // the name's case aside
            CHECK_EQ(Classify(Dictionary(round)), (int)DISC_ROUND);
            CHECK_EQ(Classify(Dictionary(square)), (int)DISC_SQUARE);
        }
        std::vector<Bytes> opaque;
        opaque.push_back(Texture("radardisc", F_565, Alpha(RING, 64), 64));
        CHECK_EQ(Classify(Dictionary(opaque)), (int)DISC_SQUARE);  // no alpha: an opaque block, never round
        std::vector<Bytes> none;
        none.push_back(Texture("radar_north", F_8888, Alpha(SOLID, 16), 16));
        CHECK_EQ(Classify(Dictionary(none)), (int)DISC_MISSING);
        CHECK_EQ(Classify(Bytes()), (int)DISC_MISSING);
        // broken files: never a crash, never a guessed shape
        std::vector<Bytes> one;
        one.push_back(Texture("radardisc", F_DXT3, Alpha(RING, 64), 64));
        Bytes good = Dictionary(one);
        int cuts[] = {4, 12, 40, 100, 140, 300, 1000};
        for (int c = 0; c < 7; c++)
        {
            Bytes cut(good.begin(), good.begin() + cuts[c]);
            Disc d = Classify(cut);
            CHECK(d == DISC_MISSING || d == DISC_UNKNOWN);
        }
        Bytes junk(5000, 0x5A);
        CHECK_EQ(Classify(junk), (int)DISC_MISSING);
        Bytes big = good;
        big[12 + 12 + 4 + 12 + 12 + 80] = 0;  // the width: 0
        big[12 + 12 + 4 + 12 + 12 + 81] = 0;
        Disc d = Classify(big);
        CHECK(d == DISC_UNKNOWN || d == DISC_MISSING);

        // GTA Extreme Indonesia v7.1's own hud.txd (read-only, from its folder when it is on this machine)
        std::string ei = Read("C:/Program Files (x86)/GTAind Naufal/GTA Extreme Indonesia v7.1/models/hud.txd");
        if (ei.empty())
            printf("    SKIP GTA Extreme Indonesia's hud.txd: not on this machine\n");
        else
        {
            CHECK_EQ(ei.size(), (size_t)394648);
            CHECK_EQ(ClassifyTxd((const unsigned char *)ei.data(), ei.size()), (int)DISC_SQUARE);
        }
    }

    CASE("geometry: the mask's quarter circles, the ring on the same polygon, the tap, the border width", "REG-257");
    {
        // the arc as PC's (cos, sin times the corner's signs), on the unit circle
        static const float cx[4] = {-1, 1, 1, -1}, cy[4] = {1, 1, -1, -1};
        for (int c = 0; c < 4; c++)
            for (int j = 0; j <= kArcSteps; j++)
            {
                float x, y;
                ArcPoint(c, j, &x, &y);
                float a = j * 1.5707963f / kArcSteps;
                CHECK_NEAR(x, (float)cos(a) * cx[c], 1e-5f);
                CHECK_NEAR(y, (float)sin(a) * cy[c], 1e-5f);
            }
        // PC's own 6 steps are among the 16? no: the finer polygon is within 0.2% of the circle, PC's 0.9%
        CHECK(cos(3.14159265 / 4 / kArcSteps) > 0.998);
        // every ring point is one of the mask's points, and every mask point a ring point: one polygon
        int matched = 0;
        for (int k = 0; k <= 4 * kArcSteps; k++)
        {
            float rx, ry;
            RingPoint(k, &rx, &ry);
            bool found = false;
            for (int c = 0; c < 4 && !found; c++)
                for (int j = 0; j <= kArcSteps && !found; j++)
                {
                    float x, y;
                    ArcPoint(c, j, &x, &y);
                    found = fabs(x - rx) < 1e-5f && fabs(y - ry) < 1e-5f;
                }
            matched += found ? 1 : 0;
        }
        CHECK_EQ(matched, 4 * kArcSteps + 1);
        float x0, y0, xe, ye;
        RingPoint(0, &x0, &y0);
        RingPoint(4 * kArcSteps, &xe, &ye);
        CHECK(x0 == xe && y0 == ye);  // closed
        // the outer edge t pixels out, along the radius, whatever the radar's pixel size
        float ox, oy;
        Outward(100, 100, 160, 100, 2.0f, &ox, &oy);
        CHECK_NEAR(ox, 162.0f, 1e-4f);
        CHECK_NEAR(oy, 100.0f, 1e-4f);
        Outward(100, 100, 100, 100, 2.0f, &ox, &oy);  // a degenerate radar: no NaN
        CHECK(ox == 100.0f && oy == 100.0f);
        // the tap: a round radar's corners take nothing, a square's do
        CHECK(OnRadar(0.7f, 0.7f, SHAPE_ROUND));
        CHECK(!OnRadar(0.9f, 0.9f, SHAPE_ROUND));
        CHECK(OnRadar(0.9f, 0.9f, SHAPE_SQUARE));
        CHECK(OnRadar(-1.0f, 1.0f, SHAPE_SQUARE));
        CHECK(!OnRadar(1.01f, 0.0f, SHAPE_SQUARE));
        CHECK(!OnRadar(0.0f, -1.01f, SHAPE_ROUND));
        // the border: 1.5 px at 720 lines, as much more as taller, at least 1
        CHECK(ShadeAlpha(0,0)==52 && ShadeAlpha(.25f,0)>52);
        CHECK(ShadeAlpha(.5f,0)==78 && ShadeAlpha(1,0)==156 && ShadeAlpha(1,1)==178);
        for (int i=0;i<100;++i) {
            float r=i*.01f;
            CHECK(ShadeAlpha(r,0)==ShadeAlpha(0,-r));
            CHECK(ShadeAlpha(r,0)<=ShadeAlpha(r+.01f,0));
        }
        CHECK_NEAR(BorderPixels(720,BORDER_NATIVE_SQUARE), 2.f, 1e-5f);
        CHECK_NEAR(BorderPixels(720,BORDER_NATIVE_RING), 6.f, 1e-5f);
        CHECK_NEAR(BorderPixels(1080,BORDER_NATIVE_SQUARE), 3.f, 1e-5f);
        CHECK_NEAR(BorderPixels(1080,BORDER_NATIVE_RING), 9.f, 1e-5f);
    }

    CASE("no oval: the radar is as wide as tall in pixels on every screen and size, unless the ini says otherwise",
         "REG-258");
    {
        const int screens[][2] = {{1280, 720}, {1366, 768}, {1600, 720}, {1920, 1080}, {2160, 1080}, {2340, 1080},
                                  {2400, 1080}, {2560, 1080}, {2560, 1440}, {2048, 1536}, {1920, 1200}};
        const float scales[] = {0.70f, 1.00f, 1.35f, 1.85f};
        gtaind::WidescreenConfig defaults;
        int checked = 0;
        for (int s = 0; s < 11; s++)
            for (int k = 0; k < 4; k++)
            {
                float h = (float)screens[s][1];
                float units = 76.0f * scales[k];
                float heightPx = units * gtaind::WsHudMultY(defaults, h);
                float widthPx = gtaind::PortRadarWidthUnits(defaults, h, units) * gtaind::WsHudMultX(defaults, h);
                CHECK_NEAR(widthPx, heightPx, 0.01f);
                // the ring's width on that screen, proportional, never under a pixel
                CHECK(BorderPixels(h,BORDER_NATIVE_SQUARE) >= 1.0f && BorderPixels(h,BORDER_NATIVE_RING) <= 6.f * h / 720.0f + 1e-4f);
                checked++;
            }
        CHECK_EQ(checked, 44);
        gtaind::WidescreenConfig chosen;
        chosen.radarWidthScale = 0.80354591724f;  // a player's own ini value is kept
        float h = 1080, units = 102.6f;
        CHECK(gtaind::PortRadarWidthUnits(chosen, h, units) * gtaind::WsHudMultX(chosen, h) <
              units * gtaind::WsHudMultY(chosen, h) * 0.98f);
        CHECK_NEAR(gtaind::PortRadarWidthScale(defaults), gtaind::WS_RADAR_CIRCULAR_SCALE, 1e-6f);
    }

    CASE("wiring: one shape for the mask, the border, the clamp, the tap; PC's code in #else; one [radar] line",
         "REG-259");
    {
        std::string radar = Game("Game/FrontEnd/Radar.cpp");
        CHECK(!radar.empty());
        std::string mask = Between(radar, "void CRadar::DrawRadarMask()", "void CRadar::StreamRadarSections(");
        CHECK(Has(mask, "    PortRadarShapeNote(RsGlobal.screenWidth, RsGlobal.screenHeight);\n"
                        "    int32 roundedCorners = PortRadarRectEnabled() ? 0 : 4;"));
        CHECK(Has(mask, "radar_shape::ArcPoint(i, j, &radarPt.x, &radarPt.y);"));
        CHECK(Has(mask, "RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, gPortRadarFan, radar_shape::kArcSteps + 2);"));
        CHECK(Has(mask, "#else\n    for (i = 0; i < 4; i++)\n    {\n        radarPt = radarCorners[i];"));  // PC's
        CHECK(Has(mask, "        RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, CSprite2d::maVertices, 8);\n    }\n#endif"));
        std::string border = Between(radar, "void PortRadarDrawNativeBorder()", "\n}\n");
        CHECK(Has(border, "if (kind == radar_shape::BORDER_TEXTURE)\n        return;"));
        CHECK(Has(border, "radar_shape::RingPoint(k, &at.x, &at.y);"));
        CHECK(Has(border, "radar_shape::Outward(centre.x, centre.y, inner.x, inner.y, t, &outerX, &outerY);"));
        CHECK(Has(border, "float t = radar_shape::BorderPixels((float)RsGlobal.screenHeight, kind);"));
        CHECK(Has(border, "PortRadarSquareShade(left, top, right, bottom);"));
        CHECK(Has(border, "PortRadarStrip(fade, (steps + 1) * 2);"));
        CHECK(Has(border, "PortRadarStrip(gPortRadarRing, (steps + 1) * 2);"));
        std::string strip = Between(radar, "static void PortRadarStrip(", "\n}\n");
        CHECK(Has(strip, "RwRenderStateSet(rwRENDERSTATESHADEMODE, shade);"));
        CHECK(Has(strip, "RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, alphaTest);"));
        // the states it changes are put back
        const char *states[] = {"TEXTURERASTER", "VERTEXALPHAENABLE", "SRCBLEND", "DESTBLEND", "ZTESTENABLE",
                                "ZWRITEENABLE", "SHADEMODE", "ALPHATESTFUNCTION"};
        for (int i = 0; i < 8; i++)
        {
            std::string get = std::string("RwRenderStateGet(rwRENDERSTATE") + states[i];
            CHECK(Has(strip, get.c_str()));
        }
        CHECK(Has(strip, "RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, zWrite);"));
        CHECK(Has(strip, "RwRenderStateSet(rwRENDERSTATETEXTURERASTER, raster);"));
        std::string limit = Between(radar, "float CRadar::LimitRadarPoint(CVector2D &radarPt)", "\n}\n");
        CHECK(Has(limit, "if (FrontEndMenuManager.DisplayingMap)\n        return radarPt.Magnitude();"));  // map
        CHECK(Has(limit, "if (PortRadarRectEnabled())\n            return gtaind::LimitRadarSquare("));
        std::string hud = Game("Game/FrontEnd/hud.cpp");
        std::string disc = Between(hud, "        if (PortRadarBorderKind() == 0)\n        {\n#endif", "CRadar::DrawBlips();");
        CHECK(!disc.empty());
        size_t draws = 0;
        for (size_t at = disc.find("Sprites[HUD_RADAR_DISC].Draw("); at != std::string::npos;
             at = disc.find("Sprites[HUD_RADAR_DISC].Draw(", at + 1))
            draws++;
        CHECK_EQ(draws, (size_t)4);  // all four quarters inside the texture branch
        CHECK(Has(disc, "#if defined(PLATFORM_LINUX)\n        }\n        else\n            PortRadarDrawNativeBorder();\n#endif"));
        std::string mods = Platform("gtaind_mods.cpp");
        std::string resolve = Between(mods, "void ResolveRadarShape()", "\n}\n");
        CHECK(Has(resolve, "if (radarShapeState)\n        return;"));  // once
        CHECK(Has(resolve, "radar_shape::ConfigFrom(getenv(\"GTASA_PORT_RADARSHAPE\"), getenv(\"GTASA_PORT_RADARRECT\"))"));
        CHECK(Has(resolve, "const char *mod = PortModLoaderFile(\"models\\\\hud.txd\");"));  // the file really opened
        CHECK(Has(resolve, "radar_shape::Resolve(radarConfig, radarDisc, radarAsi)"));
        CHECK(Has(Between(mods, "bool PortRadarRectEnabled()", "\n}\n"), "return radarShape.shape == radar_shape::SHAPE_SQUARE;"));
        CHECK(Has(Between(mods, "bool PortRadarOnRadar(", "\n}\n"), "radar_shape::OnRadar(x, y, radarShape.shape)"));
        CHECK(Has(Between(mods, "void PortRadarShapeNote(", "\n}\n"), "if (noted)\n        return;"));
        CHECK(Has(mods, "return gtaind::PortRadarWidthUnits(Config(), screenHeight, height);"));
        std::string osw = Platform("osw_linux.cpp");
        CHECK(Has(Between(osw, "extern \"C\" void PortRadarTick(void)", "\n}\n"),
                  "if (!PortRadarOnRadar(radarPt.x, radarPt.y))\n        return;"));
    }
    return gtaind_test::Finish("radar_shape");
}
