// Phase 7G: the launcher's scaled resolution ($GTASA_PORT_VIDEOMODE, "WxH"), if it is a size this display can take:
// even, at least 320 x 320 and, side for side, at most the desktop's. 20:9 phones list only their native mode, and
// KENTANG's 960x432 is under PC's 480 lines, so before this every scale chip fell back to the full 2400x1080.
// Standard C++ only: host-tested.
#pragma once

#include <stdlib.h>

inline bool PortParseRequestedMode(const char *text, int desktopW, int desktopH, int *width, int *height)
{
    // the long side against the long side: SDL can report the desktop in portrait before the rotation settles
    if (desktopW < desktopH) {
        int t = desktopW;
        desktopW = desktopH;
        desktopH = t;
    }
    if (!text || !*text)
        return false;
    char *end = NULL;
    long w = strtol(text, &end, 10);
    if (end == text || (*end != 'x' && *end != 'X'))
        return false;
    const char *h0 = end + 1;
    long h = strtol(h0, &end, 10);
    if (end == h0 || *end != '\0')
        return false;
    long longSide = w >= h ? w : h, shortSide = w >= h ? h : w;
    if (w < 320 || h < 320 || longSide > desktopW || shortSide > desktopH || (w & 1) || (h & 1))
        return false;
    *width = (int)w;
    *height = (int)h;
    return true;
}
