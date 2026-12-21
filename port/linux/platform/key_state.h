// v1.1.0 (56) P01: the Windows virtual keys CLEO's 0AB0 asks about, as one host-testable state (cleo_input.cpp holds
// one under its lock and passes the clock in). Standard C++98 (tests/cpp/test_key_state.cpp runs it as it is).
//
// Up to v55 this lived in cleo_input.cpp with one "held" flag a key: the overlay's arrow and the keyboard panel's
// arrow, or a gamepad's D-pad, shared it, so one letting go let go for the other. Now:
//   - a held key is held per source (the same Owner numbers as pad_owner.h); it is down while any source holds it
//   - taps and pulses are key_pulse.h's as before (5-8 frames / 110 ms; not raised globally)
//   - every press gets a number. A CLEO script that has asked about a key before gets a press it did not see down
//     (a tap over before its next look: WAIT 250, four WAIT 0 at 15 FPS, a long frame) as down ONCE on its next
//     look, if that look comes within kLatchMs AND kLatchFrames of the press (v56 correction 3: bounded, so no ghost
//     press arrives late). A press it saw down is never given again, a script that never asked before gets nothing
//     from the past, and the pending presses go on a pause, a lost focus, a reset, a script's end or its source
//     letting go of everything.
//   - v1.1.0 (56) P04: a tap is read ONCE at each 0AB0 of a script (IsDownAt; site = the instruction's offset). Cheat
//     Indonesia's time menu (CH245, +0xC1DB) tests RIGHT / LEFT / UP / DOWN once a frame and steps the clock each
//     time: a 5-8 frame tap stepped it 5-8 times (the weather menu CHT20, +0x18BD, one test in four frames: 1 or 2
//     steps, 2 in 3 of 4 taps at 60 FPS). A tap now steps it once, as a quick PC tap at the 25-30 FPS frame limiter
//     does. A tap is a pulse alone, or a touch source's hold (overlay, keyboard panel, floating shortcut) younger
//     than kTouchTapMs: a quick touch is one press. A longer touch, a physical key, a gamepad or a frame pulse
//     ("hold 3 s") holds as before (holding repeats, as a held PC key does). Each 0AB0 of a script sees the tap
//     once, in the first frame it looks while the tap is down, so a "still down?" test after a WAIT at another 0AB0
//     sees it too; a site tested twice in that frame reads down both times.
#pragma once

#include "key_pulse.h"

#include <string.h>

#include <string>

namespace key_state
{

const int kVkCount = 256;
const int kSlots = 128;  // cleo.cpp's kMaxThreads: a latch slot a custom script thread
const int kOwners = 6;   // pad_owner.h: overlay, keyboard, sniper, gamepad, shortcut, Lua
const unsigned long long kLatchMs = 600;
const unsigned kLatchFrames = 90;
// v1.1.0 (56) P04: 0AB0 sites remembered a script slot, round robin. A script reading more key sites than this in
// one frame wears the table out and reads as IsDownFor (P03's answer: never a ghost press, only the old repeat)
const int kSites = 32;
// v1.1.0 (56) P04: a touch held this long or less is a tap (a finger's tap on glass is about 50-120 ms); the touch
// sources: pad_owner.h's overlay (0), keyboard panel (1) and floating shortcuts (4)
const unsigned long long kTouchTapMs = 150;
const unsigned kTouchOwners = (1u << 0) | (1u << 1) | (1u << 4);

const int VK_LBUTTON = 0x01, VK_RBUTTON = 0x02, VK_MBUTTON = 0x04, VK_XBUTTON1 = 0x05, VK_XBUTTON2 = 0x06;
const int VK_BACK = 0x08, VK_TAB = 0x09, VK_RETURN = 0x0D;
const int VK_SHIFT = 0x10, VK_CONTROL = 0x11, VK_MENU = 0x12;
const int VK_LSHIFT = 0xA0, VK_RSHIFT = 0xA1, VK_LCONTROL = 0xA2, VK_RCONTROL = 0xA3;
const int VK_LMENU = 0xA4, VK_RMENU = 0xA5;

// Frames a typed key is down, then up before the next one. DYOM's input loop looks once every WAIT 10, which is
// every second frame above 100 FPS, and then waits for the key to go up: three frames each way are seen at up to
// about 200 FPS.
const int TYPE_HOLD_FRAMES = 3;
const int TYPE_GAP_FRAMES = 3;
const size_t TYPE_QUEUE_LIMIT = 1024;
// v1.0.3: PortCleoTypeVirtualKeys's queue (virtual keys, not text)
const int FAST_HOLD_FRAMES = 2;
const int FAST_GAP_FRAMES = 1;

inline bool ValidVk(int vk)
{
    return vk > 0 && vk < kVkCount;
}

// An SDL scancode (USB HID usage) as a Windows virtual key, 0 for none
inline int ScancodeToKey(int code)
{
    if (code >= 4 && code <= 29)
        return 'A' + (code - 4);
    if (code >= 30 && code <= 38)
        return '1' + (code - 30);
    if (code >= 58 && code <= 69)
        return 0x70 + (code - 58);  // F1..F12
    if (code >= 89 && code <= 97)
        return 0x61 + (code - 89);  // numpad 1..9
    if (code >= 104 && code <= 115)
        return 0x7C + (code - 104);  // F13..F24
    switch (code)
    {
    case 39: return '0';
    case 40: return VK_RETURN;
    case 41: return 0x1B;  // Escape
    case 42: return VK_BACK;
    case 43: return VK_TAB;
    case 44: return 0x20;
    case 45: return 0xBD;  // -
    case 46: return 0xBB;  // =
    case 47: return 0xDB;  // [
    case 48: return 0xDD;  // ]
    case 49: case 50: return 0xDC;  // backslash
    case 51: return 0xBA;  // ;
    case 52: return 0xDE;  // '
    case 53: return 0xC0;  // `
    case 54: return 0xBC;  // ,
    case 55: return 0xBE;  // .
    case 56: return 0xBF;  // /
    case 57: return 0x14;  // Caps Lock
    case 70: return 0x2C;  // Print Screen
    case 71: return 0x91;  // Scroll Lock
    case 72: return 0x13;  // Pause
    case 73: return 0x2D;  // Insert
    case 74: return 0x24;  // Home
    case 75: return 0x21;  // Page Up
    case 76: return 0x2E;  // Delete
    case 77: return 0x23;  // End
    case 78: return 0x22;  // Page Down
    case 79: return 0x27;  // Right
    case 80: return 0x25;  // Left
    case 81: return 0x28;  // Down
    case 82: return 0x26;  // Up
    case 83: return 0x90;  // Num Lock
    case 84: return 0x6F;  // numpad /
    case 85: return 0x6A;  // numpad *
    case 86: return 0x6D;  // numpad -
    case 87: return 0x6B;  // numpad +
    case 88: return VK_RETURN;  // numpad Enter
    case 98: return 0x60;  // numpad 0
    case 99: return 0x6E;  // numpad .
    case 100: return 0xE2;  // the ISO key between left Shift and Z
    case 101: return 0x5D;  // Menu key
    case 224: return VK_LCONTROL;
    case 225: return VK_LSHIFT;
    case 226: return VK_LMENU;
    case 227: return 0x5B;  // left Windows
    case 228: return VK_RCONTROL;
    case 229: return VK_RSHIFT;
    case 230: return VK_RMENU;
    case 231: return 0x5C;  // right Windows
    }
    return 0;
}

// SDL's mouse button numbering (1 left, 2 middle, 3 right, 4 and 5 the side buttons) as a virtual key, 0 for none
inline int MouseButtonToKey(int button)
{
    static const int keys[] = {0, VK_LBUTTON, VK_MBUTTON, VK_RBUTTON, VK_XBUTTON1, VK_XBUTTON2};
    return button >= 1 && button <= 5 ? keys[button] : 0;
}

// The key and Shift state that type c, or false for a character with no key
inline bool KeyForChar(char c, int &key, bool &shift)
{
    shift = false;
    if (c >= 'a' && c <= 'z')
    {
        key = c - 'a' + 'A';
        return true;
    }
    if (c >= 'A' && c <= 'Z')
    {
        key = c;
        shift = true;
        return true;
    }
    if (c >= '0' && c <= '9')
    {
        key = c;
        return true;
    }
    switch (c)
    {
    case ' ': key = 0x20; return true;
    case '\n': key = VK_RETURN; return true;
    case '\b': key = VK_BACK; return true;
    case '\t': key = VK_TAB; return true;
    }

    // Shift and a digit, as DYOM's input loop reads them (its own layout, not the US one); it is the only script
    // here that takes typed text
    static const char shiftedDigits[] = ")!+?$%:/'(";
    const char *digit = c ? strchr(shiftedDigits, c) : NULL;
    if (digit)
    {
        key = '0' + (int)(digit - shiftedDigits);
        shift = true;
        return true;
    }

    // the US keys for the rest; DYOM reads only ',', '.' and '~' of these
    static const struct
    {
        char plain, shifted;
        int key;
    } punctuation[] = {
        {';', 0, 0xBA}, {'=', 0, 0xBB}, {',', '<', 0xBC}, {'-', '_', 0xBD}, {'.', '>', 0xBE},
        {'`', '~', 0xC0}, {'[', '{', 0xDB}, {'\\', '|', 0xDC}, {']', '}', 0xDD}, {0, '"', 0xDE},
    };
    for (size_t i = 0; i < sizeof(punctuation) / sizeof(punctuation[0]); i++)
        if (c && (c == punctuation[i].plain || c == punctuation[i].shifted))
        {
            key = punctuation[i].key;
            shift = c == punctuation[i].shifted;
            return true;
        }
    return false;
}

// the side-neutral key a left/right key also presses, or 0
inline int NeutralOf(int vk)
{
    if (vk == VK_LSHIFT || vk == VK_RSHIFT)
        return VK_SHIFT;
    if (vk == VK_LCONTROL || vk == VK_RCONTROL)
        return VK_CONTROL;
    if (vk == VK_LMENU || vk == VK_RMENU)
        return VK_MENU;
    return 0;
}

class Keys
{
public:
    Keys() { Reset(); }

    void Reset()
    {
        memset(mouseTap_, 0, sizeof(mouseTap_));
        memset(physical_, 0, sizeof(physical_));
        memset(held_, 0, sizeof(held_));
        for (int i = 0; i < kVkCount; i++)
        {
            pulse_[i] = port_key_pulse::Pulse();
            gen_[i] = 0;
            pressFrame_[i] = 0;
            pressMs_[i] = 0;
            pending_[i] = false;
        }
        memset(slotKnown_, 0, sizeof(slotKnown_));
        memset(slotSeen_, 0, sizeof(slotSeen_));
        memset(slotLatched_, 0, sizeof(slotLatched_));
        memset(slotFrame_, 0, sizeof(slotFrame_));
        memset(was_, 0, sizeof(was_));
        memset(sites_, 0, sizeof(sites_));
        memset(nextSite_, 0, sizeof(nextSite_));
        frame_ = 0;
        ClearTyping();
    }

    // ---- sources ----
    void SetPhysical(int vk, bool down, unsigned long long nowMs)
    {
        if (!ValidVk(vk))
            return;
        bool before = Down(vk);
        physical_[vk] = down;
        NoteEdge(vk, before, nowMs);
    }

    void SetHeld(int owner, int vk, bool down, unsigned long long nowMs)
    {
        if (!ValidVk(vk) || owner < 0 || owner >= kOwners)
            return;
        // DirectInput consumes a short touch once even if UP precedes the first poll.
        // Keep this separate from the longer CLEO pulse and physical SDL buttons.
        if (down && vk <= 2 && !held_[vk])
            mouseTap_[vk - 1] |= (unsigned char)(1u << owner);
        bool before = Down(vk);
        if (down)
            held_[vk] |= (unsigned char)(1u << owner);
        else
            held_[vk] &= (unsigned char)~(1u << owner);
        NoteEdge(vk, before, nowMs);
    }

    // a source lets go of every key it holds (its keyboard closed, a cancelled gesture): their pending presses go
    void ReleaseOwner(int owner)
    {
        if (owner < 0 || owner >= kOwners)
            return;
        for (int i = 0; i < 2; ++i)
            mouseTap_[i] &= (unsigned char)~(1u << owner);
        for (int vk = 1; vk < kVkCount; vk++)
            if (held_[vk] & (1u << owner))
            {
                held_[vk] &= (unsigned char)~(1u << owner);
                pending_[vk] = false;
                int neutral = NeutralOf(vk);
                if (neutral)
                    pending_[neutral] = false;
            }
    }

    // frames < 1: a tap (key_pulse.h); else that many frames
    void Pulse(int vk, int frames, unsigned long long nowMs)
    {
        if (!ValidVk(vk))
            return;
        if (frames < 1)
            port_key_pulse::StartTap(pulse_[vk], nowMs, HeldAny(vk) || physical_[vk]);
        else
            port_key_pulse::StartFrames(pulse_[vk], frames);
        // every tap is a press, a second quick one too (its up frame comes first: key_pulse.h's blink)
        NotePress(vk, nowMs);
    }

    void TypeText(const char *text)
    {
        if (!text)
            return;
        for (; *text && queue_.size() < TYPE_QUEUE_LIMIT; text++)
        {
            int key;
            bool shift;
            if (KeyForChar(*text, key, shift))
                queue_ += *text;
        }
    }

    void TypeKeys(const int *keys, int count)
    {
        if (!keys)
            return;
        for (int i = 0; i < count && fastQueue_.size() < TYPE_QUEUE_LIMIT; i++)
            if (ValidVk(keys[i]))
                fastQueue_ += (char)(unsigned char)keys[i];
    }

    // ---- reading ----

    // the key as any reader sees it (MoonLoader, the game's own scripts): no latch
    bool IsDown(int vk) const
    {
        if (!ValidVk(vk))
            return false;
        bool down = Down(vk);
        // the side-neutral keys are down when either side is
        if (!down && vk == VK_SHIFT)
            down = Down(VK_LSHIFT) || Down(VK_RSHIFT);
        else if (!down && vk == VK_CONTROL)
            down = Down(VK_LCONTROL) || Down(VK_RCONTROL);
        else if (!down && vk == VK_MENU)
            down = Down(VK_LMENU) || Down(VK_RMENU);
        return down;
    }

    // a CLEO script's 0AB0 (slot: its thread slot; outside 0..kSlots-1 no latch)
    bool IsDownFor(int slot, int vk, unsigned long long nowMs)
    {
        bool down = IsDown(vk);
        if (slot < 0 || slot >= kSlots || !ValidVk(vk))
            return down;
        unsigned char &known = slotKnown_[slot][vk >> 3];
        unsigned char bit = (unsigned char)(1u << (vk & 7));
        unsigned &seen = slotSeen_[slot][vk];
        if (!(known & bit))
        {
            known |= bit;  // the first look: nothing from before it
            seen = gen_[vk];
            return down;
        }
        if (down)
        {
            seen = gen_[vk];
            return true;
        }
        // a press latched earlier in this frame reads down for the rest of it (a script testing the key twice)
        if (slotFrame_[slot] == frame_ && (slotLatched_[slot][vk >> 3] & bit))
            return true;
        // a tap still on its way (the up frame between two taps): the script sees that up frame
        if (pulse_[vk].blink > 0)
            return false;
        if (seen != gen_[vk] && LatchLive(vk, nowMs))
        {
            seen = gen_[vk];
            if (slotFrame_[slot] != frame_)
            {
                slotFrame_[slot] = frame_;
                memset(slotLatched_[slot], 0, sizeof(slotLatched_[slot]));
            }
            slotLatched_[slot][vk >> 3] |= bit;
            return true;  // the press it missed, once (for this frame)
        }
        seen = gen_[vk];
        return false;
    }

    // v1.1.0 (56) P04: a CLEO script's 0AB0 at one instruction (site > 0: its offset in the script, 0 for none). As
    // IsDownFor, but a key down by a tap alone reads down at this site in the frame it first saw that press only.
    bool IsDownAt(int slot, int vk, unsigned site, unsigned long long nowMs)
    {
        bool down = IsDownFor(slot, vk, nowMs);
        if (!down || site == 0 || slot < 0 || slot >= kSlots || !ValidVk(vk))
            return down;
        unsigned gen = gen_[vk];
        bool tapOnly = TapOnly(vk, nowMs);
        Site *hit = NULL;
        for (int i = 0; i < kSites; i++)
            if (sites_[slot][i].vk == vk && sites_[slot][i].site == site)
                hit = &sites_[slot][i];
        if (hit && hit->gen == gen)
            return !tapOnly || hit->frame == frame_;  // the same press: a tap is this site's in its first frame only
        if (!hit)
        {
            hit = &sites_[slot][nextSite_[slot]];
            nextSite_[slot] = (nextSite_[slot] + 1) % kSites;
            hit->vk = vk;
            hit->site = site;
        }
        hit->gen = gen;
        hit->frame = frame_;
        return true;
    }

    bool Typing() const { return !queue_.empty() || typedFrames_ > 0 || gapFrames_ > 0; }

    // ---- time ----

    // once a game frame, after the scripts ran
    void Advance(unsigned long long nowMs)
    {
        // v1.1.0 (56) P02: the keys as this frame's scripts saw them, the next frame's "old" state (the PC's
        // CPad::OldKeyState at 0xB72F20 and CLEO+'s IS_KEY_JUST_PRESSED)
        memset(was_, 0, sizeof(was_));
        for (int vk = 1; vk < kVkCount; vk++)
            if (IsDown(vk))
                was_[vk >> 3] |= (unsigned char)(1u << (vk & 7));
        frame_++;
        for (int i = 0; i < kVkCount; i++)
            if (port_key_pulse::Active(pulse_[i]))
                port_key_pulse::Advance(pulse_[i], nowMs);

        if (typedFrames_ > 0)
        {
            if (--typedFrames_ == 0)
                gapFrames_ = TYPE_GAP_FRAMES;
        }
        else if (gapFrames_ > 0)
        {
            gapFrames_--;
        }
        if (typedFrames_ == 0 && gapFrames_ == 0 && !queue_.empty())
        {
            KeyForChar(queue_[0], typedKey_, typedShift_);
            queue_.erase(0, 1);
            typedFrames_ = TYPE_HOLD_FRAMES;
            NotePress(typedKey_, nowMs);
            if (typedShift_)
                NotePress(VK_SHIFT, nowMs);
        }

        if (fastFrames_ > 0)
        {
            if (--fastFrames_ == 0)
                fastGap_ = FAST_GAP_FRAMES;
        }
        else if (fastGap_ > 0)
        {
            fastGap_--;
        }
        if (fastFrames_ == 0 && fastGap_ == 0 && !fastQueue_.empty())
        {
            fastKey_ = (unsigned char)fastQueue_[0];
            fastQueue_.erase(0, 1);
            fastFrames_ = FAST_HOLD_FRAMES;
            NotePress(fastKey_, nowMs);
        }
    }

    // a pause, a lost focus, a game reset: every key up, the queues and every pending press gone
    void ReleaseAll()
    {
        memset(mouseTap_, 0, sizeof(mouseTap_));
        memset(physical_, 0, sizeof(physical_));
        memset(held_, 0, sizeof(held_));
        for (int i = 0; i < kVkCount; i++)
        {
            pulse_[i] = port_key_pulse::Pulse();
            pending_[i] = false;
        }
        memset(slotLatched_, 0, sizeof(slotLatched_));
        memset(was_, 0, sizeof(was_));
        memset(sites_, 0, sizeof(sites_));
        ClearTyping();
    }

    // a script ended or a new one took its slot: what it had seen goes
    void ForgetSlot(int slot)
    {
        if (slot < 0 || slot >= kSlots)
            return;
        memset(slotKnown_[slot], 0, sizeof(slotKnown_[slot]));
        memset(slotSeen_[slot], 0, sizeof(slotSeen_[slot]));
        memset(slotLatched_[slot], 0, sizeof(slotLatched_[slot]));
        memset(sites_[slot], 0, sizeof(sites_[slot]));
        nextSite_[slot] = 0;
    }

    unsigned Frame() const { return frame_; }
    // v1.1.0 (56) P02: down as the last frame's scripts saw it (IsDown's answer when Advance ran)
    bool WasDown(int vk) const { return ValidVk(vk) && (was_[vk >> 3] & (1u << (vk & 7))) != 0; }

    unsigned TakeMouseButtons()
    {
        unsigned mask = (held_[1] || mouseTap_[0] ? 1u : 0u) | (held_[2] || mouseTap_[1] ? 2u : 0u);
        memset(mouseTap_, 0, sizeof(mouseTap_));
        return mask;
    }
    // down now and not in the last frame: one frame a press, for every reader alike (no per-script latch)
    bool JustPressed(int vk) const { return IsDown(vk) && !WasDown(vk); }
    unsigned Presses(int vk) const { return ValidVk(vk) ? gen_[vk] : 0; }
    bool HeldBy(int owner, int vk) const
    {
        return ValidVk(vk) && owner >= 0 && owner < kOwners && (held_[vk] & (1u << owner)) != 0;
    }

private:
    struct Site
    {
        int vk;
        unsigned site, gen, frame;  // the press it last saw and the frame it first saw it in
    };

    bool HeldAny(int vk) const { return held_[vk] != 0; }

    // down by a tap and nothing else (no finger, physical key, frame pulse or typing); the side-neutral keys by
    // whichever sides are down
    bool TapOnlyOne(int vk, unsigned long long nowMs) const
    {
        if (physical_[vk] || pulse_[vk].frames > 0)
            return false;
        if ((typedFrames_ > 0 && (vk == typedKey_ || (vk == VK_SHIFT && typedShift_))) ||
            (fastFrames_ > 0 && vk == fastKey_))
            return false;
        if (!HeldAny(vk))
            return port_key_pulse::Down(pulse_[vk]);
        // held: by touch sources only, and not longer than a tap
        return (held_[vk] & ~kTouchOwners) == 0 && nowMs >= pressMs_[vk] && nowMs - pressMs_[vk] <= kTouchTapMs;
    }

    bool TapOnly(int vk, unsigned long long nowMs) const
    {
        int keys[3] = {vk, 0, 0};
        if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU)
        {
            keys[1] = vk == VK_SHIFT ? VK_LSHIFT : vk == VK_CONTROL ? VK_LCONTROL : VK_LMENU;
            keys[2] = keys[1] + 1;  // VK_RSHIFT, VK_RCONTROL, VK_RMENU follow their left keys
        }
        bool any = false;
        for (int i = 0; i < 3; i++)
        {
            if (!keys[i] || !Down(keys[i]))
                continue;
            if (!TapOnlyOne(keys[i], nowMs))
                return false;
            any = true;
        }
        return any;
    }

    bool Down(int vk) const
    {
        if (physical_[vk])
            return true;
        // v1.0.3: the one up frame between two quick taps of the same key
        if (port_key_pulse::ForcedUp(pulse_[vk]))
            return false;
        if (HeldAny(vk) || port_key_pulse::Down(pulse_[vk]))
            return true;
        if (typedFrames_ > 0 && (vk == typedKey_ || (vk == VK_SHIFT && typedShift_)))
            return true;
        if (fastFrames_ > 0 && vk == fastKey_)
            return true;
        return false;
    }

    void NoteEdge(int vk, bool before, unsigned long long nowMs)
    {
        if (!before && Down(vk))
            NotePress(vk, nowMs);
    }

    void NotePress(int vk, unsigned long long nowMs)
    {
        if (!ValidVk(vk))
            return;
        Stamp(vk, nowMs);
        int neutral = NeutralOf(vk);
        if (neutral)
            Stamp(neutral, nowMs);
    }

    void Stamp(int vk, unsigned long long nowMs)
    {
        gen_[vk]++;
        pressFrame_[vk] = frame_;
        pressMs_[vk] = nowMs;
        pending_[vk] = true;
    }

    bool LatchLive(int vk, unsigned long long nowMs) const
    {
        if (!pending_[vk])
            return false;
        if ((unsigned)(frame_ - pressFrame_[vk]) > kLatchFrames)
            return false;
        return nowMs >= pressMs_[vk] && nowMs - pressMs_[vk] <= kLatchMs;
    }

    void ClearTyping()
    {
        queue_.clear();
        typedKey_ = 0;
        typedShift_ = false;
        typedFrames_ = 0;
        gapFrames_ = 0;
        fastQueue_.clear();
        fastKey_ = 0;
        fastFrames_ = 0;
        fastGap_ = 0;
    }

    bool physical_[kVkCount];
    unsigned char held_[kVkCount];  // bit = owner
    unsigned char mouseTap_[2];
    port_key_pulse::Pulse pulse_[kVkCount];
    unsigned gen_[kVkCount];         // presses so far
    unsigned pressFrame_[kVkCount];  // the last press's frame
    unsigned long long pressMs_[kVkCount];
    bool pending_[kVkCount];  // the last press may still be latched
    unsigned char slotKnown_[kSlots][kVkCount / 8];
    unsigned slotSeen_[kSlots][kVkCount];
    unsigned char slotLatched_[kSlots][kVkCount / 8];  // latched in frame slotFrame_
    unsigned slotFrame_[kSlots];
    unsigned char was_[kVkCount / 8];  // IsDown at the last Advance
    Site sites_[kSlots][kSites];       // v1.1.0 (56) P04: IsDownAt's sites
    int nextSite_[kSlots];
    unsigned frame_;
    std::string queue_;
    int typedKey_;
    bool typedShift_;
    int typedFrames_;
    int gapFrames_;
    std::string fastQueue_;
    int fastKey_;
    int fastFrames_;
    int fastGap_;
};

}  // namespace key_state
