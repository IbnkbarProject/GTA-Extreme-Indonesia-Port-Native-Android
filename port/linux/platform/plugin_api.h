// v1.1.0 (55) P11: the native plugin API on the game's side (plugin_api.cpp, pc_plugin_api.h). EXPERIMENTAL.
#ifndef GTAIND_PLUGIN_API_H
#define GTAIND_PLUGIN_API_H

#include "pc_plugin_api.h"

#include <string>

// asi_loader.cpp, for a plugin whose plan calls the API: its table (NULL when all 8 are taken) and index
const GtaIndPluginApi *PortPluginApiRegister(const std::string &path, int *index);
// GtaIndPluginInit refused: nothing of that plugin is called again
void PortPluginApiUnregister(int index);
int PortPluginApiCount();

// osw_linux.cpp, once a frame: pause callbacks on a change, frame callbacks and the HUD lines while in play
void PortPluginApiFrame(bool inPlay, bool paused);

#endif
