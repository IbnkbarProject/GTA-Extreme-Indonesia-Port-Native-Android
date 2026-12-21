// The Windows virtual keys CLEO's 0AB0 asks about, kept by the port: physical
// keys and mouse buttons from the window layer, keys the Android overlay holds
// or taps, and text typed one key at a time. Safe to call from any thread.
#pragma once

// A physical key, by SDL scancode (USB HID usage), and a mouse button, by SDL's
// numbering (1 left, 2 middle, 3 right, 4 and 5 the side buttons).
extern "C" void PortCleoKeyboardScancode(int scancode, int down);
extern "C" void PortCleoMouseButton(int button, int down);

// The overlay's keys: held until released, or down for some game frames.
// v1.0.3: frames < 1 is a tap: at least 2 frames and about 55 ms, at most 6 frames (key_pulse.h).
extern "C" void PortCleoSetVirtualKey(int vk, int down);
extern "C" void PortCleoPulseVirtualKey(int vk, int frames);

// Several keys down together for some game frames (a shortcut such as Ctrl+C).
extern "C" void PortCleoPulseKeys(const int *keys, int count, int frames);

// v1.0.3: keys one after another (a floating shortcut's STM): each 2 frames down, then 1 up before the next
extern "C" void PortCleoTypeVirtualKeys(const int *keys, int count);

// ASCII text, typed key by key over the following frames, with Shift held for
// capitals and shifted punctuation (DYOM's layout for : ? + / '). '\n' is Enter, '\b' Backspace.
extern "C" void PortCleoTypeVirtualText(const char *text);

extern "C" int PortCleoIsVirtualKeyDown(int vk);
extern "C" unsigned PortCleoTakeMouseButtons();

// v1.1.0 (56) P01 (key_state.h): a held key per source (pad_owner.h's numbers: 0 overlay, 1 keyboard, 3 gamepad,
// 4 shortcut, 5 Lua); down while any source holds it. PortCleoSetVirtualKey is source 0's. A source letting go of all
// its keys drops their pending presses too.
extern "C" void PortCleoSetVirtualKeyOwner(int owner, int vk, int down);
extern "C" void PortCleoReleaseVirtualKeyOwner(int owner);

// v1.1.0 (56) P01: a custom script's 0AB0 (slot: its thread slot): a press over before its look is seen once, if the
// script asked about the key before and the look comes within key_state.h's bounds (kLatchMs and kLatchFrames)
extern "C" int PortCleoIsVirtualKeyDownFor(int slot, int vk);
// v1.1.0 (56) P04: the same at one 0AB0 (site: the instruction's offset + 1, 0 none): a tap is read once a site
extern "C" int PortCleoIsVirtualKeyDownAt(int slot, int vk, unsigned site);
// v1.1.0 (56) P04: the opt-in input trace (input_trace.h; launcher.conf input_trace=1): on?, a script's 0AB0
// answer (logged when it changes, with why it differs from the key), a free line (the clock set, the weather)
extern "C" int PortInputTraceOn();
extern "C" void PortInputTraceAnswer(int slot, const char *script, int vk, unsigned offset, int answer, int dyomTyping);
extern "C" void PortInputTraceNote(const char *format, ...);
// a script's thread ended or its slot was taken by another: its latch goes
extern "C" void PortCleoForgetScript(int slot);
// v1.1.0 (56) P02: down as the last frame's scripts saw it; down now and not then (one frame a press)
extern "C" int PortCleoWasVirtualKeyDown(int vk);
extern "C" int PortCleoIsVirtualKeyJustPressed(int vk);
// v1.1.0 (56) P02: the CLEO thread slot of the 0AA5-0AA8 call in progress (-1: none), game thread only; a key asked
// for that caller gets its latch, as 0AB0 does
extern "C" void PortCleoSetCallerSlot(int slot);
extern "C" int PortCleoCallerSlot();
extern "C" int PortCleoIsVirtualKeyDownForCaller(int vk);

// v1.0.0 (v41): nonzero while text from PortCleoTypeVirtualText is still being typed (queued, a key down, or the
// gap after it)
extern "C" int PortCleoIsTypingVirtualText();

// Once per game frame, after the scripts have run.
extern "C" void PortCleoInputAdvance();

// Lets every key go and drops queued text (pause, focus loss, game reset).
extern "C" void PortCleoInputRelease();

// v1.0.1: a letter or digit the overlay's QWERTY typed, into PC's cheat string (cheat_char.h), one a frame through
// the cheat panel's queue (cheat.cpp PortCheatRequest, emptied by CCheat::DoCheats on the game thread). Nothing while
// DYOM takes a text. Safe to call from any thread.
extern "C" void PortCleoQueueCheatChar(int c);
