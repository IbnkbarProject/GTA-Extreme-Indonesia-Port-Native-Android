// Bounds guards and rate-limited diagnostics for script HUD text and rectangle queues (C++98).
// Prevents silent memory corruption of CTheScripts statics when CLEO scripts exceed
// NUM_INTRO_TEXT_LINES (96) or NUM_INTRO_RECTANGLES (128) in a single frame.
#pragma once

#include "cleo_diag.h"

#include <stddef.h>

namespace script_hud_guard
{

inline bool CanAppendTextLine(unsigned currentCount, unsigned capacity, const char *scriptName, const char *cmdName)
{
    if (currentCount < capacity)
        return true;
    cleo_diag::GlobalOnce().Note("[cleo-render] ", cmdName ? cmdName : "text_queue",
                                 "text queue full (%u/%u) on %s (script=%s); dropping excess draw",
                                 currentCount, capacity, cmdName ? cmdName : "?",
                                 scriptName && scriptName[0] ? scriptName : "?");
    return false;
}

inline bool CanEditPendingTextLine(unsigned currentCount, unsigned capacity, const char *scriptName,
                                   const char *cmdName)
{
    if (currentCount < capacity)
        return true;
    cleo_diag::GlobalOnce().Note("[cleo-render] ", cmdName ? cmdName : "text_attr",
                                 "text queue full (%u/%u) on %s (script=%s); skipping attribute",
                                 currentCount, capacity, cmdName ? cmdName : "?",
                                 scriptName && scriptName[0] ? scriptName : "?");
    return false;
}

inline bool CanAppendRectangle(unsigned currentCount, unsigned capacity, const char *scriptName, const char *cmdName)
{
    if (currentCount < capacity)
        return true;
    cleo_diag::GlobalOnce().Note("[cleo-render] ", cmdName ? cmdName : "rect_queue",
                                 "rect/sprite queue full (%u/%u) on %s (script=%s); dropping excess draw",
                                 currentCount, capacity, cmdName ? cmdName : "?",
                                 scriptName && scriptName[0] ? scriptName : "?");
    return false;
}

inline unsigned ClampLineIndex(unsigned currentCount, unsigned capacity)
{
    if (capacity == 0)
        return 0;
    return currentCount < capacity ? currentCount : (capacity - 1);
}

}  // namespace script_hud_guard
