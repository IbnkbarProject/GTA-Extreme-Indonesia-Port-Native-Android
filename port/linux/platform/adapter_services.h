// v1.1.0 (56) P09: ASI compatibility Layer D, the services a native adapter (asi_adapters.h) may ask the game for
// (adapter_services.cpp). No game pointer leaves it: weather, clock, the infrared filter, the measured frame rate,
// game time, the HUD (through d2d_subset.h, Layer E), Safe Mode, launcher.conf values and port.log. Keyboard state
// for scripts stays win32_virtual.h's (P02, CLEO 0AA2..0AA8); an adapter does not need Win32 at all.
#ifndef GTAIND_ADAPTER_SERVICES_H
#define GTAIND_ADAPTER_SERVICES_H

#include "d2d_subset.h"

void PortSvcForceWeather(int type);   // 0..22 (CWeather::ForceWeatherNow); anything else ignored
void PortSvcReleaseWeather();         // CWeather::ReleaseWeather
int PortSvcForcedWeather();           // CWeather::ForcedWeatherType (-1: none)
void PortSvcClock(int *hour, int *minute);
void PortSvcSetClock(int hour, int minute);  // the day is kept; out of range ignored
bool PortSvcInfrared();
void PortSvcSetInfrared(bool on);
float PortSvcFps();
unsigned PortSvcGameMs();
bool PortSvcSafeMode();
const char *PortSvcEnv(const char *key);  // NULL when unset
void PortSvcLog(const char *adapter, const char *text);
// the list's commands onto the HUD this frame (moonloader.cpp owner 48); refused ones were never in it. Positions
// and sizes of rects / text corners: 0..1 of the screen; text size and line width: pixels
void PortSvcDraw(const d2d::List &list);

// cacmods_native.cpp: once a frame (osw_linux.cpp, after the plugins), the damage hook (Events.cpp) and the CHEAT
// MENU's commands (main.c JNI, any thread: queued for the game thread)
void PortAdapterFrame(bool inPlay, bool paused);
void PortAdapterDamage(float amount, float victimHealth, bool killed);
extern "C" void PortAdapterCommand(int command);
extern "C" int PortAdapterActive();

#endif
