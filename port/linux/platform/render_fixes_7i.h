// render_fixes_7i.h: Phase 7I's arithmetic, kept free of the game's globals so the host tests can check it as built.
// The guarded src/ hooks pass the game's values in.
#pragma once

// CClouds::RenderSkyPolys: half the width of the sky quads, one unit in front of the camera. PC's 1.4 covers
// 2 * atan(1.4) = 109 degrees; a 20:9 screen's widened FOV at speed goes past it and the bare frame showed as two slabs
// above the horizon. viewWindowX is the camera's tan(HFOV / 2); twice it leaves room for the camera's pitch and roll
inline float PortSkyHalfWidth(float viewWindowX)
{
    float half = 1.4f;
    if (viewWindowX > 0.0f && viewWindowX * 2.0f > half)
        half = viewWindowX * 2.0f;
    if (half > 16.0f)
        half = 16.0f;
    return half;
}

// CRenderer::SetupMapEntityVisibility: an HD model with a LOD stays HD out to 85 m (never past its own unscaled
// distance or the far clip) while the launcher's draw distance scale is below 1; farther ones keep the scaled distance
#define PORT_NEAR_HD_FLOOR 85.0f
inline float PortNearHdLodDist(float lodDist, float unscaled, float farLimit, float drawDistScale)
{
    if (drawDistScale >= 1.0f)
        return lodDist;
    float floor = unscaled < PORT_NEAR_HD_FLOOR ? unscaled : PORT_NEAR_HD_FLOOR;
    if (floor > farLimit)
        floor = farLimit;
    return lodDist < floor ? floor : lodDist;
}

// a corona colour channel: v7.1's timecyc.dat has a sprite brightness up to 5.1 (vanilla's at most 1), and the product
// wrapped round when cast to the corona's bytes
inline unsigned char PortCoronaByte(float value)
{
    if (!(value > 0.0f))
        return 0;
    if (value > 255.0f)
        return 255;
    return (unsigned char)value;
}

// the taxi light's brightness: vanilla's range of the sprite brightness (0..1) times 100
inline unsigned char PortTaxiLightByte(float spriteBrightness)
{
    return PortCoronaByte((spriteBrightness < 1.0f ? spriteBrightness : 1.0f) * 100.0f);
}

// CHud::DrawHelpText: where the help box's top left goes, in pixels. PC's is (34, 28) HUD units, which on a phone sat
// under the left dock's buttons (PC HUD), the radar (Android HUD) or half in a cutscene's side bar
struct PortHelpBoxInput
{
    float screenW, screenH;
    float multX, multY;      // pixels per HUD unit
    bool wideScreen;         // TheCamera.m_WideScreenOn
    bool smartBorders;       // PortSmartCutsceneBorders(): bars at the sides of a cutscene wider than 16:9
    bool androidHud;         // PortHudAndroidStyle(): the radar at the top left
    float radarRightUnits;   // the Android radar's right edge, in HUD units
    float safeLeftPx;        // v1.0.0: the display cutout's left safe inset
};

#define PORT_HELP_BOX_X 34.0f
#define PORT_HELP_BOX_Y 28.0f
#define PORT_HELP_BOX_WIDTH 200.0f
#define PORT_HELP_BOX_MARGIN 4.0f
#define PORT_HELP_SCREEN_MARGIN 16.0f

inline void PortHelpBoxOrigin(const PortHelpBoxInput &in, float *xPx, float *yPx)
{
    float x = PORT_HELP_BOX_X * in.multX;
    float y = PORT_HELP_BOX_Y * in.multY;
    if (in.wideScreen) {
        if (in.smartBorders) {
            float side = (in.screenW - in.screenH * (16.0f / 9.0f)) * 0.5f;
            if (side >= 1.0f && side + PORT_HELP_SCREEN_MARGIN * in.multX > x)
                x = side + PORT_HELP_SCREEN_MARGIN * in.multX;
        }
    } else if (in.androidHud) {
        float right = (in.radarRightUnits + 18.0f) * in.multX;
        if (right < in.screenW * 0.175f)
            right = in.screenW * 0.175f;
        if (right > x)
            x = right;
        if (y < in.screenH * 0.105f)
            y = in.screenH * 0.105f;
    } else if (x < in.screenW * 0.125f) {
        // right of the left dock (its edge about 0.06-0.08) and of the FPS badge's zone (0.12 wide, the box's top
        // at 28 units is inside its 0.12 height)
        x = in.screenW * 0.125f;
    }
    // v1.0.0: clear of a notch on the left (the cutout's safe inset), with the screen margin
    if (in.safeLeftPx > 0.0f && x < in.safeLeftPx + PORT_HELP_SCREEN_MARGIN * in.multX)
        x = in.safeLeftPx + PORT_HELP_SCREEN_MARGIN * in.multX;
    // the wrap (x + width - margin) stays a margin inside the screen
    float wrapRight = in.screenW - PORT_HELP_SCREEN_MARGIN * in.multX;
    float boxRight = x + (PORT_HELP_BOX_WIDTH - PORT_HELP_BOX_MARGIN) * in.multX;
    if (boxRight > wrapRight)
        x -= boxRight - wrapRight;
    if (x < 0.0f)
        x = 0.0f;
    *xPx = x;
    *yPx = y;
}
