// pad_filter.h: phone parts that SDL lists as joysticks and that must never be a pad (Phase 7D).
//
// Android reports the fingerprint reader of many phones as an input device with joystick-like keys: Goodix's
// "uinput-goodix" (0666:0888) even gets an SDL game-controller mapping, so it took pad slot 1 next to the touch
// overlay's virtual pad. The same goes for FPC readers, touch panels, sensor hubs and the PMIC's power key.
// GamepadMonitor.java keeps the same list for the touch controls' auto-hide.
#pragma once

#include <ctype.h>
#include <string.h>

namespace padfilter {

// true if needle occurs in haystack, ASCII case ignored
inline bool ContainsNoCase(const char *haystack, const char *needle)
{
    size_t n = strlen(needle);
    for (const char *h = haystack; *h; h++) {
        size_t i = 0;
        while (i < n && h[i] && tolower((unsigned char)h[i]) == tolower((unsigned char)needle[i]))
            i++;
        if (i == n)
            return true;
    }
    return false;
}

// true if the word occurs in name as a whole token (letters and digits around it end it)
inline bool HasTokenNoCase(const char *name, const char *word)
{
    size_t n = strlen(word);
    for (const char *h = name; *h; h++) {
        if (h != name && isalnum((unsigned char)h[-1]))
            continue;
        size_t i = 0;
        while (i < n && h[i] && tolower((unsigned char)h[i]) == tolower((unsigned char)word[i]))
            i++;
        if (i == n && !isalnum((unsigned char)h[n]))
            return true;
    }
    return false;
}

// a joystick name that is one of the phone's own parts, or the vendor:product of one; never a controller
inline bool IsPhonePart(const char *name, unsigned vendor, unsigned product)
{
    if (vendor == 0x0666 && product == 0x0888)  // uinput-goodix
        return true;
    if (!name)
        return false;
    static const char *const parts[] = {"goodix", "fingerprint", "fpc", "uinput", "touchscreen", "touch_dev",
                                        "sensor", "gpio-keys", "gpio_keys", "pwrkey", "qpnp"};
    for (const char *part : parts) {
        if (ContainsNoCase(name, part))
            return true;
    }
    static const char *const tokens[] = {"pon"};  // not "hall": Hall-effect sticks are real pads
    for (const char *token : tokens) {
        if (HasTokenNoCase(name, token))
            return true;
    }
    return false;
}

} // namespace padfilter

#include <math.h>
#include <stdint.h>

inline bool PortPadUseMouse(bool frontend, int method, bool physical)
{
    return physical && !frontend && method == 0;
}

inline void PortPadRightStickToMouseDelta(int16_t rx, int16_t ry, float dtSec, float sens,
                                          bool invertX, bool invertY, int *dx, int *dy)
{
    float x = rx / 32768.f, y = ry / 32768.f;
    float radius = sqrtf(x*x + y*y);
    *dx = *dy = 0;
    if (radius <= 0.16f || dtSec <= 0) return;
    float amount = (fminf(radius, 1.f) - .16f) / .84f;
    float scale = 900.f * fminf(dtSec, .05f) * sens * amount * amount / radius;
    *dx = (int)roundf(x * scale * (invertX ? -1 : 1));
    *dy = (int)roundf(y * scale * (invertY ? -1 : 1));
}
