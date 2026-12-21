#ifndef GTAIND_HEALTH_BAR_H
#define GTAIND_HEALTH_BAR_H

namespace health_bar {
// All edges are framebuffer pixel boundaries. The HUD has already applied its own scaling.
struct Layout {
    int left, top, right, bottom, stroke, split;
};

inline Layout Make(float rightEdge, int y, int width, float scaledHeight, float percent)
{
    const int right = int(rightEdge + 0.5f);
    const int height = scaledHeight >= 3.0f ? int(scaledHeight + 0.5f) : 3;
    if (width < 3)
        width = 3;
    int stroke = (height + 3) / 6;
    if (stroke > (width - 1) / 2)
        stroke = (width - 1) / 2;
    const int inner = width - 2 * stroke;
    int fill = 0;
    if (percent >= 100.0f)
        fill = inner;
    else if (percent > 0.0f) {
        fill = int(inner * (percent * 0.01f) + 0.5f);
        if (fill < 1)
            fill = 1;
    }
    Layout b = {right - width, y, right, y + height, stroke, right - width + stroke + fill};
    return b;
}
}
#endif
