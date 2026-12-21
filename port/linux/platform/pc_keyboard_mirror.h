// v1.1.0 (56) P02: the PC's CPad keyboard states for CLEO scripts that read them as memory (0A8D) through the PC
// bridge: CPad::TempKeyState 0xB72CB0, OldKeyState 0xB72F20, NewKeyState 0xB73190 (src/Game/Core/Pad.h:150,
// Pad.cpp:22-30, docs/decompiling.md). Each is a CKeyboardState: 0x270 bytes, 312 int16 fields, in Pad.h's order,
// which is coded here as a table (not taken from this build's sizeof), so a script's offsets are the PC's.
//
// A field reads as the engine's own field (the hardware keyboard, as event.cpp's HandleKeyDown writes it: 255 down)
// or, when that is 0, as 255 while key_state.h's virtual key for it is down (the touch keyboard panel, the toolbar,
// the shortcuts, the gamepad mirror). The "old" state asks the virtual key as the last frame's scripts saw it. A
// field with no virtual key (kNUMPAD_ENTER, k98_SHIFT, the lower-case and other kAscii entries the PC never writes)
// is the engine's alone.
//
// A write (0A8C) goes to the engine's own fields only, inside the 0x270 bytes; it cannot let go of a virtual key.
// Standard C++98 with no game headers (tests/cpp/test_pc_keyboard_mirror.cpp).
#pragma once

#include <stdint.h>
#include <string.h>

namespace pc_keyboard
{

const uint32_t kTempAddress = 0xB72CB0u;  // CPad::TempKeyState
const uint32_t kOldAddress = 0xB72F20u;   // CPad::OldKeyState
const uint32_t kNewAddress = 0xB73190u;   // CPad::NewKeyState
const uint32_t kSize = 0x270u;
const int kFields = 312;     // kSize / 2
const int kFuncFields = 12;  // kFunc[PAD_NUM_FUNCTION_KEYS], F1..F12
const int kAsciiBase = 12;   // kAscii[PAD_NUM_ASCII_KEYS] at 0x18
const int kAsciiFields = 256;
const int kNamedBase = 268;  // kESC at 0x218
const int kNamedFields = 44;
const int16_t kDown = 255;   // PAD_BUTTON_DOWN

// Pad.h's named fields after kAscii, in order, with the Windows virtual key each one is (0: none)
struct Named
{
    const char *name;
    int vk;
};

inline const Named *NamedFields()
{
    static const Named fields[kNamedFields] = {
        {"kESC", 0x1B},         {"kINS", 0x2D},           {"kDEL", 0x2E},          {"kHOME", 0x24},
        {"kEND", 0x23},         {"kPGUP", 0x21},          {"kPGDN", 0x22},         {"kUP", 0x26},
        {"kDOWN", 0x28},        {"kLEFT", 0x25},          {"kRIGHT", 0x27},        {"kSCROLL_LOCK", 0x91},
        {"kPAUSE_BREAK", 0x13}, {"kNUMPAD_NUMLOCK", 0x90}, {"kNUMPAD_DIVIDE", 0x6F}, {"kNUMPAD_TIMES", 0x6A},
        {"kNUMPAD_MINUS", 0x6D}, {"kNUMPAD_PLUS", 0x6B},   {"kNUMPAD_ENTER", 0},    {"kNUMPAD_DOT", 0x6E},
        {"kNUMPAD_ONE", 0x61},  {"kNUMPAD_TWO", 0x62},    {"kNUMPAD_THREE", 0x63}, {"kNUMPAD_FOUR", 0x64},
        {"kNUMPAD_FIVE", 0x65}, {"kNUMPAD_SIX", 0x66},    {"kNUMPAD_SEVEN", 0x67}, {"kNUMPAD_EIGHT", 0x68},
        {"kNUMPAD_NINE", 0x69}, {"kNUMPAD_ZERO", 0x60},   {"kBACKSP", 0x08},       {"kTAB", 0x09},
        {"kCAPSLK", 0x14},      {"kENTER", 0x0D},         {"kLSHIFT", 0xA0},       {"kRSHIFT", 0xA1},
        {"k98_SHIFT", 0},       {"kLCTRL", 0xA2},         {"kRCTRL", 0xA3},        {"kLALT", 0xA4},
        {"kRALT", 0xA5},        {"kLEFT_WINDOW_KEY", 0x5B}, {"kRIGHT_WINDOW_KEY", 0x5C},
        {"kWINDOW_RIGHT_CLICK_KEY", 0x5D},
    };
    return fields;
}

// The virtual key of a kAscii entry: the PC writes kAscii[c] for the character MapVirtualKey gives (an upper-case
// letter, a digit, the unshifted punctuation; osw.cpp's gtaTranslateKey, window_sdl2.cpp's TranslateKey here)
inline int AsciiToVk(int c)
{
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
        return c;
    switch (c)
    {
    case ' ': return 0x20;   // VK_SPACE
    case ';': return 0xBA;   // VK_OEM_1
    case '=': return 0xBB;   // VK_OEM_PLUS
    case ',': return 0xBC;   // VK_OEM_COMMA
    case '-': return 0xBD;   // VK_OEM_MINUS
    case '.': return 0xBE;   // VK_OEM_PERIOD
    case '/': return 0xBF;   // VK_OEM_2
    case '`': return 0xC0;   // VK_OEM_3
    case '[': return 0xDB;   // VK_OEM_4
    case '\\': return 0xDC;  // VK_OEM_5
    case ']': return 0xDD;   // VK_OEM_6
    case '\'': return 0xDE;  // VK_OEM_7
    }
    return 0;
}

// The virtual key of a field (0..kFields-1), 0 for none
inline int VkAtField(int field)
{
    if (field < 0 || field >= kFields)
        return 0;
    if (field < kFuncFields)
        return 0x70 + field;  // VK_F1..VK_F12
    if (field < kNamedBase)
        return AsciiToVk(field - kAsciiBase);
    return NamedFields()[field - kNamedBase].vk;
}

// The byte offset of a named field, -1 when there is none of that name
inline int NamedOffset(const char *name)
{
    for (int i = 0; i < kNamedFields; i++)
        if (strcmp(NamedFields()[i].name, name) == 0)
            return (kNamedBase + i) * 2;
    return -1;
}

// asks whether a virtual key is down (ctx: the caller's)
typedef bool (*VkDown)(int vk, void *ctx);

inline int16_t FieldValue(const int16_t *engine, int field, VkDown down, void *ctx)
{
    int16_t value = engine ? engine[field] : 0;
    if (value != 0)
        return value;
    int vk = VkAtField(field);
    return vk && down && down(vk, ctx) ? kDown : 0;
}

// size bytes (1, 2 or 4) at offset, little-endian as on the PC; false outside the 0x270 bytes or for another size
inline bool Read(const int16_t *engine, VkDown down, void *ctx, uint32_t offset, int size, uint32_t *value)
{
    if ((size != 1 && size != 2 && size != 4) || offset >= kSize || (uint32_t)size > kSize - offset)
        return false;
    uint32_t out = 0;
    for (int i = 0; i < size; i++)
    {
        uint32_t at = offset + (uint32_t)i;
        uint16_t field = (uint16_t)FieldValue(engine, (int)(at / 2), down, ctx);
        uint32_t byte = (at & 1) ? (uint32_t)(field >> 8) : (uint32_t)(field & 0xFF);
        out |= byte << (8 * i);
    }
    *value = out;
    return true;
}

// size bytes into the engine's fields; false outside the 0x270 bytes or for another size
inline bool Write(int16_t *engine, uint32_t offset, int size, uint32_t value)
{
    if (!engine || (size != 1 && size != 2 && size != 4) || offset >= kSize || (uint32_t)size > kSize - offset)
        return false;
    for (int i = 0; i < size; i++)
    {
        uint32_t at = offset + (uint32_t)i;
        uint16_t field = (uint16_t)engine[at / 2];
        uint16_t byte = (uint16_t)((value >> (8 * i)) & 0xFF);
        if (at & 1)
            field = (uint16_t)((field & 0x00FF) | (byte << 8));
        else
            field = (uint16_t)((field & 0xFF00) | byte);
        engine[at / 2] = (int16_t)field;
    }
    return true;
}

}  // namespace pc_keyboard
