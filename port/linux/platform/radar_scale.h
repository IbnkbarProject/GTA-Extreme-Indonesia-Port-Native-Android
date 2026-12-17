// v1.0.3: Ukuran Peta, the radar's size as a factor of PC's 94 x 76 HUD units (gtaind_mods.cpp PortRadarScale).
// Standard C++98 only, so the host tests run it as it is; HudLayoutManager.java's radarRect does the same sums.
//
// Up to v1.0.2 it was a constant 1.35 on Android (PORT_RADAR_SCALE). The launcher's slider (70% to 185%, step 5%)
// writes launcher.conf's radar_scale= (GTASA_PORT_RADAR_SCALE) and the in-game PENGATURAN LAUNCHER changes it live
// (JNI nativeSetRadarScale). The HUD asks every frame (Radar.h's RADAR_WIDTH / RADAR_HEIGHT), so the disc, its blips,
// the altimeter and the touch radar's tap (osw_linux.cpp PortRadarTick) follow at the next frame.
//
// PC HUD (bottom left): the top keeps the 1.35 disc's room under it, 124 - 76 * 1.35 = 21.4 units, so a bigger disc
// grows upwards and is never cut at the bottom, and a smaller one stays in the corner. HUD Android (top left) keeps
// its top 22 units down and grows downwards.
#pragma once

namespace port_radar_scale {

const float kMin = 0.70f;
const float kMax = 1.85f;
#if defined(__ANDROID__)
const float kDefault = 1.35f;
#else
const float kDefault = 1.0f;
#endif
const float kPcHeight = 76.0f;
const float kHudHeight = 448.0f;
const float kBorder = 4.0f;
const float kPcBottomRoom = 124.0f - 76.0f * 1.35f;  // 21.4: the room under the 1.35 disc, its border included
const float kAndroidTop = 22.0f;

// a scale from the launcher or the slider: out of range is clamped, garbage (NaN, 0, negative) is the default
inline float Clamp(float scale)
{
    if (!(scale > 0.0f))  // NaN too
        return kDefault;
    if (scale < kMin)
        return kMin;
    if (scale > kMax)
        return kMax;
    return scale;
}

// launcher.conf's text ("1.35", "135" as a percent)
inline float Parse(const char *text)
{
    if (!text || !*text)
        return kDefault;
    float value = 0.0f, fraction = 0.1f;
    bool dot = false, any = false;
    for (const char *c = text; *c; c++) {
        if (*c >= '0' && *c <= '9') {
            any = true;
            if (dot) {
                value += (float)(*c - '0') * fraction;
                fraction *= 0.1f;
            } else {
                value = value * 10.0f + (float)(*c - '0');
            }
        } else if ((*c == '.' || *c == ',') && !dot) {
            dot = true;
        } else if (*c != ' ' && *c != '%') {
            return kDefault;
        }
    }
    if (!any)
        return kDefault;
    if (value >= 10.0f)  // a percent
        value /= 100.0f;
    return Clamp(value);
}

// the disc's height in HUD units
inline float Height(float scale)
{
    return kPcHeight * Clamp(scale);
}

// PC HUD: the disc's top, up from the bottom of the 448-unit HUD (Radar.h RADAR_TOP_FROM_BOTTOM)
inline float PcTopFromBottom(float scale)
{
    float height = Height(scale);
    float top = height + kPcBottomRoom;
    float highest = kHudHeight - kAndroidTop;  // the border stays on the screen at the top too
    if (top > highest)
        top = highest;
    if (top < height + kBorder)
        top = height + kBorder;
    return top;
}

// HUD Android: the same, its top kAndroidTop units down
inline float AndroidTopFromBottom()
{
    return kHudHeight - kAndroidTop;
}

}  // namespace port_radar_scale
