// v1.0.2 (v49): the port's own memory watch, for phones where Android kills the game without a word. On a TECNO KL4
// (Android 14 Go, MemTotal 3794 MB) four v1.0.2 (48) sessions ended with no "*** CRASH" line at RSS 931 MB
// (port_tecno_kl4_v48_latest_10.log): lmkd's kill. Android 14 no longer sends a foreground app
// onTrimMemory(TRIM_MEMORY_RUNNING_LOW / CRITICAL), and the one trim that came (level 20) freed nothing: its target was
// three quarters of the cap (240 of 320 MB), above the 180 MB in use. So the game reads /proc/meminfo's MemAvailable
// itself and trims against what is in use, not against the cap.
//
// Plain C++98, no game headers: tested on the host.
#pragma once

#define PORT_MEM_MB (1024u * 1024u)

// the levels, Android's onTrimMemory numbers: 10 TRIM_MEMORY_RUNNING_LOW, 15 TRIM_MEMORY_RUNNING_CRITICAL
#define PORT_MEM_NONE 0
#define PORT_MEM_LOW 10
#define PORT_MEM_CRITICAL 15

// the smallest streaming budget pressure may lower the cap to, and the least a trim keeps in use
#define PORT_MEM_CAP_FLOOR (128u * PORT_MEM_MB)
#define PORT_MEM_TRIM_FLOOR (48u * PORT_MEM_MB)

// how often the watch acts again on the same level: a low level every 15 s, a critical one every 5 s
#define PORT_MEM_LOW_REPEAT_MS 15000u
#define PORT_MEM_CRITICAL_REPEAT_MS 5000u

// MemAvailable under which the device is low or critical, in MB: Android Go keeps more room (lmkd kills sooner there)
inline unsigned PortMemLowMb(unsigned totalMb, bool lowRam)
{
    unsigned share = totalMb / 100u * 7u;  // 7 % of the RAM
    unsigned least = lowRam ? 320u : 256u;
    return share > least ? share : least;
}

inline unsigned PortMemCriticalMb(unsigned totalMb, bool lowRam)
{
    unsigned share = totalMb / 100u * 4u;  // 4 % of the RAM
    unsigned least = lowRam ? 200u : 160u;
    return share > least ? share : least;
}

// The pressure for MemAvailable (availMb; negative: /proc/meminfo could not be read) of MemTotal (totalMb, 0: unknown)
inline int PortMemPressureFor(long availMb, unsigned totalMb, bool lowRam)
{
    if (availMb < 0 || totalMb == 0)
        return PORT_MEM_NONE;
    if ((unsigned long)availMb < PortMemCriticalMb(totalMb, lowRam))
        return PORT_MEM_CRITICAL;
    if ((unsigned long)availMb < PortMemLowMb(totalMb, lowRam))
        return PORT_MEM_LOW;
    return PORT_MEM_NONE;
}

// What a trim at this level evicts down to (bytes in use), from what is in use now (used) and the cap: a low level
// keeps three quarters of what is in use, a critical one half, never more than the old targets (three quarters, half
// of the cap) and never under PORT_MEM_TRIM_FLOOR. 0 for the levels that only drop unused models (5, 20)
inline unsigned PortMemTrimTarget(int level, unsigned used, unsigned cap)
{
    unsigned target, most;
    if (level == PORT_MEM_CRITICAL)
    {
        target = used / 2u;
        most = cap / 2u;
    }
    else if (level == PORT_MEM_LOW)
    {
        target = used / 4u * 3u;
        most = cap / 4u * 3u;
    }
    else
        return 0;
    if (target > most)
        target = most;
    if (target < PORT_MEM_TRIM_FLOOR)
        target = PORT_MEM_TRIM_FLOOR;
    return target;
}

// The streaming cap after a trim: a critical level takes an eighth off it, down to PORT_MEM_CAP_FLOOR; never raised,
// and a cap already under the floor (the player's own small budget) stays as it is
inline unsigned PortMemCapAfter(int level, unsigned cap)
{
    if (level != PORT_MEM_CRITICAL || cap <= PORT_MEM_CAP_FLOOR)
        return cap;
    unsigned lowered = cap - cap / 8u;
    return lowered < PORT_MEM_CAP_FLOOR ? PORT_MEM_CAP_FLOOR : lowered;
}

// The watch's memory between checks
struct PortMemWatch
{
    int lastLevel;
    unsigned lastActMs;
    bool acted;
};

inline void PortMemWatchInit(PortMemWatch &watch)
{
    watch.lastLevel = PORT_MEM_NONE;
    watch.lastActMs = 0;
    watch.acted = false;
}

// The level to act on now (PORT_MEM_NONE: nothing): a level above the last one at once, the same level again only
// after its repeat time. nowMs is a millisecond clock that may wrap
inline int PortMemWatchStep(PortMemWatch &watch, int level, unsigned nowMs)
{
    int last = watch.lastLevel;
    watch.lastLevel = level;
    if (level == PORT_MEM_NONE)
        return PORT_MEM_NONE;
    unsigned repeat = level == PORT_MEM_CRITICAL ? PORT_MEM_CRITICAL_REPEAT_MS : PORT_MEM_LOW_REPEAT_MS;
    if (!watch.acted || level > last || nowMs - watch.lastActMs >= repeat)
    {
        watch.acted = true;
        watch.lastActMs = nowMs;
        return level;
    }
    return PORT_MEM_NONE;
}

// "MemTotal:" and "MemAvailable:" from /proc/meminfo's text, in MB; -1 for a key that is not there
inline long PortMemInfoField(const char *text, const char *key)
{
    if (!text || !key)
        return -1;
    unsigned keyLength = 0;
    while (key[keyLength])
        keyLength++;
    const char *line = text;
    while (*line)
    {
        unsigned i = 0;
        while (i < keyLength && line[i] == key[i])
            i++;
        if (i == keyLength)
        {
            const char *p = line + keyLength;
            while (*p == ' ' || *p == '\t')
                p++;
            unsigned long kb = 0;
            bool any = false;
            while (*p >= '0' && *p <= '9')
            {
                kb = kb * 10u + (unsigned long)(*p - '0');
                p++;
                any = true;
            }
            return any ? (long)(kb / 1024u) : -1;
        }
        while (*line && *line != '\n')
            line++;
        if (*line == '\n')
            line++;
    }
    return -1;
}
