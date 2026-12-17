// v1.0.1: PC EffectLoader's files for Android (EffectLoader.asi is x86 Windows code). A mod's models/effects/ folder
// (the game's or an enabled modloader pack's, DBALL Z's models/effects/Goku/) holds .png textures and .fxs effects,
// one effect system each in effects.fxp's text form. FxManager_c::LoadFxProject calls this after effects.fxp, with
// the "fx" texture dictionary current: the textures go into that dictionary first (what the effects' RwTextureRead
// finds), then the effects into the blueprint list, through the game's own LoadFxSystemBP. An effect whose name the
// game already has, or a file that fails effect_loader_check.h's checks, is skipped and logged.
#pragma once

class FxManager_c;

void PortEffectLoaderLoad(FxManager_c *manager);
