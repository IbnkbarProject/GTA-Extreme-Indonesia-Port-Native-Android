// v1.1.0 (55) P02: EXPERIMENTAL adaptive quality, OFF unless the launcher's GRAPHICS switch (launcher.conf
// adaptive_quality=1) turns it on. Separate from the AUTO preset (the launcher's one-time pick before a launch): this
// one moves two cheap knobs while playing, the draw distance's multiplier and the grass's density, never a resolution,
// a texture or anything that reallocates.
//
// Input: the frame-rate sampler's ~1 s samples (osw_linux.cpp's SampleFrameRate). A 10 s window's average frame time
// above the target's high band lowers quality one level; below the low band it raises one level; between the bands
// (hysteresis) nothing moves, and no change follows another within 30 s (cooldown). A window with any suppressed
// sample (a cutscene, a loading screen, a menu, DYOM, not GS_PLAYING_GAME) is thrown away whole.
// C++98, no game headers, no allocation: host-tested.
#pragma once

namespace adaptive_quality
{

enum
{
    kLevels = 3,  // 0: the preset's own, 1, 2: lighter
    kWindowMs = 10000,
    kCooldownMs = 30000
};

// the multipliers per level, applied on top of the preset's own values
inline float DrawDistScale(int level)
{
    static const float scale[kLevels] = {1.00f, 0.90f, 0.80f};
    return scale[level < 0 ? 0 : level >= kLevels ? kLevels - 1 : level];
}

inline float GrassDensityScale(int level)
{
    static const float scale[kLevels] = {1.00f, 0.75f, 0.50f};
    return scale[level < 0 ? 0 : level >= kLevels ? kLevels - 1 : level];
}

class Controller
{
public:
    // targetMs: the frame time aimed at (33.3 for 30 fps)
    explicit Controller(double targetMs = 1000.0 / 30.0) : m_target(targetMs) { Reset(false); }

    void Reset(bool enabled)
    {
        m_enabled = enabled;
        m_level = 0;
        m_windowMs = 0;
        m_windowFrames = 0;
        m_windowSuppressed = false;
        m_sinceChangeMs = kCooldownMs;  // the first decision needs no wait
        m_changes = 0;
    }

    // one sample: sampleMs of real time holding frames frames; suppressed: a state that must not count
    // returns true when the level changed
    bool Sample(double sampleMs, unsigned frames, bool suppressed)
    {
        if (!m_enabled || sampleMs <= 0.0)
            return false;
        m_sinceChangeMs += sampleMs;
        m_windowMs += sampleMs;
        m_windowFrames += frames;
        if (suppressed)
            m_windowSuppressed = true;
        if (m_windowMs < kWindowMs)
            return false;
        bool clean = !m_windowSuppressed && m_windowFrames > 0;
        double average = clean ? m_windowMs / m_windowFrames : 0.0;
        m_windowMs = 0;
        m_windowFrames = 0;
        m_windowSuppressed = false;
        if (!clean || m_sinceChangeMs < kCooldownMs)
            return false;
        int wanted = m_level;
        if (average > m_target * 1.15 && m_level < kLevels - 1)
            wanted = m_level + 1;
        else if (average < m_target * 0.80 && m_level > 0)
            wanted = m_level - 1;
        if (wanted == m_level)
            return false;
        m_level = wanted;
        m_sinceChangeMs = 0;
        ++m_changes;
        return true;
    }

    bool Enabled() const { return m_enabled; }
    int Level() const { return m_enabled ? m_level : 0; }
    unsigned Changes() const { return m_changes; }

private:
    double m_target;
    bool m_enabled;
    int m_level;
    double m_windowMs;
    unsigned m_windowFrames;
    bool m_windowSuppressed;
    double m_sinceChangeMs;
    unsigned m_changes;
};

}  // namespace adaptive_quality
