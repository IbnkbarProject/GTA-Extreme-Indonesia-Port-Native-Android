// v1.1.0 (56) P10: the cacmods adapter's decisions (asi_adapters.h kCacmodsFeatures), apart from the engine: C++98,
// host-tested (tests/cpp/test_asi_adapters.cpp). cacmods_native.cpp feeds it the frame and does what it says through
// adapter_services.h.
//
// Settings come from launcher.conf (main.c: GTASA_PORT_CACMODS*), per installation, all OFF by default: a broken value
// is the default, never a guess. In game, the CHEAT MENU's Cacmods tab sends commands (PortAdapterCommand).
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace cacmods {

enum
{
    WEATHER_COUNT = 23,  // weather.h eWeatherType 0..22 (EXTRASUNNY_LA .. EXTRACOLOURS_2), WEATHER_LAST = 23
    HISTORY = 4,         // damage lines shown at once
    DAMAGE_MS_MIN = 500,
    DAMAGE_MS_MAX = 10000,
    DAMAGE_MS_DEFAULT = 3000,
    CLOCK_HOLD_MS = 1000  // a locked clock is put back once a second (never a write a frame)
};

struct Config
{
    bool enabled;
    int weather;     // -1: the game's own
    int hour;        // -1: the game's own
    int minute;      // 0..59
    bool lockTime;   // keep the hour (else set once)
    bool thermal;
    bool damage;
    int damageMs;
    bool liveFps;
};

inline int Int(const char *text, int lo, int hi, int fallback)
{
    if (!text || !*text)
        return fallback;
    char *end = NULL;
    long v = strtol(text, &end, 10);
    if (!end || *end != '\0' || v < lo || v > hi)
        return fallback;
    return (int)v;
}

inline bool Flag(const char *text)
{
    return text && !strcmp(text, "1");
}

// the launcher.conf values (NULL: not set)
inline Config Parse(const char *enabled, const char *weather, const char *hour, const char *minute, const char *lock,
                    const char *thermal, const char *damage, const char *damageMs, const char *liveFps)
{
    Config c;
    c.enabled = Flag(enabled);
    c.weather = Int(weather, -1, WEATHER_COUNT - 1, -1);
    c.hour = Int(hour, -1, 23, -1);
    c.minute = Int(minute, 0, 59, 0);
    c.lockTime = Flag(lock) && c.hour >= 0;
    c.thermal = Flag(thermal);
    c.damage = Flag(damage);
    c.damageMs = Int(damageMs, DAMAGE_MS_MIN, DAMAGE_MS_MAX, DAMAGE_MS_DEFAULT);
    c.liveFps = Flag(liveFps);
    return c;
}

// what the frame needs done
struct Actions
{
    int forceWeather;   // -1: nothing; else CWeather::ForceWeatherNow(type)
    bool releaseWeather;  // CWeather::ReleaseWeather()
    int setHour;        // -1: nothing; else CClock::SetGameClock(setHour, setMinute, today)
    int setMinute;
    int infrared;       // -1: leave; 0 / 1: set CPostEffects::m_bInfraredVision
};

// in-game commands (the CHEAT MENU's Cacmods tab: GtaMenu.ADAPTER items, the same numbers)
enum Command
{
    CMD_WEATHER_NEXT = 1,
    CMD_WEATHER_RELEASE = 2,
    CMD_HOUR_NEXT = 3,
    CMD_LOCK_TOGGLE = 4,
    CMD_THERMAL_TOGGLE = 5,
    CMD_DAMAGE_TOGGLE = 6,
    CMD_FPS_TOGGLE = 7
};

struct Hit
{
    float amount;
    float health;  // the victim's after the hit
    bool killed;
    unsigned until;  // game ms it shows until
};

class Adapter
{
public:
    Adapter() : applied_(false), weatherDirty_(false), clockDirty_(false), thermalOn_(false), nextClock_(0), hits_(0)
    {
        memset(&config_, 0, sizeof(config_));
        config_.weather = -1;
        config_.hour = -1;
        config_.damageMs = DAMAGE_MS_DEFAULT;
        memset(hit_, 0, sizeof(hit_));
    }

    void Configure(const Config &c)
    {
        config_ = c;
        applied_ = false;
    }

    const Config &config() const { return config_; }
    bool Enabled(bool safeMode) const { return config_.enabled && !safeMode; }

    // one frame in play (not a menu, a load or a pause): currentWeather = CWeather::ForcedWeatherType, currentHour /
    // currentMinute the clock's, infraredNow = CPostEffects::m_bInfraredVision
    Actions Frame(unsigned nowMs, int currentForced, int currentHour, int currentMinute, bool infraredNow)
    {
        Actions a;
        a.forceWeather = -1;
        a.releaseWeather = false;
        a.setHour = -1;
        a.setMinute = 0;
        a.infrared = -1;
        if (!applied_)
        {
            applied_ = true;
            weatherDirty_ = config_.weather >= 0;
            clockDirty_ = config_.hour >= 0;
        }
        // the weather: once, and again if a script or a load released it while ours is chosen
        if (config_.weather >= 0 && (weatherDirty_ || currentForced != config_.weather))
            a.forceWeather = config_.weather;
        else if (weatherDirty_ && config_.weather < 0)
            a.releaseWeather = true;
        weatherDirty_ = false;
        // the clock: once; locked, put back at most once a second when it moved
        if (config_.hour >= 0)
        {
            bool moved = currentHour != config_.hour || currentMinute != config_.minute;
            if (clockDirty_ || (config_.lockTime && moved && nowMs >= nextClock_))
            {
                a.setHour = config_.hour;
                a.setMinute = config_.minute;
                nextClock_ = nowMs + CLOCK_HOLD_MS;
            }
        }
        clockDirty_ = false;
        // thermal: ours on; off again only if we turned it on (a script's night/infrared goggles are left alone)
        if (config_.thermal && !infraredNow)
        {
            a.infrared = 1;
            thermalOn_ = true;
        }
        else if (!config_.thermal && thermalOn_)
        {
            if (infraredNow)
                a.infrared = 0;
            thermalOn_ = false;
        }
        return a;
    }

    // the adapter turned off mid-session: what it set is undone (weather released, thermal off if ours)
    Actions Stop(bool infraredNow)
    {
        Actions a;
        a.forceWeather = -1;
        a.releaseWeather = config_.weather >= 0;
        a.setHour = -1;
        a.setMinute = 0;
        a.infrared = thermalOn_ && infraredNow ? 0 : -1;
        thermalOn_ = false;
        return a;
    }

    void Command(int command, int currentHour)
    {
        switch (command)
        {
        case CMD_WEATHER_NEXT:
            config_.weather = (config_.weather + 1) % WEATHER_COUNT;
            weatherDirty_ = true;
            break;
        case CMD_WEATHER_RELEASE:
            if (config_.weather >= 0)
                weatherDirty_ = true;
            config_.weather = -1;
            break;
        case CMD_HOUR_NEXT:
            config_.hour = ((config_.hour >= 0 ? config_.hour : (currentHour >= 0 && currentHour < 24 ? currentHour : 0))
                            + 1) % 24;
            config_.minute = 0;
            clockDirty_ = true;
            break;
        case CMD_LOCK_TOGGLE:
            config_.lockTime = !config_.lockTime && config_.hour >= 0;
            break;
        case CMD_THERMAL_TOGGLE:
            config_.thermal = !config_.thermal;
            break;
        case CMD_DAMAGE_TOGGLE:
            config_.damage = !config_.damage;
            if (!config_.damage)
                hits_ = 0;
            break;
        case CMD_FPS_TOGGLE:
            config_.liveFps = !config_.liveFps;
            break;
        default:
            break;  // an unknown number: nothing
        }
    }

    // the player hurt something (Events.cpp): kept for damageMs, the newest first, at most HISTORY
    void Damage(float amount, float health, bool killed, unsigned nowMs)
    {
        if (!config_.damage || !(amount > 0.0f) || amount > 100000.0f)
            return;
        for (int i = HISTORY - 1; i > 0; i--)
            hit_[i] = hit_[i - 1];
        hit_[0].amount = amount;
        hit_[0].health = health > 0.0f ? health : 0.0f;
        hit_[0].killed = killed;
        hit_[0].until = nowMs + (unsigned)config_.damageMs;
        if (hits_ < HISTORY)
            hits_++;
    }

    // the damage lines showing now; text into out (cap bytes each), count returned
    int DamageLines(unsigned nowMs, char out[][48], int cap) const
    {
        int n = 0;
        for (int i = 0; i < hits_ && n < cap; i++)
        {
            if (nowMs >= hit_[i].until)
                continue;
            if (hit_[i].killed)
                snprintf(out[n], 48, "DMG %.1f  Health: 0 (mati)", hit_[i].amount);
            else
                snprintf(out[n], 48, "DMG %.1f  Health: %d", hit_[i].amount, (int)(hit_[i].health + 0.5f));
            n++;
        }
        return n;
    }

    static void FpsLine(float fps, char *out, int cap)
    {
        snprintf(out, cap, "Live FPS: (%.1f)", fps >= 0.0f && fps < 1000.0f ? fps : 0.0f);
    }

private:
    Config config_;
    bool applied_, weatherDirty_, clockDirty_, thermalOn_;
    unsigned nextClock_;
    Hit hit_[HISTORY];
    int hits_;
};

}  // namespace cacmods
