// v1.0.1: what a PC EffectLoader file must be before the game's own effect loader (fxLoad.cpp) reads it. The game
// trusts its effects.fxp: a NAME or TEXTURE longer than its 32-byte buffers, a NUM_PRIMS past FX_MAX_PRIMS or a
// line fgets splits would overrun its stack. A mod's .fxs gets these checks first. No game headers: host-testable.
#pragma once

#include <stddef.h>

#include <string>
#include <vector>

// FX_LINE_LENGTH (fxUtils.h) less room for fgets' newline and terminator
#define PORT_FXS_MAX_LINE 250
// fxPrim.h's FX_MAX_PRIMS
#define PORT_FXS_MAX_PRIMS 8
// the versions taken: the game reads 100 to 109 (effects.fxp is 109); later EffectLoader files keep its layout
#define PORT_FXS_MIN_VERSION 100
#define PORT_FXS_MAX_VERSION 115

// A standalone effect ("FX_SYSTEM_DATA:", its version, then one system as in effects.fxp). True if the game's
// loader can read it; *version and *name are the file's. *reason says why not, otherwise.
bool PortFxsCheck(const char *text, size_t length, int *version, std::string *name, std::string *reason);

// The EffectLoader files: every .png and .fxs under the game's models/effects/ (gameEffects, "" for none) and
// under a models/effects/ folder anywhere in an enabled pack of modloaderRoot ("" for none; enabled(packName) says
// which), a pack's nested modloader/ copy included. Game first, then the packs in name order (no case), each
// folder's files in name order. At most maxFiles of each kind.
void PortFxFindFiles(const std::string &gameEffects, const std::string &modloaderRoot, int (*enabled)(const char *),
                     size_t maxFiles, std::vector<std::string> &pngs, std::vector<std::string> &fxs);

// A texture file's name for the effects (a .png's stem, 1 to 31 characters, the game's FxName32_t); false otherwise.
bool PortFxTextureName(const std::string &fileName, std::string *stem);
