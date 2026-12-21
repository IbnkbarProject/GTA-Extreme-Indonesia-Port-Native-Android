#pragma once
// POOL starts the mission. POOL2 is the actual two-player game.
inline bool PortPoolPlayer(const char *s)
{
    if (!s) return false;
    for (int i=0; i<5; ++i) {
        char c = s[i];
        if (c >= 'a' && c <= 'z') c -= 'a'-'A';
        if (c != "POOL2"[i]) return false;
    }
    return !s[5];
}
inline int PortPoolButtonForKey(int vk)
{
    switch (vk) {
    case 0x10: case 0xA0: return 14; // Shift adds to the wager (Square)
    case 0x60: return 17; // keypad zero subtracts (Circle)
    case 0x20: return 16; // Space accepts (Cross)
    case 0x0D: return 15; // Enter, Triangle
    default: return -1;
    }
}
extern "C" bool PortPoolControlsActive();
