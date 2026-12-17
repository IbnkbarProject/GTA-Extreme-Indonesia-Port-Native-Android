// See cleo_input.h.
#include "cleo_input.h"
#include "cheat_char.h"
#include "key_pulse.h"

#include <pthread.h>
#include <string.h>
#include <time.h>

#include <string>

namespace {

const int VK_COUNT = 256;
const int VKEY_LBUTTON = 0x01, VKEY_RBUTTON = 0x02, VKEY_MBUTTON = 0x04, VKEY_XBUTTON1 = 0x05, VKEY_XBUTTON2 = 0x06;
const int VKEY_BACK = 0x08, VKEY_TAB = 0x09, VKEY_RETURN = 0x0D;
const int VKEY_SHIFT = 0x10, VKEY_CONTROL = 0x11, VKEY_MENU = 0x12;
const int VKEY_LSHIFT = 0xA0, VKEY_RSHIFT = 0xA1, VKEY_LCONTROL = 0xA2, VKEY_RCONTROL = 0xA3;
const int VKEY_LMENU = 0xA4, VKEY_RMENU = 0xA5;

// Frames a typed key is down, then up before the next one. DYOM's input loop looks
// once every WAIT 10, which is every second frame above 100 FPS, and then waits for
// the key to go up: three frames each way are seen at up to about 200 FPS.
const int TYPE_HOLD_FRAMES = 3;
const int TYPE_GAP_FRAMES = 3;
const size_t TYPE_QUEUE_LIMIT = 1024;

pthread_mutex_t gLock = PTHREAD_MUTEX_INITIALIZER;
bool gPhysical[VK_COUNT];
bool gHeld[VK_COUNT];
// v1.0.3: a tap or a pulse of frames (key_pulse.h)
port_key_pulse::Pulse gPulse[VK_COUNT];
std::string gQueue;
int gTypedKey;
bool gTypedShift;
int gTypedFrames;
int gGapFrames;
// v1.0.3: PortCleoTypeVirtualKeys's queue (virtual keys, not text)
const int FAST_HOLD_FRAMES = 2;
const int FAST_GAP_FRAMES = 1;
std::string gFastQueue;  // one byte a key
int gFastKey;
int gFastFrames;
int gFastGap;

struct Locked {
    Locked() { pthread_mutex_lock(&gLock); }
    ~Locked() { pthread_mutex_unlock(&gLock); }
};

int ScancodeToKey(int code)
{
    if (code >= 4 && code <= 29)
        return 'A' + (code - 4);
    if (code >= 30 && code <= 38)
        return '1' + (code - 30);
    if (code >= 58 && code <= 69)
        return 0x70 + (code - 58);  // F1..F12
    if (code >= 89 && code <= 97)
        return 0x61 + (code - 89);  // numpad 1..9
    switch (code)
    {
    case 39: return '0';
    case 40: return VKEY_RETURN;
    case 41: return 0x1B;  // Escape
    case 42: return VKEY_BACK;
    case 43: return VKEY_TAB;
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
    case 84: return 0x6F;
    case 85: return 0x6A;
    case 86: return 0x6D;
    case 87: return 0x6B;
    case 88: return VKEY_RETURN;
    case 98: return 0x60;
    case 99: return 0x6E;
    case 101: return 0x5D;  // Menu key
    case 224: return VKEY_LCONTROL;
    case 225: return VKEY_LSHIFT;
    case 226: return VKEY_LMENU;
    case 227: return 0x5B;
    case 228: return VKEY_RCONTROL;
    case 229: return VKEY_RSHIFT;
    case 230: return VKEY_RMENU;
    case 231: return 0x5C;
    }
    return 0;
}

// The key and Shift state that type c, or false for a character with no key
bool KeyForChar(char c, int &key, bool &shift)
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
    case '\n': key = VKEY_RETURN; return true;
    case '\b': key = VKEY_BACK; return true;
    case '\t': key = VKEY_TAB; return true;
    }

    // Shift and a digit, as DYOM's input loop reads them (its own layout, not the US
    // one); it is the only script here that takes typed text
    static const char shiftedDigits[] = ")!+?$%:/'(";
    const char *digit = c ? strchr(shiftedDigits, c) : NULL;
    if (digit)
    {
        key = '0' + (int)(digit - shiftedDigits);
        shift = true;
        return true;
    }

    // the US keys for the rest; DYOM reads only ',', '.' and '~' of these
    static const struct { char plain, shifted; int key; } punctuation[] = {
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

unsigned long long NowMs()
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (unsigned long long)now.tv_sec * 1000ULL + (unsigned long long)(now.tv_nsec / 1000000);
}

// frames < 1: a tap (key_pulse.h); else that many frames
void StartPulseLocked(int vk, int frames, unsigned long long now)
{
    if (frames < 1)
        port_key_pulse::StartTap(gPulse[vk], now, gHeld[vk] || gPhysical[vk]);
    else
        port_key_pulse::StartFrames(gPulse[vk], frames);
}

bool DownLocked(int vk)
{
    if (gPhysical[vk])
        return true;
    // v1.0.3: the one up frame between two quick taps of the same key
    if (port_key_pulse::ForcedUp(gPulse[vk]))
        return false;
    if (gHeld[vk] || port_key_pulse::Down(gPulse[vk]))
        return true;
    if (gTypedFrames > 0 && (vk == gTypedKey || (vk == VKEY_SHIFT && gTypedShift)))
        return true;
    if (gFastFrames > 0 && vk == gFastKey)
        return true;
    return false;
}

}  // namespace

extern "C" void PortCleoKeyboardScancode(int scancode, int down)
{
    int vk = ScancodeToKey(scancode);
    if (!vk)
        return;
    Locked lock;
    gPhysical[vk] = down != 0;
}

extern "C" void PortCleoMouseButton(int button, int down)
{
    static const int keys[] = {0, VKEY_LBUTTON, VKEY_MBUTTON, VKEY_RBUTTON, VKEY_XBUTTON1, VKEY_XBUTTON2};
    if (button < 1 || button > 5)
        return;
    Locked lock;
    gPhysical[keys[button]] = down != 0;
}

extern "C" void PortCleoSetVirtualKey(int vk, int down)
{
    if (vk <= 0 || vk >= VK_COUNT)
        return;
    Locked lock;
    gHeld[vk] = down != 0;
}

extern "C" void PortCleoPulseVirtualKey(int vk, int frames)
{
    if (vk <= 0 || vk >= VK_COUNT)
        return;
    Locked lock;
    StartPulseLocked(vk, frames, NowMs());
}

extern "C" void PortCleoPulseKeys(const int *keys, int count, int frames)
{
    if (!keys)
        return;
    unsigned long long now = NowMs();
    // under one lock, so that a script never sees half a combination
    Locked lock;
    for (int i = 0; i < count; i++)
        if (keys[i] > 0 && keys[i] < VK_COUNT)
            StartPulseLocked(keys[i], frames, now);
}

extern "C" void PortCleoTypeVirtualText(const char *text)
{
    if (!text)
        return;
    Locked lock;
    for (; *text && gQueue.size() < TYPE_QUEUE_LIMIT; text++)
    {
        int key;
        bool shift;
        if (KeyForChar(*text, key, shift))
            gQueue += *text;
    }
}

extern "C" void PortCleoTypeVirtualKeys(const int *keys, int count)
{
    if (!keys)
        return;
    Locked lock;
    for (int i = 0; i < count && gFastQueue.size() < TYPE_QUEUE_LIMIT; i++)
        if (keys[i] > 0 && keys[i] < VK_COUNT)
            gFastQueue += (char)(unsigned char)keys[i];
}

extern "C" int PortCleoIsVirtualKeyDown(int vk)
{
    if (vk <= 0 || vk >= VK_COUNT)
        return 0;
    Locked lock;
    bool down = DownLocked(vk);
    // the side-neutral keys are down when either side is
    if (!down && vk == VKEY_SHIFT)
        down = DownLocked(VKEY_LSHIFT) || DownLocked(VKEY_RSHIFT);
    else if (!down && vk == VKEY_CONTROL)
        down = DownLocked(VKEY_LCONTROL) || DownLocked(VKEY_RCONTROL);
    else if (!down && vk == VKEY_MENU)
        down = DownLocked(VKEY_LMENU) || DownLocked(VKEY_RMENU);
    return down ? 1 : 0;
}

extern "C" int PortCleoIsTypingVirtualText()
{
    Locked lock;
    return (!gQueue.empty() || gTypedFrames > 0 || gGapFrames > 0) ? 1 : 0;
}

extern "C" void PortCleoInputAdvance()
{
    unsigned long long now = NowMs();
    Locked lock;
    for (int i = 0; i < VK_COUNT; i++)
        if (port_key_pulse::Active(gPulse[i]))
            port_key_pulse::Advance(gPulse[i], now);

    if (gTypedFrames > 0)
    {
        if (--gTypedFrames == 0)
            gGapFrames = TYPE_GAP_FRAMES;
    }
    else if (gGapFrames > 0)
    {
        gGapFrames--;
    }
    if (gTypedFrames == 0 && gGapFrames == 0 && !gQueue.empty())
    {
        KeyForChar(gQueue[0], gTypedKey, gTypedShift);
        gQueue.erase(0, 1);
        gTypedFrames = TYPE_HOLD_FRAMES;
    }

    if (gFastFrames > 0)
    {
        if (--gFastFrames == 0)
            gFastGap = FAST_GAP_FRAMES;
    }
    else if (gFastGap > 0)
    {
        gFastGap--;
    }
    if (gFastFrames == 0 && gFastGap == 0 && !gFastQueue.empty())
    {
        gFastKey = (unsigned char)gFastQueue[0];
        gFastQueue.erase(0, 1);
        gFastFrames = FAST_HOLD_FRAMES;
    }
}

extern "C" void PortCleoInputRelease()
{
    Locked lock;
    memset(gPhysical, 0, sizeof(gPhysical));
    memset(gHeld, 0, sizeof(gHeld));
    for (int i = 0; i < VK_COUNT; i++)
        gPulse[i] = port_key_pulse::Pulse();
    gQueue.clear();
    gTypedFrames = 0;
    gGapFrames = 0;
    gFastQueue.clear();
    gFastFrames = 0;
    gFastGap = 0;
}

// v1.0.1: cleo_input.h
extern "C" void PortCheatRequest(const char *code);  // src/Game/Control/cheat.cpp (GTA_PORT)
extern "C" int PortIsDyomTyping(void);              // cleo.cpp

extern "C" void PortCleoQueueCheatChar(int c)
{
    char code[2] = {PortCheatCharFor(c, PortIsDyomTyping()), 0};
    if (code[0])
        PortCheatRequest(code);
}
