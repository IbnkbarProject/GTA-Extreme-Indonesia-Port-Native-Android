// A log line that is on disk before the caller's next instruction. On Android stderr is a pipe that a thread copies
// to port.log (main.c), so the last lines before a crash die with the process: these are written to port.log by the
// calling thread instead. Elsewhere they go to stderr. No game headers: host-testable.
#pragma once

#include <stdarg.h>
#include <stdio.h>

#if defined(__ANDROID__)
extern "C" void PortLogLine(const char *text, int length);  // port/android/app/src/main/cpp/main.c
#endif

// "<prefix><message>\n", cut at 1023 bytes
static inline void PortLogv(const char *prefix, const char *format, va_list args)
{
    char line[1024];
    int length = snprintf(line, sizeof(line) - 1, "%s", prefix);
    if (length < 0 || length > (int)sizeof(line) - 2)
        length = (int)sizeof(line) - 2;
    int more = vsnprintf(line + length, sizeof(line) - 1 - (size_t)length, format, args);
    if (more > 0)
        length += more;
    if (length > (int)sizeof(line) - 2)
        length = (int)sizeof(line) - 2;
    line[length++] = '\n';
    line[length] = 0;
#if defined(__ANDROID__)
    PortLogLine(line, length);
#else
    fputs(line, stderr);
    fflush(stderr);
#endif
}

static inline void PortLogf(const char *prefix, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    PortLogv(prefix, format, args);
    va_end(args);
}
