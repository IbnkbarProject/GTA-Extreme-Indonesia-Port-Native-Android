// v1.0.4 (v54): the model info stores' rules (ModelInfo.cpp's Add*Model, FileLoader_overlay.cpp's IDE readers).
// Standard C++98 only, no game header: host-tested.
//
// CStore::GetNextItem has no bound. GTA IND v7.1's own data leaves 1 damageable-object slot of 70, 14 atomic of
// 14000, 3 clump of 92 and 1 weapon of 51, and a mod's IDE (port_24117RN76O_v53.log, Immersive Weapons Pack's
// wpanims.ide) asked for weapon model 52: the item past the array is the next store's head, Init's virtual call read
// the clump store's count as a vtable and crashed (fault 0x91 = 89 clumps + 0x38). Each Add*Model now checks the id,
// the store's room and an id defined before:
//   - the same kind again: PC's "the last definition wins", in the item it already has (no slot used), while the IDE
//     files are read and the model has nothing loaded;
//   - another kind: refused, the first definition stays. PC took a new item and left the old one in its store, still
//     run by ShutDown and owning what it had: no proof yet that dropping it is safe, so it is not done;
//   - a full store or an id outside the table: refused with the IDE file and line, never past the array.
// The IDE lines are checked before PC's sscanf: a name longer than its buffer, a missing field, a number that
// overflows or a NaN/infinite distance refuses the line (nothing is cut short or shifted).
#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

// <limits.h>'s values, here: the port's own platform/limits.h (the limit adjuster) shadows it where platform/ is an
// include folder. int is 32 bits on every target; long is the target's own (32 bits on ARMv7, 64 on arm64)
#define PORT_INT_MAX 2147483647L
#define PORT_INT_MIN (-PORT_INT_MAX - 1L)
#define PORT_LONG_MAX ((long)(~0UL >> 1))
#define PORT_LONG_MIN (-PORT_LONG_MAX - 1L)

enum PortModelKind
{
    PORT_MK_NONE = 0,   // no model info at the id
    PORT_MK_ATOMIC,
    PORT_MK_DAMAGE,
    PORT_MK_LOD_ATOMIC,
    PORT_MK_TIME,
    PORT_MK_LOD_TIME,
    PORT_MK_WEAPON,
    PORT_MK_CLUMP,
    PORT_MK_VEHICLE,
    PORT_MK_PED,
    PORT_MK_UNKNOWN,    // a model info no Add*Model made (its kind is not known)
    PORT_MK_COUNT
};

inline const char *PortModelKindName(int kind)
{
    static const char *const names[PORT_MK_COUNT] = {"none",   "atomic", "damageable", "lod atomic", "time",
                                                     "lod time", "weapon", "clump",      "vehicle",    "ped",
                                                     "unknown"};
    return kind >= 0 && kind < PORT_MK_COUNT ? names[kind] : "?";
}

// the clump family: their m_animFileIndex holds a name (new char[]) until ConvertAnimFileIndex
inline bool PortModelKindHasAnimName(int kind)
{
    return kind == PORT_MK_WEAPON || kind == PORT_MK_CLUMP || kind == PORT_MK_VEHICLE || kind == PORT_MK_PED;
}

inline bool PortValidModelId(long id, long numIds)
{
    return id >= 0 && id < numIds;
}

enum PortStoreDecision
{
    PORT_SD_ALLOC_NEW,
    PORT_SD_REUSE_SAME_KIND,
    PORT_SD_REJECT_INVALID_ID,
    PORT_SD_REJECT_FULL,
    PORT_SD_REJECT_TYPE_CONFLICT,
    PORT_SD_REJECT_LIVE
};

inline const char *PortStoreDecisionName(PortStoreDecision d)
{
    switch (d)
    {
    case PORT_SD_ALLOC_NEW:
        return "new";
    case PORT_SD_REUSE_SAME_KIND:
        return "defined again (the last definition wins)";
    case PORT_SD_REJECT_INVALID_ID:
        return "id outside the model table";
    case PORT_SD_REJECT_FULL:
        return "store full";
    case PORT_SD_REJECT_TYPE_CONFLICT:
        return "id already defined as another kind";
    case PORT_SD_REJECT_LIVE:
        return "id already defined and in use";
    }
    return "?";
}

// what is known of the model info already at the id
struct PortExistingModel
{
    int kind;           // PORT_MK_NONE when there is none
    bool hasRwObject;   // a model loaded (a MODELFILE line, a stream)
    int refs;
    bool ownsColModel;  // a collision model of its own (a COLFILE read before): Init would drop it
};

// reuseAllowed: the IDE files are still being read (no anim name converted, nothing instanced)
inline PortStoreDecision PortStoreDecide(long id, long numIds, const PortExistingModel &existing, int wantedKind,
                                         long used, long cap, bool reuseAllowed)
{
    if (!PortValidModelId(id, numIds))
        return PORT_SD_REJECT_INVALID_ID;
    if (existing.kind != PORT_MK_NONE)
    {
        if (existing.kind != wantedKind)
            return PORT_SD_REJECT_TYPE_CONFLICT;
        if (!reuseAllowed || existing.hasRwObject || existing.refs != 0 || existing.ownsColModel)
            return PORT_SD_REJECT_LIVE;
        return PORT_SD_REUSE_SAME_KIND;
    }
    if (used < 0 || used >= cap)
        return PORT_SD_REJECT_FULL;
    return PORT_SD_ALLOC_NEW;
}

// the anim name a reuse frees: only before the conversion, only a clump family's, only a real pointer (-1: none).
// The caller sets the field to -1 right after, so the same pointer is never freed twice
inline bool PortReuseFreesAnimName(int kind, bool namesConverted, intptr_t animField)
{
    return !namesConverted && PortModelKindHasAnimName(kind) && animField != (intptr_t)-1 && animField != 0;
}

// ---- per-store counters (fixed size, no heap) ----
struct PortStoreCounters
{
    unsigned allocated[PORT_MK_COUNT];
    unsigned redefined[PORT_MK_COUNT];
    unsigned rejected[PORT_MK_COUNT];
    unsigned conflicts[PORT_MK_COUNT];
    unsigned malformed;
    unsigned logged;

    void Reset() { memset(this, 0, sizeof(*this)); }
};

#define PORT_STORE_LOG_LIMIT 24

// a diagnostic line is logged for the first PORT_STORE_LOG_LIMIT events, then a single "no more" line
inline bool PortStoreRateLimit(unsigned *logged, bool *last)
{
    if (*logged >= PORT_STORE_LOG_LIMIT)
    {
        *last = false;
        return false;
    }
    (*logged)++;
    *last = *logged == PORT_STORE_LOG_LIMIT;
    return true;
}

// ---- IDE lines (LoadLine has turned commas and control characters into spaces) ----
struct PortIdeTok
{
    const char *s;
    int len;
};

// the line's tokens, at most max kept; returns how many there are in all
inline int PortIdeSplit(const char *line, PortIdeTok *toks, int max)
{
    int n = 0;
    const char *p = line;
    while (*p)
    {
        while (*p == ' ' || *p == '\t')
            p++;
        if (!*p)
            break;
        const char *start = p;
        while (*p && *p != ' ' && *p != '\t')
            p++;
        if (n < max)
        {
            toks[n].s = start;
            toks[n].len = (int)(p - start);
        }
        n++;
    }
    return n;
}

// a decimal integer (an optional sign, digits only) within [minV, maxV]
inline bool PortStrictInt(const char *s, int len, long minV, long maxV, long *out)
{
    if (len <= 0 || len > 20)
        return false;
    int i = 0;
    bool neg = false;
    if (s[0] == '-' || s[0] == '+')
    {
        neg = s[0] == '-';
        i = 1;
        if (len == 1)
            return false;
    }
    // unsigned long, checked before each step (C++98 has no long long): long's own range, 32 bits on ARMv7
    const unsigned long limit = neg ? (unsigned long)PORT_LONG_MAX + 1UL : (unsigned long)PORT_LONG_MAX;
    unsigned long v = 0;
    for (; i < len; i++)
    {
        if (s[i] < '0' || s[i] > '9')
            return false;
        unsigned long digit = (unsigned long)(s[i] - '0');
        if (v > (limit - digit) / 10)
            return false;  // the next digit would overflow
        v = v * 10 + digit;
    }
    long value = neg ? (v == (unsigned long)PORT_LONG_MAX + 1UL ? PORT_LONG_MIN : -(long)v) : (long)v;
    if (value < minV || value > maxV)
        return false;
    if (out)
        *out = value;
    return true;
}

// a number sscanf's %d takes without overflow (an int; flags in hex or past INT_MAX are PC's wrap, refused here)
inline bool PortIdeIntToken(const PortIdeTok &t)
{
    return PortStrictInt(t.s, t.len, PORT_INT_MIN, PORT_INT_MAX, 0);
}

// a finite float sscanf's %f would read in full
inline bool PortIdeFloatToken(const PortIdeTok &t, float *out)
{
    char buf[40];
    if (t.len <= 0 || t.len >= (int)sizeof(buf))
        return false;
    memcpy(buf, t.s, t.len);
    buf[t.len] = '\0';
    char *end = 0;
    double d = strtod(buf, &end);
    if (end == buf || *end != '\0')
        return false;
    // NaN fails both, infinities and values past float's range are refused
    if (!(d == d) || d > 3.0e38 || d < -3.0e38)
        return false;
    if (out)
        *out = (float)d;
    return true;
}

// a field's expected shape: a string for a buffer of size bytes (with its '\0'), an int, or a float
enum PortIdeField
{
    PORT_IDE_STR = 1,
    PORT_IDE_INT = 2,
    PORT_IDE_FLOAT = 3,
    PORT_IDE_HEX = 4,  // sscanf's %x into a uint32: hex digits, an optional 0x, at most 8 digits
    PORT_IDE_ANY = 5   // not checked
};

inline bool PortIdeHexToken(const PortIdeTok &t)
{
    int i = 0;
    if (t.len >= 2 && t.s[0] == '0' && (t.s[1] == 'x' || t.s[1] == 'X'))
        i = 2;
    if (t.len - i <= 0 || t.len - i > 8)
        return false;
    for (; i < t.len; i++)
    {
        char c = t.s[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
            return false;
    }
    return true;
}

struct PortIdeSpec
{
    int field;  // PortIdeField
    int size;   // PORT_IDE_STR: the buffer's size
};

#define PORT_IDE_MAX_TOKENS 16

// the first n fields of the line against spec. why gets the reason when it fails
inline bool PortIdeCheck(const char *line, const PortIdeSpec *spec, int n, long numIds, const char **why)
{
    PortIdeTok toks[PORT_IDE_MAX_TOKENS];
    int count = PortIdeSplit(line, toks, PORT_IDE_MAX_TOKENS);
    if (n > PORT_IDE_MAX_TOKENS)
        n = PORT_IDE_MAX_TOKENS;
    if (count < n)
    {
        *why = "too few fields";
        return false;
    }
    for (int k = 0; k < n; k++)
    {
        const PortIdeTok &t = toks[k];
        switch (spec[k].field)
        {
        case PORT_IDE_STR:
            if (t.len >= spec[k].size)
            {
                *why = "a name longer than its buffer";
                return false;
            }
            break;
        case PORT_IDE_INT:
            if (k == 0)
            {
                if (!PortStrictInt(t.s, t.len, 0, numIds - 1, 0))
                {
                    *why = "a model id that is no number in the model table";
                    return false;
                }
            }
            else if (!PortIdeIntToken(t))
            {
                *why = "a field that is no integer (or overflows)";
                return false;
            }
            break;
        case PORT_IDE_FLOAT:
            if (!PortIdeFloatToken(t, 0))
            {
                *why = "a distance that is no finite number";
                return false;
            }
            break;
        case PORT_IDE_HEX:
            if (!PortIdeHexToken(t))
            {
                *why = "a field that is no hex number (or overflows)";
                return false;
            }
            break;
        }
    }
    return true;
}

// optional fields after the first n: each one present must have its shape (sscanf would shift the others)
inline bool PortIdeCheckOptional(const char *line, const PortIdeSpec *spec, int from, int to, const char **why)
{
    PortIdeTok toks[PORT_IDE_MAX_TOKENS];
    int count = PortIdeSplit(line, toks, PORT_IDE_MAX_TOKENS);
    for (int k = from; k < to && k < count && k < PORT_IDE_MAX_TOKENS; k++)
    {
        bool ok = true;
        switch (spec[k].field)
        {
        case PORT_IDE_STR:
            ok = toks[k].len < spec[k].size;
            break;
        case PORT_IDE_INT:
            ok = PortIdeIntToken(toks[k]);
            break;
        case PORT_IDE_FLOAT:
            ok = PortIdeFloatToken(toks[k], 0);
            break;
        case PORT_IDE_HEX:
            ok = PortIdeHexToken(toks[k]);
            break;
        }
        if (!ok)
        {
            *why = "an optional field of the wrong shape";
            return false;
        }
    }
    return true;
}

// an objs (extraInts 0) or tobj (extraInts 2: timeOn, timeOff) line, as LoadObject's and LoadTimeObject's two sscanf
// forms read it: "id name txd lodDist flags [on off]" with lodDist >= 4, or "id name txd numberLod d1..dn flags
// [on off]" with numberLod 1 to 3. nameSize is the name buffers' size. PC needs only the first four fields (its second
// sscanf's); a field after them that a line leaves out keeps the value the loaders give it before reading (GTA EI's
// procobj.ide has "893, Elmredsm_PO, bsor_tree_prc, 59," and dynamic2.ide "1489, ..., 1, 0", both PC's), so a field
// is checked only where it is there: a finite number for a distance, an integer that fits for the rest
inline bool PortIdeCheckObjs(const char *line, int extraInts, int nameSize, long numIds, const char **why)
{
    PortIdeTok toks[PORT_IDE_MAX_TOKENS];
    int count = PortIdeSplit(line, toks, PORT_IDE_MAX_TOKENS);
    if (count < 4)
    {
        *why = "too few fields";
        return false;
    }
    if (!PortStrictInt(toks[0].s, toks[0].len, 0, numIds - 1, 0))
    {
        *why = "a model id that is no number in the model table";
        return false;
    }
    if (toks[1].len >= nameSize || toks[2].len >= nameSize)
    {
        *why = "a name longer than its buffer";
        return false;
    }
    float lod;
    if (!PortIdeFloatToken(toks[3], &lod))
    {
        *why = "a draw distance that is no finite number";
        return false;
    }
    // the second form: a count of LOD distances (a draw distance under 4 that is 1, 2 or 3)
    int numberLod = 0;
    if (lod < 4.0f && lod >= 1.0f)
    {
        long n;
        if (!PortStrictInt(toks[3].s, toks[3].len, 1, 3, &n))
        {
            // PC's %d would read its whole part as the count and its fraction as the first distance
            *why = "a draw distance under 4 that is no LOD count of 1 to 3";
            return false;
        }
        numberLod = (int)n;
    }
    // the rest, where the line has them: numberLod distances, then flags and extraInts integers. With no count (the
    // first form, or a count PC's switch has no case for) they are flags and the extras
    int end = 4 + numberLod + 1 + extraInts;
    for (int k = 4; k < count && k < end; k++)
    {
        if (k < 4 + numberLod)
        {
            if (!PortIdeFloatToken(toks[k], 0))
            {
                *why = "a draw distance that is no finite number";
                return false;
            }
        }
        else if (!PortIdeIntToken(toks[k]))
        {
            *why = "a field that is no integer (or overflows)";
            return false;
        }
    }
    return true;
}

// the n-th token's integer (after PortIdeCheck), or def
inline long PortIdeIntAt(const char *line, int k, long def)
{
    PortIdeTok toks[PORT_IDE_MAX_TOKENS];
    int count = PortIdeSplit(line, toks, PORT_IDE_MAX_TOKENS);
    long v;
    if (k >= count || k >= PORT_IDE_MAX_TOKENS || !PortStrictInt(toks[k].s, toks[k].len, PORT_LONG_MIN / 2, PORT_LONG_MAX / 2, &v))
        return def;
    return v;
}

inline int PortIdeTokenCount(const char *line)
{
    PortIdeTok toks[1];
    return PortIdeSplit(line, toks, 0);
}
