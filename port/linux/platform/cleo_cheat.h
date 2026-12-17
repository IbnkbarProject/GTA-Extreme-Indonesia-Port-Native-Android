// CLEO's 0ADC (test cheat): was this word just typed? The game keeps the typed
// characters in CCheat::m_CheatString with the newest first. Standard C++ only.
#pragma once

#include <ctype.h>
#include <string.h>

// As CLEO: true once when the newest characters spell the word, and the typed
// string is then emptied, so that one typing answers one time.
inline bool CleoTestCheat(char *typed, const char *word)
{
    size_t length = strlen(word);
    if (!typed || !length)
        return false;
    for (size_t i = 0; i < length; i++)
        if (toupper((unsigned char)typed[i]) != toupper((unsigned char)word[length - 1 - i]))
            return false;
    typed[0] = 0;
    return true;
}
