// See cleo_input.h.
#include "cleo_input.h"
#include "cheat_char.h"
#include "key_state.h"
#include "input_trace.h"  // v1.1.0 (56) P04: the opt-in input trace

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

namespace {

// v1.1.0 (56) P01: the whole state is key_state.h's (owners, taps, typed text, the per-script latch), host-tested;
// this file holds one under a lock and gives it the clock
pthread_mutex_t gLock = PTHREAD_MUTEX_INITIALIZER;
key_state::Keys gKeys;

struct Locked {
    Locked() { pthread_mutex_lock(&gLock); }
    ~Locked() { pthread_mutex_unlock(&gLock); }
};

unsigned long long NowMs()
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (unsigned long long)now.tv_sec * 1000ULL + (unsigned long long)(now.tv_nsec / 1000000);
}

// v1.1.0 (56) P04: launcher.conf input_trace=1 (main.c: GTASA_PORT_INPUT_TRACE), read once; OFF by default
input_trace::Trace gTrace;
int gTraceState = -1;  // under gLock: -1 not read yet, 0 off, 1 on

bool TraceOn()  // under gLock
{
    if (__atomic_load_n(&gTraceState, __ATOMIC_ACQUIRE) < 0)
    {
        const char *v = getenv("GTASA_PORT_INPUT_TRACE");
        int on = v && !strcmp(v, "1") ? 1 : 0;
        gTrace.Configure(on == 1);
        __atomic_store_n(&gTraceState, on, __ATOMIC_RELEASE);
        if (on == 1)
            fprintf(stderr, "[input] trace on (launcher.conf input_trace=1): keys by number, text keys unnamed, "
                            "%d lines a second at most\n", input_trace::kPerSecond);
    }
    return gTraceState == 1;
}

void TraceLine(unsigned long long now, const char *format, ...) __attribute__((format(printf, 2, 3)));
void TraceLine(unsigned long long now, const char *format, ...)  // under gLock, after TraceOn()
{
    int allow = gTrace.Allow(now);
    if (!allow)
        return;
    char line[256];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    fprintf(stderr, "[input] %s\n", line);
    if (allow == 2)
        fprintf(stderr, "[input] trace limit reached (%d lines): no more this session\n", input_trace::kSessionLines);
}

}  // namespace

extern "C" void PortCleoKeyboardScancode(int scancode, int down)
{
    int vk = key_state::ScancodeToKey(scancode);
    if (!vk)
        return;
    unsigned long long now = NowMs();
    Locked lock;
    gKeys.SetPhysical(vk, down != 0, now);
}

extern "C" void PortCleoMouseButton(int button, int down)
{
    int vk = key_state::MouseButtonToKey(button);
    if (!vk)
        return;
    unsigned long long now = NowMs();
    Locked lock;
    gKeys.SetPhysical(vk, down != 0, now);
}

extern "C" void PortCleoSetVirtualKey(int vk, int down)
{
    PortCleoSetVirtualKeyOwner(0, vk, down);
}

extern "C" void PortCleoSetVirtualKeyOwner(int owner, int vk, int down)
{
    unsigned long long now = NowMs();
    Locked lock;
    gKeys.SetHeld(owner, vk, down != 0, now);
    if (TraceOn() && key_state::ValidVk(vk))
    {
        char buf[16];
        if (down)
        {
            gTrace.KeyDown(vk, now);
            TraceLine(now, "%s down (%s)", input_trace::KeyLabel(vk, buf, sizeof(buf)), input_trace::OwnerName(owner));
        }
        else
        {
            unsigned long long held = gTrace.KeyUp(vk, now);
            TraceLine(now, "%s up (%s) after %llu ms", input_trace::KeyLabel(vk, buf, sizeof(buf)),
                      input_trace::OwnerName(owner), held);
        }
    }
}

extern "C" void PortCleoReleaseVirtualKeyOwner(int owner)
{
    Locked lock;
    gKeys.ReleaseOwner(owner);
}

extern "C" void PortCleoPulseVirtualKey(int vk, int frames)
{
    unsigned long long now = NowMs();
    Locked lock;
    gKeys.Pulse(vk, frames, now);
    if (TraceOn() && key_state::ValidVk(vk))
    {
        char buf[16];
        if (frames < 1)
            TraceLine(now, "%s tap", input_trace::KeyLabel(vk, buf, sizeof(buf)));
        else
            TraceLine(now, "%s pulse %d frames", input_trace::KeyLabel(vk, buf, sizeof(buf)), frames);
    }
}

extern "C" void PortCleoPulseKeys(const int *keys, int count, int frames)
{
    if (!keys)
        return;
    unsigned long long now = NowMs();
    // under one lock, so that a script never sees half a combination
    Locked lock;
    for (int i = 0; i < count; i++)
        gKeys.Pulse(keys[i], frames, now);
    if (TraceOn())
        for (int i = 0; i < count; i++)
            if (key_state::ValidVk(keys[i]))
            {
                char buf[16];
                TraceLine(now, "%s %s (%d keys together)", input_trace::KeyLabel(keys[i], buf, sizeof(buf)),
                          frames < 1 ? "tap" : "pulse", count);
            }
}

extern "C" void PortCleoTypeVirtualText(const char *text)
{
    Locked lock;
    gKeys.TypeText(text);
}

extern "C" void PortCleoTypeVirtualKeys(const int *keys, int count)
{
    Locked lock;
    gKeys.TypeKeys(keys, count);
}

extern "C" int PortCleoIsVirtualKeyDown(int vk)
{
    Locked lock;
    return gKeys.IsDown(vk) ? 1 : 0;
}

extern "C" int PortCleoIsVirtualKeyDownFor(int slot, int vk)
{
    unsigned long long now = NowMs();
    Locked lock;
    return gKeys.IsDownFor(slot, vk, now) ? 1 : 0;
}

// v1.1.0 (56) P04: 0AB0 at one instruction of a custom script (key_state.h IsDownAt: a tap once a site)
extern "C" int PortCleoIsVirtualKeyDownAt(int slot, int vk, unsigned site)
{
    unsigned long long now = NowMs();
    Locked lock;
    return gKeys.IsDownAt(slot, vk, site, now) ? 1 : 0;
}

// v1.1.0 (56) P02: the PC keyboard state's "old" copy and CLEO+'s IS_KEY_JUST_PRESSED
extern "C" int PortCleoWasVirtualKeyDown(int vk)
{
    Locked lock;
    return gKeys.WasDown(vk) ? 1 : 0;
}

extern "C" int PortCleoIsVirtualKeyJustPressed(int vk)
{
    Locked lock;
    return gKeys.JustPressed(vk) ? 1 : 0;
}

// v1.1.0 (56) P02: the script thread a 0AA5-0AA8 call through the PC bridge came from (game thread only, set
// around the call by cleo.cpp), so the virtual user32.dll keys get that script's latch
namespace {
int gCallerSlot = -1;
}

extern "C" void PortCleoSetCallerSlot(int slot)
{
    gCallerSlot = slot >= 0 && slot < key_state::kSlots ? slot : -1;
}

extern "C" int PortCleoCallerSlot()
{
    return gCallerSlot;
}

extern "C" int PortCleoIsVirtualKeyDownForCaller(int vk)
{
    return gCallerSlot >= 0 ? PortCleoIsVirtualKeyDownFor(gCallerSlot, vk) : PortCleoIsVirtualKeyDown(vk);
}

extern "C" void PortCleoForgetScript(int slot)
{
    Locked lock;
    gKeys.ForgetSlot(slot);
    gTrace.ForgetSlot(slot);
}

// v1.1.0 (56) P04: the input trace for cleo.cpp (input_trace.h)
extern "C" int PortInputTraceOn()
{
    // off (the default): one atomic load, no lock
    int state = __atomic_load_n(&gTraceState, __ATOMIC_ACQUIRE);
    if (state >= 0)
        return state;
    Locked lock;
    return TraceOn() ? 1 : 0;
}

extern "C" void PortInputTraceAnswer(int slot, const char *script, int vk, unsigned offset, int answer, int dyomTyping)
{
    unsigned long long now = NowMs();
    Locked lock;
    if (!TraceOn() || !gTrace.AnswerChanged(slot, vk, answer != 0))
        return;
    char buf[16];
    int why = input_trace::WhyOf(gKeys.IsDown(vk), answer != 0, dyomTyping != 0);
    TraceLine(now, "%s: 0AB0 %s at +0x%X: %s (%s)", script ? script : "?", input_trace::KeyLabel(vk, buf, sizeof(buf)),
              offset, answer ? "down" : "up", input_trace::WhyText(why));
}

extern "C" void PortInputTraceNote(const char *format, ...)
{
    unsigned long long now = NowMs();
    Locked lock;
    if (!TraceOn())
        return;
    char line[200];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    TraceLine(now, "%s", line);
}

extern "C" int PortCleoIsTypingVirtualText()
{
    Locked lock;
    return gKeys.Typing() ? 1 : 0;
}

extern "C" unsigned PortCleoTakeMouseButtons()
{
    Locked lock;
    return gKeys.TakeMouseButtons();
}

extern "C" void PortCleoInputAdvance()
{
    unsigned long long now = NowMs();
    Locked lock;
    gKeys.Advance(now);
}

extern "C" void PortCleoInputRelease()
{
    Locked lock;
    gKeys.ReleaseAll();
}

// v1.0.1: cleo_input.h
extern "C" void PortCheatRequest(const char *code);  // src/Game/Control/cheat.cpp (GTA_PORT)
extern "C" int PortIsDyomTyping(void);              // cleo.cpp

extern "C" void PortCleoQueueCheatChar(int c)
{
    char code[2] = {PortCheatCharFor(c, PortIsDyomTyping()), 0};
    if (code[0])
        PortCheatRequest(code);
}
