// v1.1.0 (56) P04 (REG-243..245): the opt-in input trace (launcher.conf input_trace=1, GTASA_PORT_INPUT_TRACE),
// OFF by default. When on, port.log gets "[input]" lines for:
//   - a virtual key down / up and which source holds it (overlay, keyboard panel, sniper, gamepad, shortcut, Lua),
//     with the hold's length; a tap; a physical key
//   - a custom CLEO script's 0AB0: when its answer changes, and why it differs from the key's state (a tap this
//     0AB0 already read; a press latched for a script that missed it)
//   - the game clock set (not its own minute ticks) and the weather changed
// Never typed text: DYOM's text and the cheat string are not traced, a physical keyboard is not traced, and a key
// that types text (letters, digits, space, punctuation, the numpad) is "a text key", never which. Bounded: kPerSecond lines
// a second, kSessionLines a session, then one line saying so. Off: one load of a flag a call.
// Standard C++98, no game headers (tests/cpp/test_input_trace.cpp).
#pragma once

#include <stdio.h>
#include <string.h>

namespace input_trace
{

const int kPerSecond = 20;
const int kSessionLines = 2000;
const int kSlots = 128;  // key_state::kSlots
const int kKeys = 256;

inline const char *OwnerName(int owner)
{
    static const char *const names[] = {"overlay", "keyboard", "sniper", "gamepad", "shortcut", "lua"};
    return owner >= 0 && owner < 6 ? names[owner] : "?";
}

// a key that types text: its number is never logged
inline bool IsTextKey(int vk)
{
    return vk == 0x20 || (vk >= 0x30 && vk <= 0x39) || (vk >= 0x41 && vk <= 0x5A) || (vk >= 0x60 && vk <= 0x6F) ||
           (vk >= 0xBA && vk <= 0xC0) || (vk >= 0xDB && vk <= 0xDF) || vk == 0xE2;
}

// "VK 0x27", or "a text key"
inline const char *KeyLabel(int vk, char *buf, size_t size)
{
    if (IsTextKey(vk))
        return "a text key";
    snprintf(buf, size, "VK 0x%02X", (unsigned)(vk & 0xFF));
    return buf;
}

// the answer a script got and how it compares with the key itself
enum Why
{
    WHY_SAME = 0,       // as the key is
    WHY_TAP_READ = 1,   // the key is down, but this 0AB0 read that tap already (key_state.h IsDownAt)
    WHY_LATCHED = 2,    // the key is up, but the script gets the press it missed (P01's latch)
    WHY_DYOM = 3        // DYOM takes a text: a custom script sees no key
};

inline const char *WhyText(int why)
{
    switch (why)
    {
    case WHY_TAP_READ: return "tap already read at this 0AB0";
    case WHY_LATCHED: return "missed press, given once";
    case WHY_DYOM: return "DYOM is typing";
    default: return "as the key is";
    }
}

inline int WhyOf(bool keyDown, bool answer, bool dyomTyping)
{
    if (dyomTyping && keyDown && !answer)
        return WHY_DYOM;
    if (keyDown && !answer)
        return WHY_TAP_READ;
    if (!keyDown && answer)
        return WHY_LATCHED;
    return WHY_SAME;
}

// minutes the clock moved, -1 when it is its own tick (0 or +1 minute) or unknown
inline int ClockJump(int oldHours, int oldMinutes, int hours, int minutes)
{
    if (oldHours < 0 || oldHours > 23 || oldMinutes < 0 || oldMinutes > 59 || hours < 0 || hours > 23 ||
        minutes < 0 || minutes > 59)
        return -1;
    int moved = ((hours * 60 + minutes) - (oldHours * 60 + oldMinutes) + 1440) % 1440;
    return moved == 0 || moved == 1 ? -1 : moved;
}

class Trace
{
public:
    Trace() { Configure(false); }

    void Configure(bool on)
    {
        on_ = on;
        second_ = 0;
        inSecond_ = 0;
        lines_ = 0;
        full_ = false;
        memset(answers_, 0, sizeof(answers_));
        memset(known_, 0, sizeof(known_));
        memset(downMs_, 0, sizeof(downMs_));
    }

    bool On() const { return on_; }

    // may a line go out now? 1 yes, 2 yes and it is the last ("limit reached" goes with it), 0 no
    int Allow(unsigned long long nowMs)
    {
        if (!on_ || full_)
            return 0;
        unsigned long long second = nowMs / 1000ULL;
        if (second != second_)
        {
            second_ = second;
            inSecond_ = 0;
        }
        if (inSecond_ >= kPerSecond)
            return 0;
        inSecond_++;
        if (++lines_ >= kSessionLines)
        {
            full_ = true;
            return 2;
        }
        return 1;
    }

    // a script's 0AB0 answer: true when it differs from its last answer for that key (the first one counts)
    bool AnswerChanged(int slot, int vk, bool answer)
    {
        if (!on_ || slot < 0 || slot >= kSlots || vk <= 0 || vk >= kKeys)
            return false;
        unsigned char bit = (unsigned char)(1u << (vk & 7));
        unsigned char &known = known_[slot][vk >> 3];
        unsigned char &was = answers_[slot][vk >> 3];
        bool before = (was & bit) != 0;
        bool first = (known & bit) == 0;
        known |= bit;
        if (answer)
            was |= bit;
        else
            was &= (unsigned char)~bit;
        return first ? answer : before != answer;
    }

    // a script slot reused: its answers start again
    void ForgetSlot(int slot)
    {
        if (slot < 0 || slot >= kSlots)
            return;
        memset(answers_[slot], 0, sizeof(answers_[slot]));
        memset(known_[slot], 0, sizeof(known_[slot]));
    }

    // a key's hold: down remembers when, up answers how long (ms; 0 when its down was not seen)
    void KeyDown(int vk, unsigned long long nowMs)
    {
        if (vk > 0 && vk < kKeys)
            downMs_[vk] = nowMs ? nowMs : 1;
    }

    unsigned long long KeyUp(int vk, unsigned long long nowMs)
    {
        if (vk <= 0 || vk >= kKeys || !downMs_[vk])
            return 0;
        unsigned long long held = nowMs >= downMs_[vk] ? nowMs - downMs_[vk] : 0;
        downMs_[vk] = 0;
        return held;
    }

private:
    bool on_;
    unsigned long long second_;
    int inSecond_;
    int lines_;
    bool full_;
    unsigned char answers_[kSlots][kKeys / 8];
    unsigned char known_[kSlots][kKeys / 8];
    unsigned long long downMs_[kKeys];
};

}  // namespace input_trace
