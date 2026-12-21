#ifndef GTAIND_DISPLAY_TUNING_H
#define GTAIND_DISPLAY_TUNING_H

#include <stdlib.h>

namespace display_tuning {
// The launcher writes integral percentages. Invalid manual edits use the defaults.
inline int Percent(const char *s, int low, int high)
{
    if (!s || !*s)
        return 100;
    int n = 0;
    for (; *s; ++s) {
        if (*s < '0' || *s > '9')
            return 100;
        n = n * 10 + (*s - '0');
        if (n > high)
            return 100;
    }
    return n >= low ? n : 100;
}

inline int &LiveWidth() { static int value = -1; return value; }
inline int &LiveFill() { static int value = -1; return value; }
inline int WorldWidth()
{
    const int live = __atomic_load_n(&LiveWidth(), __ATOMIC_RELAXED);
    if (live >= 80 && live <= 135) return live;
    static const int width = Percent(getenv("GTASA_PORT_WORLD_WIDTH"), 80, 135);
    return width;
}

inline float ProjectionAspect(float base, int width)
{
    // Hor+ uses this same ratio. A narrower horizontal frustum makes the world wider
    // at a fixed vertical FOV. The raster, HUD, touch coordinates and ini stay intact.
    return width == 100 ? base : base * (100.0f / width);
}

inline int CarFill()
{
#if defined(__ANDROID__)
    const int live = __atomic_load_n(&LiveFill(), __ATOMIC_RELAXED);
    if (live >= 0 && live <= 100) return live;
    static const int fill = Percent(getenv("GTASA_PORT_CAR_FILL"), 0, 100);
    return fill;
#else
    return 0;
#endif
}

inline float Ambient(int percent) { return 0.75f * (percent / 100.0f); }
inline float Diffuse(int percent) { return 0.25f * (percent / 100.0f); }
}
#endif
