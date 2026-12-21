// v1.1.0 (56) P09: Layer D (adapter_services.h): the engine side of the native adapters' services.
#include "adapter_services.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Core/Clock.h"
#include "Core/Timer.h"
#include "Renderer/PostEffects.h"
#include "Renderer/weather.h"

extern "C" int PortFrameRate(void);
#ifdef __ANDROID__
extern "C" int PortMoonAdapterText(float x, float y, unsigned argb, float sizePx, const char *text);
extern "C" int PortMoonAdapterRect(float x, float y, float w, float h, unsigned argb);
extern "C" int PortMoonAdapterLine(float x1, float y1, float x2, float y2, float width, unsigned argb);
#else
// the desktop build has no MoonLoader render queue: nothing is drawn
static int PortMoonAdapterText(float, float, unsigned, float, const char *) { return 0; }
static int PortMoonAdapterRect(float, float, float, float, unsigned) { return 0; }
static int PortMoonAdapterLine(float, float, float, float, float, unsigned) { return 0; }
#endif

void PortSvcForceWeather(int type)
{
    if (type >= 0 && type <= 22)
        CWeather::ForceWeatherNow((Int16)type);
}

void PortSvcReleaseWeather() { CWeather::ReleaseWeather(); }

int PortSvcForcedWeather() { return CWeather::ForcedWeatherType; }

void PortSvcClock(int *hour, int *minute)
{
    *hour = CClock::GetGameClockHours();
    *minute = CClock::GetGameClockMinutes();
}

void PortSvcSetClock(int hour, int minute)
{
    if (hour >= 0 && hour < 24 && minute >= 0 && minute < 60)
        CClock::SetGameClock((uint8)hour, (uint8)minute, 0);
}

bool PortSvcInfrared() { return CPostEffects::m_bInfraredVision; }

void PortSvcSetInfrared(bool on) { CPostEffects::m_bInfraredVision = on; }

float PortSvcFps() { return (float)PortFrameRate(); }

unsigned PortSvcGameMs() { return CTimer::m_snTimeInMilliseconds; }

bool PortSvcSafeMode()
{
    const char *safe = getenv("GTASA_PORT_SAFE_MODE");
    return safe && !strcmp(safe, "1");
}

const char *PortSvcEnv(const char *key) { return key ? getenv(key) : NULL; }

void PortSvcLog(const char *adapter, const char *text)
{
    fprintf(stderr, "[adapter] %s: %s\n", adapter ? adapter : "?", text ? text : "");
}

void PortSvcDraw(const d2d::List &list)
{
    for (int i = 0; i < list.count(); i++)
    {
        const d2d::Command &c = list.at(i);
        if (c.kind == d2d::RECT)
            PortMoonAdapterRect(c.x, c.y, c.w, c.h, c.argb);
        else if (c.kind == d2d::LINE)
            PortMoonAdapterLine(c.x, c.y, c.w, c.h, c.width, c.argb);
        else
            PortMoonAdapterText(c.x, c.y, c.argb, c.size, c.text);
    }
}
