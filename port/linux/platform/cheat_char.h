// v1.0.1: a letter or digit the Android overlay's QWERTY typed, for PC's cheat string (CCheat::m_CheatString). On PC a
// typed key reaches it through the keyboard; on Android the toolbar's keys are CLEO's virtual keys only, so a script's
// 0ADC test_cheat ("DBALL", "GKD") never saw them. No game headers: host-testable.
#pragma once

// c as the cheat string takes it (A-Z, 0-9, upper case), or 0 when it isn't one or DYOM is taking a text (the letters
// are the mission's name then, not a cheat)
static inline char PortCheatCharFor(int c, int dyomTyping)
{
    if (dyomTyping)
        return 0;
    if (c >= 'a' && c <= 'z')
        return (char)(c - 'a' + 'A');
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
        return (char)c;
    return 0;
}
