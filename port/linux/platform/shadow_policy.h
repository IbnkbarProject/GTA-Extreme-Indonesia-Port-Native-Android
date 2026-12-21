#ifndef GTAIND_SHADOW_POLICY_H
#define GTAIND_SHADOW_POLICY_H

#include <math.h>

namespace shadow_policy {
inline bool Cameras(int quality) { return quality == 2; }

// In LOW the static pass is skipped. Keep the vehicle's ground projection when it stops.
inline bool DynamicCar(int quality, bool moving, bool player)
{
    return quality == 1 || (Cameras(quality) && (moving || player));
}

struct Contact {
    float dx, dy, frontX, frontY, sideX, sideY;
};

// Use the soft centre of shad_ped, aligned with the ground component of the light.
// Keep the feet inside the opaque core, including at the horizon and directly overhead.
inline Contact PedContact(float sunX, float sunY)
{
    float h = sqrtf(sunX * sunX + sunY * sunY);
    float x = 0.0f, y = 1.0f;
    if (h > 0.001f) {
        x = -sunX / h;
        y = -sunY / h;
    }
    if (!(h >= 0.0f)) h = 0.0f;
    if (h > 1.0f) h = 1.0f;
    const float offset = 0.10f + 0.16f * h;
    const float halfLength = 0.48f + 0.20f * h;
    Contact c = {x * offset, y * offset, x * halfLength, y * halfLength, y * 0.42f, -x * 0.42f};
    return c;
}
}
#endif
