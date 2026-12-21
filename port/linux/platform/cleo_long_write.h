// Safe streaming write helper for CLEO 0AD8 when given a PC-bridge string pointer (C++98).
// Avoids 512-byte stack truncation on large generated configs like RZL-Trainer.ini (~11 KB).
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace cleo_long_write
{

typedef const void *(*ResolveRoFn)(void *ctx, uint32_t address, uint32_t *length);

struct Result
{
    bool ok;
    bool hitLimit;
    bool unmapped;
    size_t bytesWritten;

    Result() : ok(false), hitLimit(false), unmapped(false), bytesWritten(0) {}
};

inline Result WriteNullTerminatedSpan(FILE *file, ResolveRoFn resolve, void *resolveCtx, uint32_t address,
                                      size_t maxBytes)
{
    Result res;
    if (!file || !resolve || maxBytes == 0)
        return res;

    size_t written = 0;
    while (written < maxBytes)
    {
        size_t rem = maxBytes - written;
        uint32_t chunk = (uint32_t)(rem > 4096u ? 4096u : rem);
        const char *ptr = (const char *)resolve(resolveCtx, address + (uint32_t)written, &chunk);
        if (!ptr || chunk == 0)
        {
            res.unmapped = true;
            res.bytesWritten = written;
            return res;
        }
        const void *nul = memchr(ptr, '\0', chunk);
        size_t toWrite = nul ? (size_t)((const char *)nul - ptr) : (size_t)chunk;
        if (toWrite > 0 && fwrite(ptr, 1, toWrite, file) != toWrite)
        {
            res.bytesWritten = written;
            return res;
        }
        written += toWrite;
        if (nul != NULL)
        {
            res.ok = true;
            res.bytesWritten = written;
            return res;
        }
    }

    res.hitLimit = true;
    res.bytesWritten = written;
    return res;
}

}  // namespace cleo_long_write
