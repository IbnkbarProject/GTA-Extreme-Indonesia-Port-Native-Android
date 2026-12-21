// EOL (65) P08/P09: Native Compatibility Engine for validated ASI configuration profiles.
// Pure C++98, no game headers: host-tested with clang++ and g++ (-std=c++98 -Wall -Wextra -Werror -pedantic).
//
// Consumes the compact wire file written by the launcher (GTASA_PORT_ASI_PROFILES), validates every capability
// and handler against the single-source-of-truth table (asi_capabilities_gen.inc), executes bounded native
// handlers through an abstract Services interface, isolates errors per profile, and records honest runtime
// proof once a real gameplay frame runs. Zero disk I/O, zero directory scans, zero JNI, zero AI per frame.
#ifndef GTAIND_ASI_COMPAT_ENGINE_H
#define GTAIND_ASI_COMPAT_ENGINE_H

#include "asi_capabilities_gen.inc"
#include "asi_clock.h"
#include "asi_visuals.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace asi_compat {

enum {
    MAX_PROFILES = 16,
    MAX_BINDINGS = 32,
    MAX_ID = 64,
    MAX_VALUE = 64
};

enum LifecyclePhase {
    PHASE_UNINITIALIZED = 0,
    PHASE_GAME_START,
    PHASE_GAME_READY,
    PHASE_IN_PLAY,
    PHASE_PAUSED,
    PHASE_SHUTDOWN
};

struct Binding {
    char capabilityId[MAX_ID];
    int handlerId;
    char value[MAX_VALUE];
    int intA;
    int intB;
    int intC;
    int intD;
    bool valid;
    bool active;
};

struct Profile {
    char profileId[MAX_ID];
    char pluginPath[128];
    char origin[32];
    Binding bindings[MAX_BINDINGS];
    int bindingCount;
    bool active;
    bool appliedNoted;
    bool runningNoted;
    bool hudToggleVisible;
    bool weatherHeld;
    bool infraredOwned;
    bool prevWeatherVk;
    bool prevHudVk;
    int errorCount;
};

// Engine services implemented by asi_compat_engine.cpp (or a mock in host unit tests).
struct Services {
    virtual ~Services() {}
    virtual int Fps() = 0;
    virtual bool KeyDown(int vk) = 0;
    virtual bool IsDyomTyping() = 0;
    virtual void ForceWeather(int type) = 0;
    virtual void ReleaseWeather() = 0;
    virtual void SetClock(int hour, int minute) = 0;
    virtual bool Infrared() = 0;
    virtual void SetInfrared(bool on) = 0;
    virtual float TimeScale() = 0;
    virtual void SetTimeScale(float scale) = 0;
    virtual void DrawHudText(float x, float y, unsigned argb, float sizePx, const char *text) = 0;
    virtual void ApplyHudColor(int slot, unsigned rgb) = 0;
    virtual void ApplyHudAlpha(int alpha) = 0;
    virtual void ApplyCameraOffset(int weaponIdx, int dist, int side, int lift) = 0;
    virtual void RestoreVisualDefaults() = 0;
    virtual void NoteStatus(const char *profileId, const char *state, const char *reason) = 0;
    virtual void FlushStatus() = 0;
};

inline bool CopyBounded(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0) return false;
    dst[0] = 0;
    if (!src) return true;
    size_t len = strlen(src);
    if (len >= cap) len = cap - 1;
    memcpy(dst, src, len);
    dst[len] = 0;
    return true;
}

inline int FindHandlerByName(const char *name) {
    if (!name) return -1;
    if (!strcmp(name, "HUD_RADAR_COLOR")) return asi_cap_db::HANDLER_HUD_RADAR_COLOR;
    if (!strcmp(name, "HUD_RADAR_ALPHA")) return asi_cap_db::HANDLER_HUD_RADAR_ALPHA;
    if (!strcmp(name, "CAMERA_SHOULDER_OFFSET")) return asi_cap_db::HANDLER_CAMERA_SHOULDER_OFFSET;
    if (!strcmp(name, "CAMERA_SHOULDER_KEYS")) return asi_cap_db::HANDLER_CAMERA_SHOULDER_KEYS;
    if (!strcmp(name, "HUD_TEXT_OVERLAY")) return asi_cap_db::HANDLER_HUD_TEXT_OVERLAY;
    if (!strcmp(name, "HUD_FPS_DISPLAY")) return asi_cap_db::HANDLER_HUD_FPS_DISPLAY;
    if (!strcmp(name, "INPUT_TRIGGER_SLOWMO")) return asi_cap_db::HANDLER_INPUT_TRIGGER_SLOWMO;
    if (!strcmp(name, "INPUT_TRIGGER_WEATHER")) return asi_cap_db::HANDLER_INPUT_TRIGGER_WEATHER;
    if (!strcmp(name, "INPUT_TRIGGER_CLOCK")) return asi_cap_db::HANDLER_INPUT_TRIGGER_CLOCK;
    if (!strcmp(name, "INPUT_TRIGGER_INFRARED")) return asi_cap_db::HANDLER_INPUT_TRIGGER_INFRARED;
    if (!strcmp(name, "INPUT_TRIGGER_HUD_TOGGLE")) return asi_cap_db::HANDLER_INPUT_TRIGGER_HUD_TOGGLE;
    if (!strcmp(name, "ENV_CLOCK_SET")) return asi_cap_db::HANDLER_ENV_CLOCK_SET;
    if (!strcmp(name, "ENV_CLOCK_LOCK")) return asi_cap_db::HANDLER_ENV_CLOCK_LOCK;
    if (!strcmp(name, "ENV_WEATHER_FORCE")) return asi_cap_db::HANDLER_ENV_WEATHER_FORCE;
    if (!strcmp(name, "GFX_INFRARED_VISION")) return asi_cap_db::HANDLER_GFX_INFRARED_VISION;
    return -1;
}

inline int LookupCapabilityIndex(const char *capId) {
    if (!capId) return -1;
    for (int i = 0; i < asi_cap_db::kEntryCount; i++) {
        if (!strcmp(asi_cap_db::kEntries[i].id, capId)) return i;
    }
    return -1;
}

inline bool ParseIntStrict(const char *s, int &out) {
    if (!s || !*s) return false;
    char *end = NULL;
    long v = strtol(s, &end, 10);
    if (end == s || *end != 0 || v < -2147483647L || v > 2147483647L) return false;
    out = (int)v;
    return true;
}

inline bool ParsePair(const char *s, int &a, int &b) {
    const char *colon = strchr(s, ':');
    if (!colon) return false;
    char left[24];
    size_t n = (size_t)(colon - s);
    if (n == 0 || n >= sizeof(left)) return false;
    memcpy(left, s, n);
    left[n] = 0;
    return ParseIntStrict(left, a) && ParseIntStrict(colon + 1, b);
}

inline bool ParseQuad(const char *s, int &a, int &b, int &c, int &d) {
    char buf[64];
    CopyBounded(buf, sizeof(buf), s);
    char *parts[4] = {0, 0, 0, 0};
    int count = 0;
    char *p = buf;
    while (count < 4) {
        parts[count++] = p;
        char *sep = strchr(p, ':');
        if (!sep) break;
        *sep = 0;
        p = sep + 1;
    }
    if (count != 4 || strchr(parts[3], ':') != NULL) return false;
    return ParseIntStrict(parts[0], a) && ParseIntStrict(parts[1], b)
        && ParseIntStrict(parts[2], c) && ParseIntStrict(parts[3], d);
}

inline void FormatFpsText(const char *pattern, int fps, char *out, size_t cap) {
    if (!out || cap == 0) return;
    out[0] = 0;
    if (!pattern) return;
    char num[16];
    sprintf(num, "%d", fps);
    size_t o = 0;
    for (size_t i = 0; pattern[i] && o + 1 < cap; ) {
        if (!strncmp(pattern + i, "{fps}", 5)) {
            for (size_t k = 0; num[k] && o + 1 < cap; k++) out[o++] = num[k];
            i += 5;
        } else {
            char ch = pattern[i++];
            out[o++] = (ch >= 0x20 && ch <= 0x7E) ? (ch == '_' ? ' ' : ch) : ' ';
        }
    }
    out[o] = 0;
}

inline bool ValidateAndDecodeBinding(Binding &b) {
    b.valid = false;
    int idx = LookupCapabilityIndex(b.capabilityId);
    if (idx < 0) return false;
    const asi_cap_db::Entry &entry = asi_cap_db::kEntries[idx];
    if (!asi_cap_db::IsImplemented(entry.implStatus)) return false;
    if (entry.handlerId != b.handlerId) return false;

    switch (b.handlerId) {
        case asi_cap_db::HANDLER_HUD_RADAR_COLOR:
            if (!ParsePair(b.value, b.intA, b.intB)) return false;
            if (b.intA < 0 || b.intA > 2 || b.intB < 0 || b.intB > 0xFFFFFF) return false;
            b.valid = true;
            return true;
        case asi_cap_db::HANDLER_HUD_RADAR_ALPHA:
            if (!ParseIntStrict(b.value, b.intA) || b.intA < 0 || b.intA > 255) return false;
            b.valid = true;
            return true;
        case asi_cap_db::HANDLER_CAMERA_SHOULDER_OFFSET:
            if (!ParseQuad(b.value, b.intA, b.intB, b.intC, b.intD)) return false;
            if (b.intA < 0 || b.intA >= asi_visuals::COUNT) return false;
            if (b.intB < 650 || b.intB > 4000 || b.intC < 0 || b.intC > 800 || b.intD < -350 || b.intD > 500)
                return false;
            b.valid = true;
            return true;
        case asi_cap_db::HANDLER_HUD_TEXT_OVERLAY:
            if (!b.value[0]) return false;
            b.valid = true;
            return true;
        case asi_cap_db::HANDLER_HUD_FPS_DISPLAY:
        case asi_cap_db::HANDLER_GFX_INFRARED_VISION:
            if (!ParseIntStrict(b.value, b.intA) || (b.intA != 0 && b.intA != 1)) return false;
            b.valid = true;
            return true;
        case asi_cap_db::HANDLER_INPUT_TRIGGER_SLOWMO:
            if (!ParsePair(b.value, b.intA, b.intB)) return false;
            if (b.intA < 1 || b.intA > 255 || b.intB < 10 || b.intB > 100) return false;
            b.valid = true;
            return true;
        case asi_cap_db::HANDLER_INPUT_TRIGGER_WEATHER:
            if (!ParsePair(b.value, b.intA, b.intB)) return false;
            if (b.intA < 1 || b.intA > 255 || b.intB < 0 || b.intB > 22) return false;
            b.valid = true;
            return true;
        case asi_cap_db::HANDLER_INPUT_TRIGGER_HUD_TOGGLE:
            if (!ParseIntStrict(b.value, b.intA) || b.intA < 1 || b.intA > 255) return false;
            b.valid = true;
            return true;
        case asi_cap_db::HANDLER_ENV_WEATHER_FORCE:
            if (!ParseIntStrict(b.value, b.intA) || b.intA < 0 || b.intA > 22) return false;
            b.valid = true;
            return true;
        case asi_cap_db::HANDLER_ENV_CLOCK_SET:
            if (!ParseIntStrict(b.value, b.intA) || b.intA < 0 || b.intA > 23) return false;
            b.valid = true;
            return true;
        default:
            return false;
    }
}

class Engine {
public:
    Engine() : count_(0), phase_(PHASE_UNINITIALIZED), enabled_(false), paused_(false), dirtyFlush_(false) {
        memset(profiles_, 0, sizeof(profiles_));
    }

    int Count() const { return count_; }
    bool IsEnabled() const { return enabled_ && count_ > 0; }
    LifecyclePhase Phase() const { return phase_; }
    const Profile &Get(int i) const { return profiles_[i]; }

    void Reset() {
        memset(profiles_, 0, sizeof(profiles_));
        count_ = 0;
        phase_ = PHASE_UNINITIALIZED;
        enabled_ = false;
        paused_ = false;
        dirtyFlush_ = false;
        clockLease_ = AsiClock();
    }

    // Loads profiles strictly from a validated text buffer. Enforces Safe Mode and LoadPlugins=0.
    int LoadBuffer(const char *text, bool safeMode, bool loadPlugins) {
        Reset();
        if (safeMode || !loadPlugins || !text || !*text) {
            return 0;
        }
        const char *p = text;
        int cur = -1;
        while (*p) {
            const char *eol = strchr(p, '\n');
            size_t len = eol ? (size_t)(eol - p) : strlen(p);
            char line[320];
            if (len >= sizeof(line)) len = sizeof(line) - 1;
            memcpy(line, p, len);
            line[len] = 0;
            while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == ' ' || line[len - 1] == '\t'))
                line[--len] = 0;
            p = eol ? eol + 1 : p + strlen(p);

            if (!line[0] || line[0] == '#') continue;
            if (!strncmp(line, "profile ", 8)) {
                if (count_ >= MAX_PROFILES) {
                    cur = -1;
                    continue;
                }
                cur = count_++;
                memset(&profiles_[cur], 0, sizeof(Profile));
                CopyBounded(profiles_[cur].profileId, MAX_ID, line + 8);
                profiles_[cur].hudToggleVisible = true;
            } else if (cur >= 0 && !strncmp(line, "plugin ", 7)) {
                CopyBounded(profiles_[cur].pluginPath, sizeof(profiles_[cur].pluginPath), line + 7);
            } else if (cur >= 0 && !strncmp(line, "origin ", 7)) {
                CopyBounded(profiles_[cur].origin, sizeof(profiles_[cur].origin), line + 7);
            } else if (cur >= 0 && !strncmp(line, "bind ", 5)) {
                Profile &prof = profiles_[cur];
                if (prof.bindingCount >= MAX_BINDINGS) continue;
                char cap[MAX_ID], handler[MAX_ID], val[MAX_VALUE];
                cap[0] = handler[0] = val[0] = 0;
                if (sscanf(line + 5, "%63s %63s %63s", cap, handler, val) == 3) {
                    int hid = FindHandlerByName(handler);
                    if (hid < 0) continue;
                    Binding &b = prof.bindings[prof.bindingCount];
                    memset(&b, 0, sizeof(Binding));
                    CopyBounded(b.capabilityId, MAX_ID, cap);
                    b.handlerId = hid;
                    CopyBounded(b.value, MAX_VALUE, val);
                    if (ValidateAndDecodeBinding(b)) {
                        prof.bindingCount++;
                    }
                }
            } else if (cur >= 0 && !strcmp(line, "end")) {
                if (profiles_[cur].bindingCount > 0 && profiles_[cur].profileId[0]) {
                    profiles_[cur].active = true;
                } else {
                    count_--;
                }
                cur = -1;
            }
        }
        // Discard any unclosed trailing profile
        if (cur >= 0) count_--;
        enabled_ = count_ > 0;
        phase_ = enabled_ ? PHASE_GAME_START : PHASE_UNINITIALIZED;
        return count_;
    }

    // Applies one-shot startup bindings (HUD colors/alpha, camera offsets, clock, weather, infrared).
    void Activate(Services &svc) {
        if (!IsEnabled()) return;
        bool touchedVisuals = false;
        for (int i = 0; i < count_; i++) {
            Profile &prof = profiles_[i];
            if (!prof.active) continue;
            int appliedBindings = 0;
            for (int k = 0; k < prof.bindingCount; k++) {
                Binding &b = prof.bindings[k];
                if (!b.valid) continue;
                switch (b.handlerId) {
                    case asi_cap_db::HANDLER_HUD_RADAR_COLOR:
                        svc.ApplyHudColor(b.intA, (unsigned)b.intB);
                        b.active = true;
                        touchedVisuals = true;
                        appliedBindings++;
                        break;
                    case asi_cap_db::HANDLER_HUD_RADAR_ALPHA:
                        svc.ApplyHudAlpha(b.intA);
                        b.active = true;
                        touchedVisuals = true;
                        appliedBindings++;
                        break;
                    case asi_cap_db::HANDLER_CAMERA_SHOULDER_OFFSET:
                        svc.ApplyCameraOffset(b.intA, b.intB, b.intC, b.intD);
                        b.active = true;
                        touchedVisuals = true;
                        appliedBindings++;
                        break;
                    case asi_cap_db::HANDLER_ENV_WEATHER_FORCE:
                        svc.ForceWeather(b.intA);
                        prof.weatherHeld = true;
                        b.active = true;
                        appliedBindings++;
                        break;
                    case asi_cap_db::HANDLER_ENV_CLOCK_SET:
                        svc.SetClock(b.intA, 0);
                        b.active = true;
                        appliedBindings++;
                        break;
                    case asi_cap_db::HANDLER_GFX_INFRARED_VISION:
                        if (b.intA == 1 && !svc.Infrared()) {
                            svc.SetInfrared(true);
                            prof.infraredOwned = true;
                        }
                        b.active = true;
                        appliedBindings++;
                        break;
                    default:
                        // Frame-level handlers (HUD text/FPS, input triggers) activate on OnFrame.
                        b.active = true;
                        appliedBindings++;
                        break;
                }
            }
            if (appliedBindings > 0 && !prof.appliedNoted) {
                svc.NoteStatus(prof.profileId, "applied", "native_bindings_initialized");
                prof.appliedNoted = true;
                dirtyFlush_ = true;
            }
        }
        (void)touchedVisuals;
        phase_ = PHASE_GAME_READY;
        if (dirtyFlush_) {
            svc.FlushStatus();
            dirtyFlush_ = false;
        }
    }

    // Called once per frame; returns immediately when disabled (zero overhead path).
    void OnFrame(bool inPlay, bool paused, Services &svc) {
        if (!IsEnabled()) return;
        if (paused != paused_) {
            paused_ = paused;
            phase_ = paused ? PHASE_PAUSED : (inPlay ? PHASE_IN_PLAY : PHASE_GAME_READY);
        }
        float curScale = svc.TimeScale();
        float restored = clockLease_.Begin(curScale, inPlay && !paused);
        if (restored != curScale) {
            svc.SetTimeScale(restored);
            curScale = restored;
        }
        if (!inPlay || paused) return;

        phase_ = PHASE_IN_PLAY;
        const bool typing = svc.IsDyomTyping();
        const int fps = svc.Fps();

        for (int i = 0; i < count_; i++) {
            Profile &prof = profiles_[i];
            if (!prof.active) continue;
            bool executedAny = false;
            float rowY = 0.04f + (float)i * 0.032f;

            for (int k = 0; k < prof.bindingCount; k++) {
                Binding &b = prof.bindings[k];
                if (!b.valid || !b.active) continue;

                switch (b.handlerId) {
                    case asi_cap_db::HANDLER_HUD_TEXT_OVERLAY:
                        if (prof.hudToggleVisible) {
                            char text[64];
                            FormatFpsText(b.value, fps, text, sizeof(text));
                            svc.DrawHudText(0.02f, rowY, 0xFFE8A234u, 18.0f, text);
                            rowY += 0.028f;
                        }
                        executedAny = true;
                        break;
                    case asi_cap_db::HANDLER_HUD_FPS_DISPLAY:
                        if (b.intA == 1 && prof.hudToggleVisible) {
                            char fpsLine[32];
                            sprintf(fpsLine, "FPS: %d", fps);
                            svc.DrawHudText(0.02f, rowY, 0xFF5FCB7Au, 18.0f, fpsLine);
                            rowY += 0.028f;
                        }
                        executedAny = true;
                        break;
                    case asi_cap_db::HANDLER_INPUT_TRIGGER_SLOWMO:
                        if (!typing && svc.KeyDown(b.intA)) {
                            clockLease_.Request((float)b.intB / 100.0f);
                        }
                        executedAny = true;
                        break;
                    case asi_cap_db::HANDLER_INPUT_TRIGGER_WEATHER: {
                        bool down = !typing && svc.KeyDown(b.intA);
                        if (down && !prof.prevWeatherVk) {
                            svc.ForceWeather(b.intB);
                            prof.weatherHeld = true;
                        }
                        prof.prevWeatherVk = down;
                        executedAny = true;
                        break;
                    }
                    case asi_cap_db::HANDLER_INPUT_TRIGGER_HUD_TOGGLE: {
                        bool down = !typing && svc.KeyDown(b.intA);
                        if (down && !prof.prevHudVk) {
                            prof.hudToggleVisible = !prof.hudToggleVisible;
                        }
                        prof.prevHudVk = down;
                        executedAny = true;
                        break;
                    }
                    default:
                        executedAny = true;
                        break;
                }
            }
            if (executedAny && !prof.runningNoted) {
                svc.NoteStatus(prof.profileId, "running", "frame_verified");
                prof.runningNoted = true;
                dirtyFlush_ = true;
            }
        }

        float scaled = clockLease_.End(curScale);
        if (scaled != curScale) {
            svc.SetTimeScale(scaled);
        }
        if (dirtyFlush_) {
            svc.FlushStatus();
            dirtyFlush_ = false;
        }
    }

    // Safely deactivates a single profile and rolls back owned effects without affecting others.
    void DeactivateProfile(int idx, Services &svc) {
        if (idx < 0 || idx >= count_) return;
        Profile &prof = profiles_[idx];
        if (!prof.active) return;
        if (prof.weatherHeld) {
            svc.ReleaseWeather();
            prof.weatherHeld = false;
        }
        if (prof.infraredOwned) {
            svc.SetInfrared(false);
            prof.infraredOwned = false;
        }
        prof.active = false;
        for (int k = 0; k < prof.bindingCount; k++) {
            prof.bindings[k].active = false;
        }
    }

    void Shutdown(Services &svc) {
        bool hadAny = IsEnabled();
        for (int i = 0; i < count_; i++) {
            DeactivateProfile(i, svc);
        }
        float cur = svc.TimeScale();
        float restored = clockLease_.Begin(cur, false);
        if (restored != cur) {
            svc.SetTimeScale(restored);
        }
        if (hadAny) {
            svc.RestoreVisualDefaults();
        }
        enabled_ = false;
        phase_ = PHASE_SHUTDOWN;
    }

private:
    Profile profiles_[MAX_PROFILES];
    int count_;
    LifecyclePhase phase_;
    bool enabled_;
    bool paused_;
    bool dirtyFlush_;
    AsiClock clockLease_;
};

} // namespace asi_compat

#endif // GTAIND_ASI_COMPAT_ENGINE_H
