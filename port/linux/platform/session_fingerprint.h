/* v1.1.0 (55) P01 (REG-103): the first line of each port.log session says which build wrote it.
 * v54's logs only said "GTA SA Port 1.0.9" (main.c's PORT_VERSION, never bumped), so a crash from an older install
 * (V2507's rqDeleteTexture at 14:52, whose offset fits no v54 function) could not be told from a v54 one.
 * C (main.c) and C++98 (the host test); no allocation, no libc beyond snprintf. */
#ifndef GTAIND_SESSION_FINGERPRINT_H
#define GTAIND_SESSION_FINGERPRINT_H

#include <stddef.h>
#include <stdio.h>

#define GTAIND_NT_GNU_BUILD_ID 3

/* The GNU build-id in a PT_NOTE segment's bytes (32-bit fields, 4-byte aligned, as both ARM ABIs lay notes out).
 * Returns its length and sets *id, or 0 when the notes are cut short or hold none. */
static size_t GtaIndFindBuildId(const unsigned char *notes, size_t size, const unsigned char **id)
{
    size_t at = 0;
    while (at + 12 <= size) {
        unsigned int namesz = notes[at] | (notes[at + 1] << 8) | (notes[at + 2] << 16) | ((unsigned)notes[at + 3] << 24);
        unsigned int descsz = notes[at + 4] | (notes[at + 5] << 8) | (notes[at + 6] << 16) |
                              ((unsigned)notes[at + 7] << 24);
        unsigned int type = notes[at + 8] | (notes[at + 9] << 8) | (notes[at + 10] << 16) | ((unsigned)notes[at + 11] << 24);
        size_t name = at + 12;
        size_t desc = name + ((namesz + 3u) & ~3u);
        size_t next = desc + ((descsz + 3u) & ~3u);
        if (namesz > size || descsz > size || desc > size || next > size || desc + descsz > size)
            return 0;
        if (type == GTAIND_NT_GNU_BUILD_ID && namesz == 4 && notes[name] == 'G' && notes[name + 1] == 'N' &&
            notes[name + 2] == 'U' && notes[name + 3] == 0 && descsz > 0) {
            *id = notes + desc;
            return descsz;
        }
        if (next <= at)
            return 0;
        at = next;
    }
    return 0;
}

/* "[session] gtaind 1.1.0 (55), build <hex id or unknown>, abi <abi>" into out (always terminated) */
static void GtaIndFormatSession(char *out, size_t size, const char *versionName, int versionCode, const char *abi,
                                const unsigned char *id, size_t idLength)
{
    char hex[2 * 40 + 1];
    size_t i, n = idLength > 40 ? 40 : idLength;
    static const char digits[] = "0123456789abcdef";
    if (!out || size == 0)
        return;
    for (i = 0; i < n; ++i) {
        hex[2 * i] = digits[id[i] >> 4];
        hex[2 * i + 1] = digits[id[i] & 15];
    }
    hex[2 * n] = 0;
    snprintf(out, size, "[session] gtaind %s (%d), build %s, abi %s", versionName ? versionName : "?", versionCode,
             n ? hex : "unknown", abi ? abi : "?");
}

#endif
