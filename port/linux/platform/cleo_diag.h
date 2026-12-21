// Rate-limited, low-overhead diagnostics for CLEO runtime, script HUD queues,
// PC memory bridge, script text formatting, and CLEO keyboard/touch input (C++98).
#pragma once

#include "port_log.h"

#include <stdarg.h>
#include <stdio.h>

#include <set>
#include <string>

namespace cleo_diag
{

enum { kMaxDedupKeys = 128 };

class OnceLog
{
public:
    OnceLog() : mCapReached(false) {}

    void Clear()
    {
        mSeen.clear();
        mCapReached = false;
    }

    size_t Count() const { return mSeen.size(); }

    bool Note(const char *tag, const char *key, const char *format, ...)
    {
        if (!tag || !key || !format)
            return false;
        std::string fullKey(tag);
        fullKey += '|';
        fullKey += key;
        if (mSeen.find(fullKey) != mSeen.end())
            return false;
        if (mSeen.size() >= (size_t)kMaxDedupKeys)
        {
            if (!mCapReached)
            {
                mCapReached = true;
                PortLogf("[cleo-runtime] ", "diagnostic budget reached (%d unique events); further notes suppressed",
                         (int)kMaxDedupKeys);
            }
            return false;
        }
        mSeen.insert(fullKey);

        va_list args;
        va_start(args, format);
        PortLogv(tag, format, args);
        va_end(args);
        return true;
    }

private:
    std::set<std::string> mSeen;
    bool mCapReached;
};

inline OnceLog &GlobalOnce()
{
    static OnceLog gLog;
    return gLog;
}

}  // namespace cleo_diag
