// v1.1.0 (55) P08: the stages a game session reaches, as the launcher's SessionTracker reads them from
// <game>/.gtaind/session.json, and the crash marker the crash handler writes (.gtaind/crash.marker). Pure C++98, no
// game headers: host-tested (tests/cpp/test_session_stage.cpp).
//
// The marker is written from a signal handler, so FormatMarker allocates nothing, calls nothing but its own loops,
// and takes its prefix ("gtaind-crash 1\nsession=<id>\n") prebuilt while the process was healthy.
#ifndef GTAIND_SESSION_STAGE_H
#define GTAIND_SESSION_STAGE_H

#include <stddef.h>
#include <string>

namespace session_stage
{

enum Stage
{
    NONE = -1,
    NATIVE_INIT = 0,  // the engine is starting: logo, movies, the data loading before the menu
    MENU = 1,         // the front end
    IN_GAME = 2,      // a game is loaded and running (its pause menu included)
    BACKGROUND = 3,   // Android paused the activity: a kill now is Android's, not a crash
    EXIT = 4          // the game left its main loop: a normal end
};

inline const char *StageName(int stage)
{
    switch (stage) {
        case NATIVE_INIT: return "native-init";
        case MENU: return "menu";
        case IN_GAME: return "in-game";
        case BACKGROUND: return "background";
        case EXIT: return "exit";
        default: return "unknown";
    }
}

// The stage the engine is in, with the background on top: Set moves the foreground stage, Background(true) shows
// BACKGROUND until Background(false); EXIT is final. Each returns true when the visible stage changed.
struct Tracker
{
    int foreground;
    bool background;

    Tracker() : foreground(NONE), background(false) {}

    int Visible() const
    {
        if (foreground == EXIT)
            return EXIT;
        return background ? (int)BACKGROUND : foreground;
    }

    bool Set(int stage)
    {
        if (stage < NATIVE_INIT || stage > EXIT || stage == BACKGROUND)
            return false;
        int before = Visible();
        if (foreground != EXIT)
            foreground = stage;
        return Visible() != before;
    }

    bool Background(bool paused)
    {
        int before = Visible();
        background = paused;
        return Visible() != before;
    }
};

// an id as the launcher writes them (a UUID): letters, digits and '-' only, at most 64; anything else is dropped
inline std::string SafeId(const std::string &id)
{
    std::string out;
    for (size_t i = 0; i < id.size() && out.size() < 64; i++) {
        char c = id[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-')
            out += c;
    }
    return out;
}

inline std::string SessionJson(const std::string &session, const std::string &installation, int stage, long long time)
{
    char number[32];
    std::string out = "{\"schema\": 1, \"sessionId\": \"" + SafeId(session) + "\", \"installationId\": \""
                      + SafeId(installation) + "\", \"stage\": \"" + StageName(stage) + "\", \"time\": ";
    // C++98 has no %lld guarantee everywhere: the digits by hand
    char *p = number + sizeof(number) - 1;
    *p = 0;
    bool negative = time < 0;
    unsigned long long v = negative ? 0ull - (unsigned long long)time : (unsigned long long)time;
    do {
        *--p = (char)('0' + (int)(v % 10));
        v /= 10;
    } while (v && p > number + 1);
    if (negative)
        *--p = '-';
    return out + p + "}\n";
}

// "gtaind-crash 1\nsession=<id>\n", built once while healthy (at most cap bytes, 0-terminated); its length
inline size_t MarkerPrefix(char *out, size_t cap, const std::string &session)
{
    std::string text = "gtaind-crash 1\nsession=" + SafeId(session) + "\n";
    if (cap == 0)
        return 0;
    size_t n = text.size() < cap - 1 ? text.size() : cap - 1;
    for (size_t i = 0; i < n; i++)
        out[i] = text[i];
    out[n] = 0;
    return n;
}

// async-signal-safe: prefix + "stage=<name>\nsignal=<n>\n" into out (at most cap bytes); the length written
inline size_t FormatMarker(char *out, size_t cap, const char *prefix, int stage, int signal)
{
    size_t n = 0;
    const char *parts[3] = {prefix, "stage=", StageName(stage)};
    for (int k = 0; k < 3; k++)
        for (const char *s = parts[k]; s && *s && n < cap; s++)
            out[n++] = *s;
    const char *label = "\nsignal=";
    for (const char *s = label; *s && n < cap; s++)
        out[n++] = *s;
    char digits[12];
    int d = 0;
    unsigned v = signal < 0 ? 0u : (unsigned)signal;
    do {
        digits[d++] = (char)('0' + (int)(v % 10));
        v /= 10;
    } while (v && d < 11);
    while (d > 0 && n < cap)
        out[n++] = digits[--d];
    if (n < cap)
        out[n++] = '\n';
    return n;
}

}  // namespace session_stage

#endif
