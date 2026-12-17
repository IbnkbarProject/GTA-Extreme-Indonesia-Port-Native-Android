// The game's side of the PC 1.0 bridge (pc_compat_game.cpp): registers the
// verified globals, fields and functions with pc_compat_bridge.cpp, and gives
// cleo.cpp the script-facing addresses.
#pragma once

#include "pc_compat_bridge.h"

class CRunningScript;

void PortPcBridgeInitialise();
void PortPcBridgeReset();  // a new game: every allocation and mapping

// 0A96 / 0A97 / 0A98: a handle's pool-slot address, 0 for a bad handle
uint32_t PortPcBridgePedAddress(int handle);
uint32_t PortPcBridgeVehicleAddress(int handle);
uint32_t PortPcBridgeObjectAddress(int handle);
// 0A9F
uint32_t PortPcBridgeScriptAddress(CRunningScript *script);
// 0AC6: a place in the script's code
uint32_t PortPcBridgeCodeAddress(CRunningScript *script, unsigned char *at);
// 0AC7: a variable (ScriptSpace, the mission's locals or the script's own)
uint32_t PortPcBridgeVariableAddress(CRunningScript *script, void *variable);
// 0ADE and CText::Get: the text as a script's pointer
uint32_t PortPcBridgeTextAddress(char *text);
