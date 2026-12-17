// v1.0.0 (v41): DYOM is typing a text (a mission's title, an objective's or a dialogue's line). Standard C++98 only,
// so the host tests run it as it is.
//
// DYOM's text input loop (MPACK5/scr.scm, about 0x12C41..0x13156) tests the letters (0AB0 with a variable), '0'..'9',
// Space, ',', '.', '~', Backspace and Enter with 0AB0, and waits for the key to go up again (NOT 0AB0). While it does,
// a CLEO script that reads the same keys (Madara Uchia Jutsu Pack's jutsus: Backspace, letters) would fire with each
// typed character. A frame in which the game's own script (not a .cs) tests at least kUniqueKeys text keys, or
// Backspace and a letter, is that loop: the latch holds for kLatchFrames frames after, and while it holds a text key
// the game's script tests while that key is down (the wait for the key to go up) keeps it.
#pragma once

#include <stdint.h>

struct PortDyomTypingDetector
{
    static const uint32_t kLatchFrames = 20;
    static const int kUniqueKeys = 6;
    // bits 0..25 'A'..'Z', 26..35 '0'..'9', 36 Backspace (0x08), 37 Space (0x20)
    static const int kBackBit = 36;
    static const uint64_t kLetters = (1ull << 26) - 1;

    uint32_t frame;  // the frame mask is for
    uint64_t mask;   // the text keys tested in that frame
    uint32_t until;  // latched through this frame
    bool latched;

    // C++98 (the game's -std=gnu++98): no member initialisers
    PortDyomTypingDetector() : frame(0), mask(0), until(0), latched(false) {}

    static int TextKeyBit(int vk)
    {
        if (vk >= 'A' && vk <= 'Z')
            return vk - 'A';
        if (vk >= '0' && vk <= '9')
            return 26 + (vk - '0');
        if (vk == 0x08)
            return kBackBit;
        if (vk == 0x20)
            return 37;
        return -1;
    }

    static int Count(uint64_t bits)
    {
        int n = 0;
        for (; bits; bits &= bits - 1)
            n++;
        return n;
    }

    // The game's own script (main.scm or a mission pack's) tested vk in frame now; down: the key is down
    void Poll(uint32_t now, int vk, bool down)
    {
        if (frame != now)
        {
            frame = now;
            mask = 0;
        }
        int bit = TextKeyBit(vk);
        if (bit < 0)
            return;
        mask |= 1ull << bit;
        bool typingLoop = Count(mask) >= kUniqueKeys || ((mask & (1ull << kBackBit)) && (mask & kLetters));
        if (typingLoop || (down && Active(now)))
            Latch(now);
    }

    void Latch(uint32_t now)
    {
        until = now + kLatchFrames;
        latched = true;
    }

    // Safe across the counter's wrap and its reset (a new game starts it from 0 again): only a frame at most
    // kLatchFrames before until counts
    bool Active(uint32_t now) const { return latched && (uint32_t)(until - now) <= kLatchFrames; }

    void Reset() { *this = PortDyomTypingDetector(); }
};

// What CLEO's 0AB0 answers: a .cs (cleoThread) sees no key while DYOM types; the game's own script (DYOM's
// scr.scm) always sees the key as it is
inline bool PortDyomKeyAnswer(bool cleoThread, bool typing, bool down)
{
    return cleoThread && typing ? false : down;
}

// Whether a .cs's 0ADC (test cheat) is held back: false for the game's own script
inline bool PortDyomCheatHeld(bool cleoThread, bool typing)
{
    return cleoThread && typing;
}
