// The GTA Extreme Indonesia v7.1 .asi ports' switches and settings, as the game's code asks for them. No game
// headers. The launcher sets GTASA_PORT_IMFX, _RADARRECT, _DRIVERVIEW and _WIDESCREEN to 1; unset is off.
#pragma once

bool PortImfxEnabled();
// v1.1.0 (56) P08: true when the minimap is square (radar_shape.h: launcher.conf radarshape=, the hud.txd's radardisc,
// radarrect.asi): the mask, the blips' clamp and the radar tap follow it
bool PortRadarRectEnabled();
// the border round the minimap: 0 hud.txd's radardisc, 1 a native ring, 2 a native square (radar_shape.h Border)
int PortRadarBorderKind();
// a point in the radar's -1 .. 1 space is on the minimap (its circle or square)
bool PortRadarOnRadar(float x, float y);
// one [radar] line (installation, configured / resolved shape and why, mask, border, scale, screen), the first call
void PortRadarShapeNote(int width, int height);
// Radar.cpp: the native ring or square in place of the radardisc (hud.cpp, when PortRadarBorderKind() is not 0)
void PortRadarDrawNativeBorder();
bool PortDriverViewEnabled();
bool PortWidescreenEnabled();
// v1.0.0: LAYAR LEBAR, live. The launcher's switch (GTASA_PORT_WIDESCREEN) is where it starts; the game's own Display
// menu toggle (m_PrefsUseWideScreen) and the in-game PENGATURAN LAUNCHER change it while the game runs
void PortSetWidescreenLive(bool on);
// the widescreen fix's screen-shaped aspect applies only with both the menu's LAYAR LEBAR and the port's switch on
bool PortWidescreenActive(bool menuPrefUseWideScreen);
// what the game's own code (cinematic borders, the help box's drop, IS_WIDESCREEN_ON_IN_OPTIONS) sees of the menu's
// LAYAR LEBAR: with the widescreen fix on it draws its smart borders, so the game behaves as with the setting off, as
// v39 did (the setting was off there)
bool PortWidescreenGamePref(bool menuPrefUseWideScreen);
// a change asked from another thread (JNI), taken by the game's thread: -1 none, else 0/1
int PortTakeWidescreenRequest();
void PortRequestWidescreen(bool on);
// the Display menu's toggle changed m_PrefsUseWideScreen (platform/osw_linux.cpp)
void PortWidescreenMenuToggled(bool on);

// v1.0.0 Auto Aim (platform/osw_linux.cpp): GTA SA's lock-on with the touch camera. On by default; the launcher's
// GTASA_PORT_AUTO_AIM=0 starts it off, the in-game settings switch it live (JNI)
bool PortAutoAimEnabled();
void PortSetAutoAimEnabled(bool on);
// a camera drag (mouse counts in one frame, |x| + |y|) past this breaks the lock
#define PORT_AUTO_AIM_BREAK_MOUSE 18.0f

// v1.0.0: the display cutout's safe insets, as fractions of the surface (GameActivity's window insets). The HUD keeps
// its right (clock, money, bars, weapon, wanted, names) and left (radar, help box) elements inside them
void PortSetSafeInsets(float left, float right, float top, float bottom);
float PortSafeInsetFraction(int side);  // 0 left, 1 right, 2 top, 3 bottom
// pixels on a screen `screenWidth` wide, at most a tenth of it
float PortHudSafeLeftPx(float screenWidth);
float PortHudSafeRightPx(float screenWidth);
// the left inset in HUD units (PortHudMultX's) for the radar's RADAR_LEFT
float PortHudSafeLeftUnits(float screenWidth, float screenHeight);

// the HUD's 640 x 448 units in pixels on a width x height screen: the screen's own stretch, except while the
// in-game HUD draws with the widescreen fix on (PortHudBegin/PortHudEnd)
float PortHudMultX(float width, float height);
float PortHudMultY(float width, float height);
// v1.0.4 (v54): the sniper scope's texture and black borders from one layout (sniper_scope.h)
#include "sniper_scope.h"
void PortSniperScopeLayout(float width, float height, float size, PortSniperScope *out);
void PortHudBegin();
void PortHudEnd();
// for what inside the HUD keeps the stretched mapping (script text); returns what to pass to PortHudResume
int PortHudSuspend();
void PortHudResume(int depth);

// CRadar's RADAR_WIDTH in HUD units
float PortRadarWidth(float screenHeight, float width, float height);

// Phase 7E: the radar's place in the 640 x 448 HUD units (Radar.h's RADAR_LEFT and RADAR_TOP_FROM_BOTTOM): PC's
// (40 from the left, its top 104 up from the bottom), or with the launcher's HUD Android the top left corner
#define PORT_HUD_HEIGHT 448.0f
#define PORT_RADAR_PC_LEFT 40.0f
#define PORT_RADAR_PC_TOP_FROM_BOTTOM 104.0f  // PC's: still places the zone and vehicle names and the trip skip
// Phase 7G: the radar drawn 1.35 times PC's 94 x 76 (a 20:9 phone showed it some 150 px tall), its top raised to 124 up
// from the bottom so the bigger disc's border stays on the screen (124 - 102.6 - 4 = 17.4 units spare)
#define PORT_RADAR_PC_WIDTH 94.0f
#define PORT_RADAR_PC_HEIGHT 76.0f
// v1.0.3: Ukuran Peta: the factor is the player's now (radar_scale.h): 0.70 to 1.85, 1.35 by default on Android and
// 1.0 (PC's) on a desktop build. launcher.conf's radar_scale= (GTASA_PORT_RADAR_SCALE) starts it, the in-game
// PENGATURAN LAUNCHER changes it live (JNI nativeSetRadarScale, the UI thread): atomic, asked every frame
float PortRadarScale();
extern "C" void PortSetRadarScale(float scale);
#define PORT_RADAR_SCALE (PortRadarScale())
#define PORT_RADAR_ANDROID_LEFT 28.0f
#define PORT_RADAR_ANDROID_TOP 22.0f  // from the top: the disc's 4-unit border stays on the screen
bool PortHudAndroidStyle();
// v1.0.0 (v43): Gaya HUD live (the in-game PENGATURAN LAUNCHER, JNI): 1 Android, 0 PC
extern "C" void PortSetHudAndroidStyle(int android);
float PortRadarLeftFor(bool android);
float PortRadarTopFromBottomFor(bool android);
float PortRadarLeft();
float PortRadarTopFromBottom();

float PortAspectRatio(float width, float height);
// the game's FOV made the screen's; kmh < 0 outside a vehicle
float PortWidescreenFov(float fov, float aspect, bool cutscene, float kmh);
// what the last frame's widening did to the game's FOV `game` (drawn as `screen`), and that applied to a camera's own
// FOV: aim rays must go through the screen as it is drawn
void PortSetScreenFov(float game, float screen);
float PortAimFov(float fov);
float PortSubtitleScale();
bool PortSmartCutsceneBorders();
bool PortHideCrosshairDot();
