#pragma once

// A lease lasts one gameplay frame. Never restore over a change by another system.
class AsiClock {
    bool active, owned;
    float requested;
public:
    AsiClock() : active(false), owned(false), requested(1.0f) {}
    float Begin(float current, bool play) {
        if (owned && current == requested) current = 1.0f;
        owned = false;
        active = play && current == 1.0f;
        requested = 1.0f;
        return current;
    }
    bool Request(float scale) {
        if (!active || !(scale >= 0.1f && scale <= 1.0f)) return false;
        if (scale < requested) requested = scale;
        return true;
    }
    float End(float current) {
        owned = active && current == 1.0f && requested < 1.0f;
        active = false;
        return owned ? requested : current;
    }
};
