// What GTA Extreme Indonesia v7.1's .asi mods read and compute: imfx's lensflare.dat and moonphases.dat,
// GTASA_widescreen_fix.ini, and the pure math of the widescreen, rectangular radar and driver view ports.
// Standard C++ only and nothing of the game's, so they can be checked on the PC against the real files.
#pragma once

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

namespace gtaind {

// ---- text ----------------------------------------------------------------

inline std::string Trim(const std::string &text)
{
    size_t start = 0, end = text.size();
    while (start < end && (unsigned char)text[start] <= ' ')
        start++;
    while (end > start && (unsigned char)text[end - 1] <= ' ')
        end--;
    return text.substr(start, end - start);
}

// The trimmed lines of a whole file
inline std::vector<std::string> Lines(const std::string &all)
{
    std::vector<std::string> lines;
    size_t start = 0;
    while (start < all.size()) {
        size_t end = all.find('\n', start);
        if (end == std::string::npos)
            end = all.size();
        lines.push_back(Trim(all.substr(start, end - start)));
        start = end + 1;
    }
    return lines;
}

// '\' -> '/': the mod's files name their textures the Windows way
inline std::string Slashes(std::string path)
{
    for (size_t i = 0; i < path.size(); i++)
        if (path[i] == '\\')
            path[i] = '/';
    return path;
}

// ---- imfx: lensflare.dat ---------------------------------------------------

enum { MAX_FLARE_SPRITES = 30 };
enum FlareRotation { FLARE_NONE, FLARE_IN, FLARE_OUT };

struct FlareSprite {
    float distance, pointRotate, width, height, angle;
    int rotation;
    int r, g, b, a;
    int srcBlend, dstBlend;
    std::string path;
};

inline bool BlendInRange(int blend) { return blend >= 1 && blend <= 11; }

// One sprite per line of 13 fields; comments, blank and short lines are skipped
inline std::vector<FlareSprite> ParseLensflare(const std::string &all)
{
    std::vector<FlareSprite> sprites;
    std::vector<std::string> lines = Lines(all);
    for (size_t i = 0; i < lines.size() && sprites.size() < MAX_FLARE_SPRITES; i++) {
        if (lines[i].empty() || lines[i][0] == '#')
            continue;
        FlareSprite sprite;
        char rotation[16], path[256];
        if (sscanf(lines[i].c_str(), "%f %f %f %f %f %15s %d %d %d %d %d %d %255s", &sprite.distance,
                   &sprite.pointRotate, &sprite.width, &sprite.height, &sprite.angle, rotation, &sprite.r, &sprite.g,
                   &sprite.b, &sprite.a, &sprite.srcBlend, &sprite.dstBlend, path) != 13)
            continue;
        if (!BlendInRange(sprite.srcBlend) || !BlendInRange(sprite.dstBlend))
            continue;
        sprite.rotation = rotation[0] == 'i' ? FLARE_IN : rotation[0] == 'o' ? FLARE_OUT : FLARE_NONE;
        sprite.path = Slashes(path);
        sprites.push_back(sprite);
    }
    return sprites;
}

// ---- imfx: moonphases.dat ------------------------------------------------

struct MoonConfig {
    std::string path;
    float size;
    float r, g, b, a;
    int srcBlend, dstBlend;
};

// Four values in order, comments and blank lines between them
inline bool ParseMoonphases(const std::string &all, MoonConfig *moon)
{
    std::vector<std::string> values;
    std::vector<std::string> lines = Lines(all);
    for (size_t i = 0; i < lines.size(); i++)
        if (!lines[i].empty() && lines[i][0] != '#')
            values.push_back(lines[i]);
    if (values.size() < 4)
        return false;
    char path[256];
    if (sscanf(values[0].c_str(), "%255s", path) != 1 || sscanf(values[1].c_str(), "%f", &moon->size) != 1 ||
        sscanf(values[2].c_str(), "%f %f %f %f", &moon->r, &moon->g, &moon->b, &moon->a) != 4 ||
        sscanf(values[3].c_str(), "%d %d", &moon->srcBlend, &moon->dstBlend) != 2)
        return false;
    if (!BlendInRange(moon->srcBlend) || !BlendInRange(moon->dstBlend))
        return false;
    moon->path = Slashes(path);
    return true;
}

// The frame of moon.png's 4 x 6 atlas for a day of the month (imfx's CMoonphases::Draw)
inline void MoonFrame(int day, int daysInMonth, float *u, float *v)
{
    int id = daysInMonth > 1 ? (int)((float)(day - 1) / (float)(daysInMonth - 1) * 23.0f) : 0;
    if (id < 0)
        id = 0;
    if (id > 23)
        id = 23;
    *u = (id % 4) * 0.25f;
    *v = (id / 4) * (1.0f / 6.0f);
}

// ---- GTASA_widescreen_fix.ini ----------------------------------------------

// the defaults the file documents, which a scale of 0 stands for
const float WS_HUD_WIDTH_SCALE = 0.62221788786f;
const float WS_HUD_HEIGHT_SCALE = 0.66666670937f;
const float WS_RADAR_WIDTH_SCALE = 0.80354591724f;
const float WS_RADAR_CIRCULAR_SCALE = 0.831f;
const float WS_BASE_ASPECT = 4.0f / 3.0f;

struct WidescreenConfig {
    std::string forceAspect;
    float hudWidthScale, hudHeightScale, radarWidthScale, subtitlesScale, speedFov;
    bool restoreCutsceneFov, dontTouchFov, smartBorders, disableCrosshairDot;

    WidescreenConfig()
        : forceAspect("auto"), hudWidthScale(0.0f), hudHeightScale(0.0f), radarWidthScale(0.0f), subtitlesScale(1.0f),
          speedFov(10.0f), restoreCutsceneFov(true), dontTouchFov(false), smartBorders(true), disableCrosshairDot(true)
    {
    }
};

// a finite number within [0, max], or `fallback`
inline float WsNumber(const std::string &value, float max, float fallback)
{
    char *end;
    float number = (float)strtod(value.c_str(), &end);
    if (end == value.c_str() || !(number >= 0.0f && number <= max))
        return fallback;
    return number;
}

// "key = value // comment" lines; unknown keys (PC-only ones among them) are left alone
inline WidescreenConfig ParseWidescreenIni(const std::string &all, int *keysRead)
{
    WidescreenConfig config;
    int keys = 0;
    std::vector<std::string> lines = Lines(all);
    for (size_t i = 0; i < lines.size(); i++) {
        std::string line = lines[i];
        size_t comment = line.find("//");
        if (comment != std::string::npos)
            line.erase(comment);
        size_t equals = line.find('=');
        if (equals == std::string::npos)
            continue;
        std::string key = Trim(line.substr(0, equals));
        std::string value = Trim(line.substr(equals + 1));
        if (value.empty())
            continue;
        keys++;
        if (key == "ForceAspectRatio")
            config.forceAspect = value;
        else if (key == "HudWidthScale")
            config.hudWidthScale = WsNumber(value, 4.0f, config.hudWidthScale);
        else if (key == "HudHeightScale")
            config.hudHeightScale = WsNumber(value, 4.0f, config.hudHeightScale);
        else if (key == "RadarWidthScale")
            config.radarWidthScale = WsNumber(value, 4.0f, config.radarWidthScale);
        else if (key == "SubtitlesScale")
            config.subtitlesScale = WsNumber(value, 4.0f, config.subtitlesScale);
        else if (key == "CarSpeedDependantFOV")
            config.speedFov = WsNumber(value, 1000.0f, config.speedFov);
        else if (key == "RestoreCutsceneFOV")
            config.restoreCutsceneFov = atoi(value.c_str()) != 0;
        else if (key == "DontTouchFOV")
            config.dontTouchFov = atoi(value.c_str()) != 0;
        else if (key == "SmartCutsceneBorders")
            config.smartBorders = atoi(value.c_str()) != 0;
        else if (key == "DisableWhiteCrosshairDot")
            config.disableCrosshairDot = atoi(value.c_str()) != 0;
        else
            keys--;
    }
    if (keysRead)
        *keysRead = keys;
    return config;
}

// ---- widescreen math -------------------------------------------------------

inline float WsAspect(const WidescreenConfig &config, float width, float height)
{
    float w, h;
    if (sscanf(config.forceAspect.c_str(), "%f:%f", &w, &h) == 2 && w > 0.0f && h > 0.0f && w / h >= 1.0f &&
        w / h <= 4.0f)
        return w / h;
    return width > 0.0f && height > 0.0f ? width / height : WS_BASE_ASPECT;
}

// The horizontal FOV that keeps 4:3's vertical one at `aspect` (CameraSize takes the FOV as horizontal)
inline float WsHorPlusFov(float fov, float aspect)
{
    const float rad = 3.14159265f / 180.0f;
    float wide = 2.0f * (float)atan(tan(fov * 0.5f * rad) * aspect / WS_BASE_ASPECT) / rad;
    return wide > 150.0f ? 150.0f : wide;
}

// degrees added at `kmh`; the divisor is the ini's CarSpeedDependantFOV (0: off)
inline float WsSpeedFov(float divisor, float kmh)
{
    if (divisor <= 0.0f || !(kmh > 0.0f))
        return 0.0f;
    return (kmh < 350.0f ? kmh : 350.0f) / divisor;
}

// how much wider (in the tangent of the half angle) `screen` is than `game`, and a FOV widened by as much
inline float WsFovScale(float game, float screen)
{
    const float half = 3.14159265f / 360.0f;
    if (!(game > 0.0f && game < 180.0f && screen > 0.0f && screen < 180.0f))
        return 1.0f;
    return (float)(tan(screen * half) / tan(game * half));
}

inline float WsScaleFov(float fov, float scale)
{
    const float half = 3.14159265f / 360.0f;
    if (scale == 1.0f)
        return fov;
    return (float)(atan(tan(fov * half) * scale) / half);
}

// the game's 640 x 448 HUD units to pixels, in the proportions a 4:3 screen of this height gives them
inline float WsHudMultX(const WidescreenConfig &config, float height)
{
    float scale = config.hudWidthScale > 0.0f ? config.hudWidthScale / WS_HUD_WIDTH_SCALE : 1.0f;
    return height / 480.0f * scale;
}

inline float WsHudMultY(const WidescreenConfig &config, float height)
{
    float scale = config.hudHeightScale > 0.0f ? config.hudHeightScale / WS_HUD_HEIGHT_SCALE : 1.0f;
    return height / 448.0f * scale;
}

// The radar's width in HUD x units, for its pixels to be height * RadarWidthScale / 0.831 wide (0.831: circular)
inline float WsRadarWidthUnits(const WidescreenConfig &config, float height, float radarHeightUnits)
{
    float scale = config.radarWidthScale > 0.0f ? config.radarWidthScale : WS_RADAR_WIDTH_SCALE;
    float heightPixels = radarHeightUnits * WsHudMultY(config, height);
    return heightPixels * (scale / WS_RADAR_CIRCULAR_SCALE) / WsHudMultX(config, height);
}

// v1.1.0 (56) P08: the port's radar width: the ini's RadarWidthScale when it sets one, else the circular 0.831 (the
// fix's own default, 0.80354, leaves the radar 3.3% narrower than tall: an oval disc, a square that is not square)
inline float PortRadarWidthScale(const WidescreenConfig &config)
{
    return config.radarWidthScale > 0.0f ? config.radarWidthScale : WS_RADAR_CIRCULAR_SCALE;
}

inline float PortRadarWidthUnits(const WidescreenConfig &config, float height, float radarHeightUnits)
{
    float heightPixels = radarHeightUnits * WsHudMultY(config, height);
    return heightPixels * (PortRadarWidthScale(config) / WS_RADAR_CIRCULAR_SCALE) / WsHudMultX(config, height);
}

// ---- radarrect.asi ---------------------------------------------------------

// radarrect.asi's replacement for CRadar::LimitRadarPoint off the map screen: the radar is the square
// [-1, 1]². Returns the magnitude inside the circle, 0.99 in the square's corners (so their blips aren't faded)
// and the magnitude outside, where the point moves to the square's edge by its angle
inline float LimitRadarSquare(float *x, float *y)
{
    float distance = (float)sqrt(*x * *x + *y * *y);
    if (!(distance > 1.0f))
        return distance;
    if (*x > -1.0f && *x < 1.0f && *y > -1.0f && *y < 1.0f)
        return 0.99f;
    const float degrees = 57.2957795f;
    const float sqrt2 = 1.41421356f;
    float angle = (float)atan2(*y, *x) * degrees;
    if (angle > -45.0f && angle <= 45.0f) {
        *x = 1.0f;
        *y = (float)sin(angle / degrees) * sqrt2;
    } else if (angle > 45.0f && angle <= 135.0f) {
        *x = (float)cos(angle / degrees) * sqrt2;
        *y = 1.0f;
    } else if (angle > -135.0f && angle <= -45.0f) {
        *x = (float)cos(angle / degrees) * sqrt2;
        *y = -1.0f;
    } else {
        *x = -1.0f;
        *y = (float)sin(angle / degrees) * sqrt2;
    }
    return distance;
}

// ---- driverview.asi --------------------------------------------------------

const float DRIVER_VIEW_MAX_YAW = 2.35619449f;     // 135 degrees either way
const float DRIVER_VIEW_MIN_PITCH = -1.04719755f;  // -60 degrees
const float DRIVER_VIEW_MAX_PITCH = 1.30899694f;   // 75 degrees
const float DRIVER_VIEW_UP_OFFSET = 0.08f;         // from the head bone
const float DRIVER_VIEW_FRONT_OFFSET = 0.06f;
const float DRIVER_VIEW_NEAR_CLIP = 0.05f;

// one mouse unit turns the view one degree
inline void DriverViewTurn(float mouseX, float mouseY, float *yaw, float *pitch)
{
    const float rad = 3.14159265f / 180.0f;
    *yaw += mouseX * rad;
    *pitch += mouseY * rad;
    if (*yaw < -DRIVER_VIEW_MAX_YAW)
        *yaw = -DRIVER_VIEW_MAX_YAW;
    if (*yaw > DRIVER_VIEW_MAX_YAW)
        *yaw = DRIVER_VIEW_MAX_YAW;
    if (*pitch < DRIVER_VIEW_MIN_PITCH)
        *pitch = DRIVER_VIEW_MIN_PITCH;
    if (*pitch > DRIVER_VIEW_MAX_PITCH)
        *pitch = DRIVER_VIEW_MAX_PITCH;
}

// The view's front and up from the driver's matrix axes (right, forward, up) and the two angles
inline void DriverViewBasis(const float right[3], const float forward[3], const float up[3], float yaw, float pitch,
                            float front[3], float viewUp[3])
{
    float sy = (float)sin(yaw), cy = (float)cos(yaw);
    float sp = (float)sin(pitch), cp = (float)cos(pitch);
    for (int i = 0; i < 3; i++) {
        float ahead = right[i] * sy + forward[i] * cy;
        front[i] = up[i] * sp + ahead * cp;
        viewUp[i] = up[i] * cp - ahead * sp;
    }
}

}  // namespace gtaind
