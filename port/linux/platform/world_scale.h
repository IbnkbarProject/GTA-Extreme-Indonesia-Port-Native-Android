#pragma once
#include <stdio.h>
namespace world_scale {
struct Config {
    int mode, ceiling, sharp, dynamic, fps, hud;
};
inline Config parse(const char *line) {
    Config c = {};
    char extra;
    if (line && sscanf(line, "%d,%d,%d,%d,%d,%d%c", &c.mode, &c.ceiling, &c.sharp,
                      &c.dynamic, &c.fps, &c.hud, &extra) == 6 &&
        c.mode >= 1 && c.mode <= 3 && c.ceiling >= 40 && c.ceiling <= 100 &&
        c.sharp >= 0 && c.sharp <= 100 && (unsigned)c.dynamic <= 1 && (unsigned)c.hud <= 1 &&
        (c.fps == 30 || c.fps == 45 || c.fps == 60 || c.fps == 90)) return c;
    Config off = {0,100,0,0,30,1};
    return off;
}
// Only contiguous gameplay presents. Ignore long interruptions, tolerate the
// frame limiter and require sustained recovery before attempting higher detail.
struct Control {
    double last, total;
    int count, good, scale;
    void reset(int percent) { scale = percent; total = last = 0; count = good = 0; }
    bool tick(const Config &c, double now) {
        double delta = now - last;
        if (!c.dynamic || !last || delta <= 0 || delta > 0.25) {
            reset(scale); last = now; return false;
        }
        last = now;
        total += delta;
        ++count;
        if (total < 1.5 || count < 10) return false;
        double ratio = total * c.fps / count;
        int before = scale;
        if (ratio > 1.12) {
            scale -= ratio > 1.45 ? 10 : 5;
            if (scale < 40) scale = 40;
            good = 0;
        } else if (ratio < 1.025) {
            if (++good >= 3) {
                scale += 5;
                if (scale > c.ceiling) scale = c.ceiling;
                good = 0;
            }
        } else good = 0;
        count = 0; total = 0;
        return scale != before;
    }
};
inline int scaled(int edge, int input, int output) {
    return (int)(((long long)edge * output + (edge >= 0 ? input / 2 : -input / 2)) / input);
}
}
