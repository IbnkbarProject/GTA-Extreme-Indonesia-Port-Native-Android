// v1.0.3 (v53): CLEO 0AB2's return values (cleo.cpp, case 0x0AB2), C++98 with no game headers for the host tests.
//
// 0AB2 "ret N v1 .. vN" ran CollectParameters(1) N times. That one always writes ScriptParams[0] (script.cpp:1015), so
// every value overwrote the one before and the caller got (vN, junk, junk): DBALL Z's GOKU.GOKU raycast
// (0AB2: ret 3 0@ 1@ 2@ at 0x2BD0D, called by Kamehameha, Final Kamehameha, Energy Wave, Galick Gun and Final Flash)
// gave (Z, ?, ?), and the explosion (0565), the impact effect (064B), the ped hit (00FE) and the car damage
// (01AF / 0224 / 020B) landed at random coordinates. Here each value is kept in its own slot, and the caller's
// output list (a terminated operand list after 0AB1's arguments) takes as many as it has room for, never past its 0.
//
// IO is the script, through four calls:
//   int NextType()          the operand type byte under the PC (not consumed)
//   Int CollectOne()        reads one number operand (types 1-8) and returns it
//   void SkipOne()          steps over any one operand (a text one too)
//   void StoreOne(Int v)    writes v to the variable operand under the PC and steps over it
#ifndef PORT_SCM_RETURN_H
#define PORT_SCM_RETURN_H

namespace port_scm_return {

static const int kMaxValues = 32;
// commands.h's ARGLIST_* (cleo.cpp checks they still are): 0 ends a list, 1-8 are numbers, 2/3/7/8 are variables
static const int kArgEnd = 0;
static const int kArgValue = 1, kArgGlobal = 2, kArgLocal = 3, kArgValue8 = 4, kArgValue16 = 5, kArgFloat = 6,
                 kArgGlobalArray = 7, kArgLocalArray = 8;

inline int ClampCount(int count)
{
    return count < 0 ? 0 : count > kMaxValues ? kMaxValues : count;
}

inline bool IsNumber(int type)
{
    return type >= kArgValue && type <= kArgLocalArray;
}

inline bool IsVariable(int type)
{
    return type == kArgGlobal || type == kArgLocal || type == kArgGlobalArray || type == kArgLocalArray;
}

/**
 * 0AB2's own values, each into results[i]. Stops at the list's 0 without reading it (a "ret 3" with two values
 * written), a text operand is stepped over and returns 0. Returns how many were read.
 */
template <class IO, class Int>
int CollectReturns(IO &io, int count, Int *results)
{
    count = ClampCount(count);
    int n = 0;
    while (n < count)
    {
        int type = io.NextType();
        if (type == kArgEnd)
            break;
        if (IsNumber(type))
        {
            results[n] = io.CollectOne();
        }
        else
        {
            io.SkipOne();
            results[n] = 0;
        }
        n++;
    }
    return n;
}

/**
 * The caller's output variables, one value each, while the list has one and there are values left: returns how
 * many were written. A slot that is no variable (a constant, a text) is stepped over and takes nothing. The caller
 * skips the rest of the list and its 0 itself (cleo.cpp's SkipParametersToEnd).
 */
template <class IO, class Int>
int StoreReturns(IO &io, const Int *values, int count)
{
    count = ClampCount(count);
    int stored = 0;
    for (int i = 0; i < count; i++)
    {
        int type = io.NextType();
        if (type == kArgEnd)
            break;
        if (IsVariable(type))
        {
            io.StoreOne(values[i]);
            stored++;
        }
        else
        {
            io.SkipOne();
        }
    }
    return stored;
}

} // namespace port_scm_return

#endif
