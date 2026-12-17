// v1.0.3: how long a tapped virtual key stays down for CLEO's 0AB0 (cleo_input.cpp). Standard C++98 only, so the
// host tests run it as it is.
//
// Up to v1.0.2 every tap held its key 8 game frames: 133 ms at 60 FPS but 275-530 ms at the 15-29 FPS of the phones
// that play Saitama, which made each move feel late and a quick second tap of the same key merge into the first.
// A tap now lasts until both
//   - kMinFrames frames have advanced (a script's loop at WAIT 0 sees it at least twice), and
//   - kTargetMs have passed, or kMaxFrames frames have (120 FPS: 6 frames, 50 ms).
// so 15-35 FPS gets 2 frames, 60 FPS about 4, 120 FPS 6. A key the finger still holds stays down through the held
// state (cleo_input.cpp gHeld): once the finger lifts after the tap's time, the key is up on the next frame.
//
// A new tap of a key whose last tap still shows (the finger lifted already) first reads up for one whole frame, so
// the script sees two presses rather than one long one.
//
// A pulse of a number of frames (a CLEO menu's "hold 3 s" row) is counted in frames as before.
#pragma once

namespace port_key_pulse {

// v1.0.3 (v51): minimum 5 frames / 110 ms (capped at 8 frames) so multi-WAIT CLEO loops such as Cheat Indonesia's
// Weather / Time / Weapon selectors (4 consecutive WAIT 0 per cycle = ~85-96 ms at 42-48 FPS) never miss a quick tap,
// while staying far snappier than v1.0.2's 8-frame / 275-530 ms hold on low-FPS phones.
const int kMinFrames = 5;
const int kMaxFrames = 8;
const unsigned long long kTargetMs = 110;
const int kMaxPulseFrames = 600;

struct Pulse {
    int frames;                  // a pulse counted in frames: frames left
    bool tap;                    // a tap (time and frames)
    int seen;                    // the tap's frames advanced so far
    unsigned long long startMs;  // when the tap started
    int blink;                   // frames the key reads up before its new tap starts

    Pulse() : frames(0), tap(false), seen(0), startMs(0), blink(0) {}
};

inline bool Active(const Pulse &p)
{
    return p.tap || p.frames > 0 || p.blink > 0;
}

// The pulse holds the key down now
inline bool Down(const Pulse &p)
{
    return p.blink == 0 && (p.tap || p.frames > 0);
}

// The key reads up whatever else holds it (the blink between two taps)
inline bool ForcedUp(const Pulse &p)
{
    return p.blink > 0;
}

inline void StartFrames(Pulse &p, int frames)
{
    if (frames < 1)
        frames = 1;
    if (frames > kMaxPulseFrames)
        frames = kMaxPulseFrames;
    if (p.frames < frames)
        p.frames = frames;
}

// fingerDown: something (the finger, a held key) already holds the key: no up frame is wanted between the two
inline void StartTap(Pulse &p, unsigned long long nowMs, bool fingerDown)
{
    if (p.blink > 0) {
        p.startMs = nowMs;
        return;  // the up frame is on its way; the tap starts after it
    }
    if (Down(p) && !fingerDown) {
        p.blink = 2;  // read up through the next whole frame
        p.tap = true;
        p.seen = 0;
        p.startMs = nowMs;
        return;
    }
    p.tap = true;
    p.seen = 0;
    p.startMs = nowMs;
}

// One game frame went by (after the scripts ran)
inline void Advance(Pulse &p, unsigned long long nowMs)
{
    if (p.frames > 0)
        p.frames--;
    if (p.blink > 0) {
        if (--p.blink == 0) {
            p.seen = 0;
            p.startMs = nowMs;
        }
        return;
    }
    if (p.tap) {
        p.seen++;
        if (p.seen >= kMinFrames && (nowMs - p.startMs >= kTargetMs || p.seen >= kMaxFrames))
            p.tap = false;
    }
}

}  // namespace port_key_pulse
