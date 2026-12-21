#include "gtaind_mods.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

#include "gtaind_formats.h"
#include "display_tuning.h"
#include "radar_scale.h"
#include "radar_shape.h"  // v1.1.0 (56) P08
#include "modloader.h"
#include "platform.h"  // ResolvePath

#include <sys/stat.h>
#include <unistd.h>

namespace {

bool Switch(int *cached, const char *name)
{
    if (*cached < 0) {
        const char *value = getenv(name);
        *cached = value && strcmp(value, "1") == 0;
        fprintf(stderr, "[gtaind] %s: %s\n", name, *cached ? "on" : "off");
    }
    return *cached != 0;
}

int imfx = -1, driverView = -1, widescreen = -1;  // v1.1.0 (56) P08: the radar's shape is radar_shape.h's
int hudDepth;
float aimScale = 1.0f;  // of the tangent of half the FOV

const gtaind::WidescreenConfig &Config()
{
    static gtaind::WidescreenConfig config;
    static bool loaded;
    if (loaded)
        return config;
    loaded = true;
    const char *data = getenv("GTASA_DATA");
    std::string path = std::string(data && *data ? data : ".") + "/GTASA_widescreen_fix.ini";
    FILE *file = fopen(path.c_str(), "rb");
    if (!file) {
        fprintf(stderr, "[widescreen] no %s, using its defaults\n", path.c_str());
        return config;
    }
    std::string all;
    char buffer[4096];
    size_t read;
    while (all.size() < 65536 && (read = fread(buffer, 1, sizeof(buffer), file)) > 0)
        all.append(buffer, read);
    fclose(file);
    int keys = 0;
    config = gtaind::ParseWidescreenIni(all, &keys);
    fprintf(stderr, "[widescreen] %d settings from %s\n", keys, path.c_str());
    return config;
}

bool HudScaled() { return hudDepth > 0 && PortWidescreenEnabled(); }

}  // namespace

bool PortImfxEnabled() { return Switch(&imfx, "GTASA_PORT_IMFX"); }
// v1.1.0 (56) P08: the minimap's shape (radar_shape.h), worked out once: the configured shape, the radardisc of the
// hud.txd the game opens (a mod's first, as CreateFileA does) and radarrect.asi beside the game
namespace {
radar_shape::Result radarShape;
radar_shape::Config radarConfig = radar_shape::CONFIG_AUTO;
radar_shape::Disc radarDisc = radar_shape::DISC_MISSING;
bool radarAsi;
std::string radarTxd;
long radarTxdSize = -1;
int radarShapeState;  // 0 not yet, 1 worked out

void ResolveRadarShape()
{
    if (radarShapeState)
        return;
    radarShapeState = 1;
    radarConfig = radar_shape::ConfigFrom(getenv("GTASA_PORT_RADARSHAPE"), getenv("GTASA_PORT_RADARRECT"));
    const char *mod = PortModLoaderFile("models\\hud.txd");
    radarTxd = mod ? std::string(mod) : ResolvePath("models\\hud.txd");
    std::string bytes;
    if (FILE *file = fopen(radarTxd.c_str(), "rb")) {
        char buffer[16384];
        size_t got;
        while (bytes.size() < (8u << 20) && (got = fread(buffer, 1, sizeof(buffer), file)) > 0)
            bytes.append(buffer, got);
        fclose(file);
        radarTxdSize = (long)bytes.size();
    }
    radarDisc = radar_shape::ClassifyTxd((const unsigned char *)bytes.data(), bytes.size());
    radarAsi = access(ResolvePath("radarrect.asi").c_str(), F_OK) == 0 ||
               access(ResolvePath("scripts/radarrect.asi").c_str(), F_OK) == 0;
    radarShape = radar_shape::Resolve(radarConfig, radarDisc, radarAsi);
}
}  // namespace

bool PortRadarRectEnabled()
{
    ResolveRadarShape();
    return radarShape.shape == radar_shape::SHAPE_SQUARE;
}

int PortRadarBorderKind()
{
    ResolveRadarShape();
    return (int)radarShape.border;
}

bool PortRadarOnRadar(float x, float y)
{
    ResolveRadarShape();
    return radar_shape::OnRadar(x, y, radarShape.shape);
}

void PortRadarShapeNote(int width, int height)
{
    static bool noted;
    if (noted)
        return;
    noted = true;
    ResolveRadarShape();
    const char *install = getenv("GTASA_PORT_INSTALL_ID");
    fprintf(stderr,
            "[radar] installation %s; configured %s; hud.txd %s (%ld bytes): radardisc %s; radarrect.asi %s; "
            "resolved %s (%s); mask %s; border %s; scale %.2f; screen %dx%d\n",
            install && *install ? install : "-", radar_shape::ConfigName(radarConfig),
            radarTxd.empty() ? "-" : radarTxd.c_str(), radarTxdSize, radar_shape::DiscName(radarDisc),
            radarAsi ? "there" : "not there", radar_shape::ShapeName(radarShape.shape),
            radar_shape::ReasonText(radarShape.reason), radar_shape::ShapeName(radarShape.shape),
            radar_shape::BorderName(radarShape.border), PortRadarScale(), width, height);
    // the launcher's and the HUD editor's preview of OTOMATIS (RadarShapeSetting.parseCache): this installation's
    // answer, rewritten each start (a changed hud.txd or choice shows at the next one)
    mkdir(ResolvePath("user").c_str(), 0755);
    std::string note = ResolvePath("user/radar_shape.txt");
    if (FILE *file = fopen(note.c_str(), "wb")) {
        fprintf(file, "configured=%s\nresolved=%s\ndisc=%s\nborder=%s\nasi=%d\nreason=%s\n",
                radar_shape::ConfigName(radarConfig), radar_shape::ShapeName(radarShape.shape),
                radar_shape::DiscName(radarDisc), radar_shape::BorderName(radarShape.border), radarAsi ? 1 : 0,
                radar_shape::ReasonLabel(radarShape.reason));
        fclose(file);
    }
}
bool PortDriverViewEnabled() { return Switch(&driverView, "GTASA_PORT_DRIVERVIEW"); }
bool PortWidescreenEnabled()
{
    if (__atomic_load_n(&widescreen, __ATOMIC_ACQUIRE) < 0)
        Switch(&widescreen, "GTASA_PORT_WIDESCREEN");
    return __atomic_load_n(&widescreen, __ATOMIC_ACQUIRE) != 0;
}

void PortSetWidescreenLive(bool on)
{
    PortWidescreenEnabled();  // the launcher's value read (and logged) first
    if ((__atomic_load_n(&widescreen, __ATOMIC_ACQUIRE) != 0) != on)
        fprintf(stderr, "[gtaind] widescreen: %s (live)\n", on ? "on" : "off");
    __atomic_store_n(&widescreen, on ? 1 : 0, __ATOMIC_RELEASE);
}

bool PortWidescreenActive(bool menuPrefUseWideScreen) { return menuPrefUseWideScreen && PortWidescreenEnabled(); }
bool PortWidescreenGamePref(bool menuPrefUseWideScreen) { return menuPrefUseWideScreen && !PortWidescreenEnabled(); }

namespace {
int widescreenRequest = -1;
int safeInset[4];  // ten-thousandths of the surface
}  // namespace

void PortRequestWidescreen(bool on) { __atomic_store_n(&widescreenRequest, on ? 1 : 0, __ATOMIC_RELEASE); }
int PortTakeWidescreenRequest() { return __atomic_exchange_n(&widescreenRequest, -1, __ATOMIC_ACQ_REL); }

void PortSetSafeInsets(float left, float right, float top, float bottom)
{
    const float in[4] = {left, right, top, bottom};
    bool changed = false;
    for (int i = 0; i < 4; i++) {
        float v = in[i] != in[i] || in[i] < 0.0f ? 0.0f : in[i] > 0.25f ? 0.25f : in[i];
        int units = (int)(v * 10000.0f + 0.5f);
        if (__atomic_exchange_n(&safeInset[i], units, __ATOMIC_ACQ_REL) != units)
            changed = true;
    }
    if (changed)
        fprintf(stderr, "[gtaind] safe insets: left %.4f right %.4f top %.4f bottom %.4f\n",
                PortSafeInsetFraction(0), PortSafeInsetFraction(1), PortSafeInsetFraction(2), PortSafeInsetFraction(3));
}

float PortSafeInsetFraction(int side)
{
    if (side < 0 || side > 3)
        return 0.0f;
    return __atomic_load_n(&safeInset[side], __ATOMIC_ACQUIRE) / 10000.0f;
}

static float SafePx(int side, float screenWidth)
{
    if (!(screenWidth > 0.0f))
        return 0.0f;
    float px = PortSafeInsetFraction(side) * screenWidth;
    float most = 0.10f * screenWidth;
    return px > most ? most : px;
}

float PortHudSafeLeftPx(float screenWidth) { return SafePx(0, screenWidth); }
float PortHudSafeRightPx(float screenWidth) { return SafePx(1, screenWidth); }

float PortHudSafeLeftUnits(float screenWidth, float screenHeight)
{
    float px = SafePx(0, screenWidth);
    if (px <= 0.0f)
        return 0.0f;
    float mult = PortHudMultX(screenWidth, screenHeight);
    return mult > 0.0f ? px / mult : 0.0f;
}

// Phase 7E: the launcher's HUD style (GTASA_PORT_HUD_STYLE): "android" puts the radar top left, as the mobile edition.
// v1.0.0 (v43): the in-game PENGATURAN LAUNCHER switches it live (JNI, the UI thread): atomic, and Radar.h / hud.cpp ask
// every frame, so the radar moves at the next frame
namespace {
int hudAndroid = -1;  // -1: GTASA_PORT_HUD_STYLE not read yet
const char *HudStyleName(int android) { return android ? "Android (radar top left)" : "PC (radar bottom left)"; }
}  // namespace

bool PortHudAndroidStyle()
{
    int android = __atomic_load_n(&hudAndroid, __ATOMIC_ACQUIRE);
    if (android < 0) {
        const char *value = getenv("GTASA_PORT_HUD_STYLE");
        int read = value && strcmp(value, "android") == 0;
        int expected = -1;
        if (__atomic_compare_exchange_n(&hudAndroid, &expected, read, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
            android = read;
            fprintf(stderr, "[gtaind] HUD style: %s\n", HudStyleName(android));
        } else {
            android = expected;  // a live value set meanwhile wins
        }
    }
    return android != 0;
}

extern "C" void PortSetHudAndroidStyle(int android)
{
    int value = android ? 1 : 0;
    PortHudAndroidStyle();  // the launcher's value read (and logged) first
    if (__atomic_exchange_n(&hudAndroid, value, __ATOMIC_ACQ_REL) != value)
        fprintf(stderr, "[gtaind] HUD style: %s (live)\n", HudStyleName(value));
}

// v1.0.3: Ukuran Peta (radar_scale.h). The value is a float's bits in an int, for the atomics; 0: not read yet
namespace {
int radarScaleBits;

float BitsToFloat(int bits)
{
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

int FloatToBits(float value)
{
    int bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}
}  // namespace

float PortRadarScale()
{
    int bits = __atomic_load_n(&radarScaleBits, __ATOMIC_ACQUIRE);
    if (bits == 0) {
        float read = port_radar_scale::Parse(getenv("GTASA_PORT_RADAR_SCALE"));
        int expected = 0;
        if (__atomic_compare_exchange_n(&radarScaleBits, &expected, FloatToBits(read), false, __ATOMIC_ACQ_REL,
                                        __ATOMIC_ACQUIRE)) {
            fprintf(stderr, "[gtaind] radar scale: %.2f\n", read);
            return read;
        }
        bits = expected;  // a live value set meanwhile wins
    }
    return BitsToFloat(bits);
}

extern "C" void PortSetRadarScale(float scale)
{
    float value = port_radar_scale::Clamp(scale);
    PortRadarScale();  // the launcher's value read (and logged) first
    int bits = FloatToBits(value);
    if (__atomic_exchange_n(&radarScaleBits, bits, __ATOMIC_ACQ_REL) != bits)
        fprintf(stderr, "[gtaind] radar scale: %.2f (live)\n", value);
}

float PortRadarLeftFor(bool android) { return android ? PORT_RADAR_ANDROID_LEFT : PORT_RADAR_PC_LEFT; }
float PortRadarTopFromBottomFor(bool android)
{
    // v1.0.3: PC's bottom left grows upwards with Ukuran Peta, the bottom room kept (radar_scale.h)
    return android ? port_radar_scale::AndroidTopFromBottom() : port_radar_scale::PcTopFromBottom(PortRadarScale());
}
float PortRadarLeft() { return PortRadarLeftFor(PortHudAndroidStyle()); }
float PortRadarTopFromBottom() { return PortRadarTopFromBottomFor(PortHudAndroidStyle()); }

float PortHudMultX(float width, float height)
{
    if (HudScaled() && height > 0.0f)
        return gtaind::WsHudMultX(Config(), height);
    return width / 640.0f;
}

float PortHudMultY(float width, float height)
{
    (void)width;
    if (HudScaled() && height > 0.0f)
        return gtaind::WsHudMultY(Config(), height);
    return height / 448.0f;
}

// v1.0.4 (v54): the sniper scope's layout with the HUD's own multipliers whether or not the HUD is being drawn
// (sniper_scope.h): Main.cpp's borders are drawn before PortHudBegin, the scope inside it
void PortSniperScopeLayout(float width, float height, float size, PortSniperScope *out)
{
    float multX = width / 640.0f, multY = height / 448.0f;
    if (PortWidescreenEnabled() && height > 0.0f)
    {
        multX = gtaind::WsHudMultX(Config(), height);
        multY = gtaind::WsHudMultY(Config(), height);
    }
    PortSniperScopeCompute(width, height, multX, multY, size, out);
}

void PortHudBegin() { hudDepth++; }

void PortHudEnd()
{
    if (hudDepth > 0)
        hudDepth--;
}

int PortHudSuspend()
{
    int depth = hudDepth;
    hudDepth = 0;
    return depth;
}

void PortHudResume(int depth) { hudDepth = depth; }

float PortRadarWidth(float screenHeight, float width, float height)
{
    if (HudScaled() && screenHeight > 0.0f)
        return gtaind::PortRadarWidthUnits(Config(), screenHeight, height);  // v1.1.0 (56) P08: circular
    return width;
}

float PortAspectRatio(float width, float height)
{
    return display_tuning::ProjectionAspect(gtaind::WsAspect(Config(), width, height), display_tuning::WorldWidth());
}

float PortWidescreenFov(float fov, float aspect, bool cutscene, float kmh)
{
    const gtaind::WidescreenConfig &config = Config();
    if (config.dontTouchFov)
        return fov;
    fov = gtaind::WsHorPlusFov(fov, aspect);
    if (kmh >= 0.0f && !(cutscene && config.restoreCutsceneFov))
        fov += gtaind::WsSpeedFov(config.speedFov, kmh);
    return fov > 150.0f ? 150.0f : fov;
}

void PortSetScreenFov(float game, float screen)
{
    aimScale = gtaind::WsFovScale(game, screen);
}

float PortAimFov(float fov) { return gtaind::WsScaleFov(fov, aimScale); }

float PortSubtitleScale()
{
    if (!PortWidescreenEnabled() || Config().subtitlesScale <= 0.0f)
        return 1.0f;
    return Config().subtitlesScale;
}

bool PortSmartCutsceneBorders() { return PortWidescreenEnabled() && Config().smartBorders; }
bool PortHideCrosshairDot() { return PortWidescreenEnabled() && Config().disableCrosshairDot; }
