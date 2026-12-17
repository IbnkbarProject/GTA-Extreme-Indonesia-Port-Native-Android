// GTA Extreme Indonesia v7.1's imfx.asi, built into the engine: its sun lens flare, its moon phases, water drops
// on the screen and coronas that stay round. Its files are read from GTASA_DATA/imfx; a part whose file is missing
// stays the game's own.
#pragma once

#include <rwcore.h>

class CVector;

void PortImfxLoad();    // CCoronas::Init
void PortImfxUnload();  // CCoronas::Shutdown

// round coronas and stars: their widths follow their heights
bool PortImfxProportionalCoronas();

// true if the mod's lens flare stands in for the game's flares (sun and headlights); PortImfxLensflare draws it
bool PortImfxHasLensflare();
void PortImfxLensflare(const CVector &coronaPos, const RwV3d &screen);

// the moon with its phase at `screen`; false if the game is to draw its own
bool PortImfxDrawMoon(const RwV3d &screen, int brightness);

void PortImfxWaterDropsClean();
void PortImfxWaterDropsUpdate();
void PortImfxWaterDropsRender();
