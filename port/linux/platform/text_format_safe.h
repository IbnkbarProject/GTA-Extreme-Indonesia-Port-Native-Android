// Safe capacity-bounded GXT/ASCII string formatting helpers (C++98).
// Prevents buffer overflows on extreme Int32 values (e.g. INT_MIN / 0x80000000)
// and unbounded placeholder/key expansions in CMessages / CHud::DrawScriptText.
#pragma once

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace text_format_safe
{

typedef void (*AsciiToGxtFn)(const char *ascii, char *gxt, size_t gxtCap);

struct Outcome
{
    bool truncated;
    bool extremeNumber;
    bool malformedPlaceholder;
    int placeholdersReplaced;

    Outcome()
        : truncated(false), extremeNumber(false), malformedPlaceholder(false), placeholdersReplaced(0)
    {
    }
};

inline void CopyAsciiToGxt(const char *ascii, char *gxt, size_t gxtCap, AsciiToGxtFn convert)
{
    if (!gxt || gxtCap == 0)
        return;
    gxt[0] = '\0';
    if (!ascii)
        return;
    if (convert)
    {
        convert(ascii, gxt, gxtCap);
        gxt[gxtCap - 1] = '\0';
        return;
    }
    size_t i = 0;
    while (ascii[i] != '\0' && i + 1 < gxtCap)
    {
        gxt[i] = ascii[i];
        i++;
    }
    gxt[i] = '\0';
}

inline size_t FormatInt32(int32_t value, char *gxtOut, size_t gxtCap, AsciiToGxtFn convert)
{
    char ascii[16];
    snprintf(ascii, sizeof(ascii), "%ld", (long)value);
    ascii[sizeof(ascii) - 1] = '\0';
    CopyAsciiToGxt(ascii, gxtOut, gxtCap, convert);
    return strlen(gxtOut);
}

inline size_t InsertNumbers(const char *src, const int32_t numbers[6], char *dst, size_t dstCap,
                            AsciiToGxtFn convert = NULL, Outcome *outcome = NULL)
{
    Outcome local;
    if (!dst || dstCap == 0)
    {
        if (outcome)
            *outcome = local;
        return 0;
    }
    dst[0] = '\0';
    if (!src)
    {
        if (outcome)
            *outcome = local;
        return 0;
    }

    size_t out = 0;
    size_t i = 0;
    int used = 0;
    char gxtNum[16];

    while (src[i] != '\0')
    {
        if (src[i] == '~' && src[i + 1] == '1' && src[i + 2] == '~')
        {
            int idx = used < 6 ? used : 5;
            int32_t val = numbers ? numbers[idx] : 0;
            if (val == (-2147483647 - 1))
                local.extremeNumber = true;

            size_t nlen = FormatInt32(val, gxtNum, sizeof(gxtNum), convert);
            used++;
            local.placeholdersReplaced++;
            i += 3;

            for (size_t k = 0; k < nlen; k++)
            {
                if (out + 1 >= dstCap)
                {
                    local.truncated = true;
                    break;
                }
                dst[out++] = gxtNum[k];
            }
            if (local.truncated)
                break;
        }
        else
        {
            if (src[i] == '~')
            {
                // Detect dangling trailing tilde or incomplete "~1" without closing tilde
                if (src[i + 1] == '\0' || (src[i + 1] == '1' && src[i + 2] == '\0'))
                    local.malformedPlaceholder = true;
            }
            if (out + 1 >= dstCap)
            {
                local.truncated = true;
                break;
            }
            dst[out++] = src[i++];
        }
    }

    dst[out] = '\0';
    if (outcome)
        *outcome = local;
    return out;
}

inline size_t InsertNumbers6(const char *src, int32_t n1, int32_t n2, int32_t n3, int32_t n4, int32_t n5,
                             int32_t n6, char *dst, size_t dstCap, AsciiToGxtFn convert = NULL,
                             Outcome *outcome = NULL)
{
    int32_t nums[6];
    nums[0] = n1;
    nums[1] = n2;
    nums[2] = n3;
    nums[3] = n4;
    nums[4] = n5;
    nums[5] = n6;
    return InsertNumbers(src, nums, dst, dstCap, convert, outcome);
}

inline size_t InsertSubstring(char *big, size_t bigCap, const char *smallStr, Outcome *outcome = NULL)
{
    Outcome local;
    if (!big || bigCap == 0 || !smallStr)
    {
        if (outcome)
            *outcome = local;
        return 0;
    }

    enum { kStackCap = 1024 };
    char scratch[kStackCap];
    size_t effCap = bigCap < (size_t)kStackCap ? bigCap : (size_t)kStackCap;
    if (bigCap > (size_t)kStackCap)
        local.truncated = true;

    size_t smallLen = strlen(smallStr);
    size_t i = 0;
    size_t out = 0;
    while (big[i] != '\0')
    {
        if (big[i] == '~' && big[i + 1] == 'a' && big[i + 2] == '~')
        {
            i += 3;
            for (size_t k = 0; k < smallLen; k++)
            {
                if (out + 1 >= effCap)
                {
                    local.truncated = true;
                    break;
                }
                scratch[out++] = smallStr[k];
            }
            if (local.truncated)
                break;
        }
        else
        {
            if (out + 1 >= effCap)
            {
                local.truncated = true;
                break;
            }
            scratch[out++] = big[i++];
        }
    }
    scratch[out] = '\0';

    memcpy(big, scratch, out);
    memset(big + out, 0, bigCap - out);
    if (outcome)
        *outcome = local;
    return out;
}

inline bool GxtEqAsciiN(const char *s, const char *ascii, size_t len)
{
    for (size_t i = 0; i < len; i++)
    {
        if (s[i] == '\0' || s[i] != ascii[i])
            return false;
    }
    return true;
}

template <typename KeyFn>
inline size_t InsertControlKeys(char *text, size_t textCap, int actionCount, KeyFn lookupKey,
                                Outcome *outcome = NULL)
{
    Outcome local;
    if (!text || textCap == 0)
    {
        if (outcome)
            *outcome = local;
        return 0;
    }

    enum { kStackCap = 1024 };
    char scratch[kStackCap];
    size_t effCap = textCap < (size_t)kStackCap ? textCap : (size_t)kStackCap;
    if (textCap > (size_t)kStackCap)
        local.truncated = true;

    size_t srcLen = 0;
    while (srcLen + 1 < textCap && text[srcLen] != '\0')
        srcLen++;

    size_t i = 0;
    size_t out = 0;
    char keyBuf[256];

    while (i < srcLen)
    {
        if (i + 3 < srcLen && text[i] == '~' && text[i + 1] == 'k' && text[i + 2] == '~')
        {
            size_t actionStart = i + 4;
            if (actionStart >= srcLen)
            {
                local.malformedPlaceholder = true;
                if (out + 1 >= effCap)
                {
                    local.truncated = true;
                    break;
                }
                scratch[out++] = text[i++];
                continue;
            }
            bool found = false;
            for (int action = 0; action < actionCount && !found; action++)
            {
                keyBuf[0] = '\0';
                const char *actionName = lookupKey.Name(action);
                if (!actionName || !actionName[0])
                    continue;
                size_t nameLen = strlen(actionName);
                if (actionStart + nameLen < srcLen && GxtEqAsciiN(&text[actionStart], actionName, nameLen) &&
                    text[actionStart + nameLen] == '~')
                {
                    found = true;
                    lookupKey.Format(action, keyBuf, sizeof(keyBuf));
                    keyBuf[sizeof(keyBuf) - 1] = '\0';
                    i = actionStart + nameLen + 1;
                    for (size_t k = 0; keyBuf[k] != '\0'; k++)
                    {
                        if (out + 1 >= effCap)
                        {
                            local.truncated = true;
                            break;
                        }
                        scratch[out++] = keyBuf[k];
                    }
                }
            }
            if (!found)
            {
                // Preserve unmatched ~k~... literally without out-of-bounds reads
                local.malformedPlaceholder = true;
                if (out + 1 >= effCap)
                {
                    local.truncated = true;
                    break;
                }
                scratch[out++] = text[i++];
            }
            if (local.truncated)
                break;
        }
        else
        {
            if (text[i] == '~' && i + 2 < srcLen && text[i + 1] == 'k' && text[i + 2] == '~')
                local.malformedPlaceholder = true;
            if (out + 1 >= effCap)
            {
                local.truncated = true;
                break;
            }
            scratch[out++] = text[i++];
        }
    }
    scratch[out] = '\0';
    memcpy(text, scratch, out);
    memset(text + out, 0, textCap - out);
    if (outcome)
        *outcome = local;
    return out;
}

inline int CutStringBounded(int charNum, char *inStr, char **cutStrings, int maxCutStrings)
{
    if (!inStr || !cutStrings || maxCutStrings <= 0 || charNum <= 0)
        return 0;
    int numStrings = 0;
    int pos = 0;
    int totalLength = (int)strlen(inStr);
    while (pos < totalLength && numStrings < maxCutStrings)
    {
        int start = pos;
        cutStrings[numStrings] = &inStr[start];
        numStrings++;
        if (pos + charNum < totalLength)
        {
            pos += charNum;
            while (pos > start && inStr[pos] != ' ')
                pos--;
            if (pos > start)
            {
                inStr[pos] = '\0';
                pos++;
            }
            else
            {
                // Word longer than charNum: advance cleanly without walking before start
                pos = start + charNum;
            }
        }
        else
        {
            pos = totalLength;
        }
    }
    return numStrings;
}

}  // namespace text_format_safe
