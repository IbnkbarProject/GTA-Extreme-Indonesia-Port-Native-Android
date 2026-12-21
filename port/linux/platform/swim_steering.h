#pragma once

// FollowPed mouse yaw already includes swipe displacement. Use a time-based
// steering rate only for the lateral stick, including during an underwater kick.
static inline float PortSwimYaw(float stickX, float swipeX, float timeStep)
{
    if (swipeX != 0.f || timeStep <= 0.f)
        return 0.f;
    float magnitude = (stickX < 0.f ? -stickX : stickX) / 128.f;
    if (magnitude <= 0.18f)
        return 0.f;
    float strength = magnitude >= 1.f ? 1.f : (magnitude - 0.18f) / 0.82f;
    return (stickX < 0.f ? 1.f : -1.f) * strength * 0.045f * (timeStep > 3.f ? 3.f : timeStep);
}
