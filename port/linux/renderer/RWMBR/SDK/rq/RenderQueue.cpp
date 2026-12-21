#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "RenderQueue.h"
#include "RQBuffer.h"
#include "RQBackend.h"
#include "../../../OSWrapper/OS_BASE/OS/OSSemaphore.h"
#include "../../../OSWrapper/OS_BASE/OS/OSThread.h"
#include "../../../../platform/port_log.h"
#include "../../../../platform/render_lifecycle.h"

// defined in OS_AND/ANDMain.cpp
extern "C" int IsAndroidPaused;
// set by the queue's thread once it has released the GL context for a pause
extern "C" int AndroidPausedAck;
#if defined(__ANDROID__)
// PC's bawines2.cpp skips a frame's swap while this is set; a resume sets it
extern "C" int skipFrame;
// the window layer (platform/window_sdl2.cpp): whether the context is bound to
// the window on this thread, and whether that window has a surface again
bool PortWindowGLContextCurrent();
bool PortWindowGLSurfaceReady();
unsigned PortWindowGLContextGeneration(void);
#endif
// v1.0.4 (v54): the window layer (platform/window_sdl2.cpp): a failed swap's reason since the last call (0: none,
// render_lifecycle.h's PortRqReason), and the controlled quit when the queue failed
extern "C" int PortWindowTakeSwapFailure(void);
extern "C" void PortWindowRequestQuit(const char *why);

// v1.0.4 (v54): the queue thread's lifecycle (render_lifecycle.h); the state is mirrored for the hang watchdog and the
// pause handshake, rqFailed for Flush and Finish
static PortRqLifecycle rqLife;
static int rqLifecycleState;
static int rqThreadAlive;
unsigned rqPauseRequestGen;
unsigned rqPauseAckGen;
unsigned rqSurfaceGen;
static unsigned rqFlushGen;
static unsigned rqFinishGen;
int rqFailed;

extern "C" int PortRenderLifecycleState(void)
{
    return __atomic_load_n(&rqLifecycleState, __ATOMIC_SEQ_CST);
}

extern "C" int PortRenderQueueThreadAlive(void)
{
    return __atomic_load_n(&rqThreadAlive, __ATOMIC_SEQ_CST);
}

extern "C" unsigned PortRenderQueueRequestPauseGen(void)
{
    return __atomic_add_fetch(&rqPauseRequestGen, 1u, __ATOMIC_SEQ_CST);
}

extern "C" unsigned PortRenderQueuePauseAckGen(void)
{
    return __atomic_load_n(&rqPauseAckGen, __ATOMIC_SEQ_CST);
}

extern "C" unsigned PortRenderQueueNextSurfaceGen(void)
{
    return __atomic_add_fetch(&rqSurfaceGen, 1u, __ATOMIC_SEQ_CST);
}

extern "C" unsigned PortRenderQueueSurfaceGen(void)
{
    return __atomic_load_n(&rqSurfaceGen, __ATOMIC_SEQ_CST);
}

// PC: the commands are the selected backend's (RQBackend.h, #4685), but for rqFree and rqCopy, this file's
void RQ_Command_rqFree(char *&qData);
void RQ_Command_rqCopy(char *&qData);

// PC: the queue's size (Android's: 512 KB on low-spec devices, else 1 MB). GTA Extreme Indonesia's biggest mesh
// uploads 1.7 MB of vertices in one command; Grow takes anything bigger, up to the limit
// Phase v44: 8 MB (was 4): a heavy frame fills it less often, and each time it fills the main thread waits for a flush
static const size_t RQ_QUEUE_INITIAL_SIZE = 8 * 1024 * 1024;
static const size_t RQ_QUEUE_MAX_SIZE = 64 * 1024 * 1024;

bool commandLog;
OSThreadHandle GraphicsThreadHandle;
OSSemaphore GraphicsFlushSemaphore;
OSSemaphore GraphicsFinishSemaphore;
bool KillGraphicsThread;
RenderQueue *renderQueue;
// PC: the backend's caps and bone count, set by its rqInit (rq/es2/RQES2Misc.cpp's or rq/vulkan/RQVKDevice.cpp's), here
// so the backends share them (were RQES2Misc.cpp's)
bool RQCaps[RQC_MAXCAP];
int RQMaxBones;

// PC: $GTASA_PORT_RATE's counters (#4654): what the main thread waited on the queue's thread (flushes, finishes), and
// what the queue's thread spent drawing, swapping (rwmbr_os.cpp's OS_ScreenSwapBuffers) and idle, printed once a real
// second by the queue's thread
static bool rateTrace;
static unsigned int rateFlushes, rateFinishes, rateSleeps;
static unsigned long long rateMainWait, rateIdle;
unsigned long long rqRateSwap;
// PC: platform/platform.h's, for the rate trace's long frames: totals the main thread waited
extern unsigned long long portRateQueueWait;
extern unsigned portRateQueueFlushes, portRateQueueFinishes;
// Phase v44: platform/perf_tuning.cpp's, the flushes counted always, for [perf] frame split's rqFlushes
extern "C" unsigned gPortQueueFlushes;

#if defined(_WIN32)
extern "C" __declspec(dllimport) int __stdcall QueryPerformanceCounter(long long *count);
extern "C" __declspec(dllimport) int __stdcall QueryPerformanceFrequency(long long *frequency);
#endif

unsigned long long RQ_Nanoseconds()
{
#if defined(_WIN32)
    // the clang-built Windows exe's (#4688)
    static long long frequency;
    long long count;
    if (!frequency)
        QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&count);
    return (unsigned long long)(count / frequency) * 1000000000ull +
           (unsigned long long)(count % frequency) * 1000000000ull / frequency;
#else
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return now.tv_sec * 1000000000ull + now.tv_nsec;
#endif
}

static void TraceRate()
{
    static unsigned long long start;
    unsigned long long now = RQ_Nanoseconds();
    if (!start)
        start = now;
    if (now - start < 1000000000ull)
        return;
    double real = (now - start) / 1e9, ms = 1e6 * real;
    unsigned long long busy = (now - start) - rateIdle - rqRateSwap;
    fprintf(stderr,
            "rq: %.0f flushes %.0f finishes a second; main thread waited %.0f ms; queue's thread drew %.0f ms, "
            "swapped %.0f ms, idle %.0f ms (%.0f sleeps)\n",
            rateFlushes / real, rateFinishes / real, rateMainWait / ms, busy / ms, rqRateSwap / ms, rateIdle / ms,
            rateSleeps / real);
    start = now;
    rateFlushes = rateFinishes = rateSleeps = 0;
    rateMainWait = rateIdle = rqRateSwap = 0;
}

RenderQueue::RenderQueue()
    : multiThread(true),
      useMutex(true)
{
    commandMutex = OS_MutexCreate("RenderCommand");
    queueStart = (char *)malloc(RQ_QUEUE_INITIAL_SIZE);
    queueEnd = queueStart + RQ_QUEUE_INITIAL_SIZE;
    renderPointer = queueStart;
    mainPointer = queueStart;
    mainWorkPointer = queueStart;
    flushQueue = false;
    finishQueue = false;
    RQSelectedBackend();  // PC: the first linked, if none was selected
#define RQCOMMAND(name, size) \
    commands[name] = rqBackend.commands[name]; \
    commandSizes[name] = size; \
    commandNames[name] = #name;
#include "RQCommands.inl"
#undef RQCOMMAND
}

RenderQueue::~RenderQueue()
{
    free(queueStart);
    queueStart = queueEnd = NULL;
}

void RenderQueue::Grow(unsigned int size)
{
    // the queue's thread runs everything queued, copies the CPU buffers it still points at out of the queue (SetSafe)
    // and puts the three pointers back at queueStart: nothing refers to the old block after this
    Flush();

    size_t needed = (size_t)size + 1024 + RQ_ALIGN_MASK;
    size_t capacity = (size_t)(queueEnd - queueStart);
    while (capacity < needed && capacity < RQ_QUEUE_MAX_SIZE)
        capacity *= 2;

    char *grown = capacity >= needed ? (char *)malloc(capacity) : NULL;
    if (!grown)
    {
        // writing the command anyway would corrupt the heap: stop here, where the cause is known
        PortLogf("[rq] ", "can't grow the render queue for a %u byte command (limit %u)", size,
                 (unsigned)RQ_QUEUE_MAX_SIZE);
        abort();
    }

    if (useMutex)
        OS_MutexObtain(commandMutex);
    free(queueStart);
    queueStart = grown;
    queueEnd = grown + capacity;
    // the queue's thread reads these without the mutex before it sleeps (GraphicsThreadHasWork)
    __atomic_store_n(&renderPointer, grown, __ATOMIC_SEQ_CST);
    __atomic_store_n(&mainPointer, grown, __ATOMIC_SEQ_CST);
    mainWorkPointer = grown;
    if (useMutex)
        OS_MutexRelease(commandMutex);

    PortLogf("[rq] ", "grew render queue to %u bytes", (unsigned)capacity);
}

// v1.0.2 (v49): one heavy frame grew the queue to 16 MB on a 3.7 GB Android Go phone (port_tecno_kl4_v48_latest_10.log)
// and it stayed so for the session. Under memory pressure (osw_linux.cpp's MemoryTick, on the main thread between
// frames) it goes back to its first size; the next heavy command grows it again. Same hand-over as Grow
unsigned int RenderQueue::Shrink()
{
    size_t capacity = (size_t)(queueEnd - queueStart);
    if (capacity <= RQ_QUEUE_INITIAL_SIZE || mainWorkPointer != mainPointer)
        return 0;
    Flush();
    char *smaller = (char *)malloc(RQ_QUEUE_INITIAL_SIZE);
    if (!smaller)
        return 0;
    if (useMutex)
        OS_MutexObtain(commandMutex);
    free(queueStart);
    queueStart = smaller;
    queueEnd = smaller + RQ_QUEUE_INITIAL_SIZE;
    __atomic_store_n(&renderPointer, smaller, __ATOMIC_SEQ_CST);
    __atomic_store_n(&mainPointer, smaller, __ATOMIC_SEQ_CST);
    mainWorkPointer = smaller;
    if (useMutex)
        OS_MutexRelease(commandMutex);
    PortLogf("[rq] ", "shrank render queue from %u to %u bytes (memory pressure)", (unsigned)capacity,
             (unsigned)RQ_QUEUE_INITIAL_SIZE);
    return (unsigned int)(capacity - RQ_QUEUE_INITIAL_SIZE);
}

extern "C" unsigned int PortRenderQueueShrink(void)
{
    return renderQueue ? renderQueue->Shrink() : 0u;
}

char *RenderQueue::ProcessCommand(char *curPointer)
{
    unsigned int command = *(unsigned int *)curPointer;
    curPointer += sizeof(unsigned int);
    unsigned short flags = command >> 16;
    RQCommand cmd = (RQCommand)(command & 0xffff);
    commands[cmd](curPointer);
    return curPointer;
}

void RenderQueue::Reset()
{
    if (useMutex)
        OS_MutexObtain(commandMutex);
    __sync_fetch_and_sub((u_native *)&mainPointer, mainPointer - queueStart);
    __sync_fetch_and_sub((u_native *)&mainWorkPointer, mainWorkPointer - queueStart);
    __sync_fetch_and_sub((u_native *)&renderPointer, renderPointer - queueStart);
    if (useMutex)
        OS_MutexRelease(commandMutex);
}

// EOL 74 P01: unambiguous drain status returning whether all published commands drained, no work existed,
// or processing yielded for pause / aborted for shutdown without dropping or duplicating queued commands.
int RenderQueue::ProcessEx()
{
    if (__atomic_load_n(&rqFailed, __ATOMIC_ACQUIRE))
        return PORT_RQ_PROC_FAILED;
    bool ranAny = false;
    char *cur = __atomic_load_n(&renderPointer, __ATOMIC_RELAXED);
    while (true)
    {
        if (__atomic_load_n(&KillGraphicsThread, __ATOMIC_ACQUIRE))
        {
            __atomic_store_n(&renderPointer, cur, __ATOMIC_RELEASE);
            return PORT_RQ_PROC_ABORTED_KILL;
        }
        if (__atomic_load_n(&IsAndroidPaused, __ATOMIC_ACQUIRE) != 0)
        {
            __atomic_store_n(&renderPointer, cur, __ATOMIC_RELEASE);
            return PORT_RQ_PROC_YIELDED_PAUSE;
        }
        char *limit = __atomic_load_n(&mainPointer, __ATOMIC_ACQUIRE);
        if (cur >= limit)
            break;
        unsigned batchCmds = 0;
        while (cur < limit)
        {
            cur = ProcessCommand(cur);
            ranAny = true;
            if ((++batchCmds & 63u) == 0u)
            {
                if (__atomic_load_n(&KillGraphicsThread, __ATOMIC_ACQUIRE))
                {
                    __atomic_store_n(&renderPointer, cur, __ATOMIC_RELEASE);
                    return PORT_RQ_PROC_ABORTED_KILL;
                }
                if (__atomic_load_n(&IsAndroidPaused, __ATOMIC_ACQUIRE) != 0)
                {
                    __atomic_store_n(&renderPointer, cur, __ATOMIC_RELEASE);
                    return PORT_RQ_PROC_YIELDED_PAUSE;
                }
            }
        }
        __atomic_store_n(&renderPointer, cur, __ATOMIC_RELEASE);
    }
    return ranAny ? PORT_RQ_PROC_DRAINED : PORT_RQ_PROC_NO_WORK;
}

bool RenderQueue::Process()
{
    int st = ProcessEx();
    return st == PORT_RQ_PROC_DRAINED || st == PORT_RQ_PROC_YIELDED_PAUSE;
}

// v1.0.4 (v54): the queue failed: what the main thread queued is dropped (never run, never reported done)
void RenderQueue::DiscardFailed()
{
    RQIndexBuffer::SetSafe();
    RQVertexBuffer::SetSafe();
    Reset();
}

int RenderQueue::Flush()
{
    if (multiThread)
    {
        if (__atomic_load_n(&rqFailed, __ATOMIC_SEQ_CST))
        {
            DiscardFailed();
            return RQ_FAILED;
        }
        unsigned long long start = rateTrace ? RQ_Nanoseconds() : 0;
        gPortQueueFlushes++;  // the main thread's only
        __atomic_add_fetch(&rqFlushGen, 1u, __ATOMIC_SEQ_CST);
        // PC: seen by the queue's thread before it sleeps, or it's woken (#4654)
        __atomic_store_n(&flushQueue, true, __ATOMIC_SEQ_CST);
        PortRenderQueueWake();
        OS_SemaphoreWait(GraphicsFlushSemaphore);
        if (rateTrace)
        {
            unsigned long long waited = RQ_Nanoseconds() - start;
            rateFlushes++;
            rateMainWait += waited;
            portRateQueueFlushes++;
            portRateQueueWait += waited;
        }
        // the queue's thread sets rqFailed before it posts a failed flush
        if (__atomic_load_n(&rqFailed, __ATOMIC_SEQ_CST))
        {
            DiscardFailed();
            return RQ_FAILED;
        }
    }
    else
        Reset();
    return RQ_DONE;
}

int RenderQueue::Finish()
{
    if (multiThread)
    {
        if (__atomic_load_n(&rqFailed, __ATOMIC_SEQ_CST))
        {
            DiscardFailed();
            return RQ_FAILED;
        }
        unsigned long long start = rateTrace ? RQ_Nanoseconds() : 0;
        __atomic_add_fetch(&rqFinishGen, 1u, __ATOMIC_SEQ_CST);
        // PC: seen by the queue's thread before it sleeps, or it's woken (#4654)
        __atomic_store_n(&finishQueue, true, __ATOMIC_SEQ_CST);
        PortRenderQueueWake();
        OS_SemaphoreWait(GraphicsFinishSemaphore);
        if (rateTrace)
        {
            unsigned long long waited = RQ_Nanoseconds() - start;
            rateFinishes++;
            rateMainWait += waited;
            portRateQueueFinishes++;
            portRateQueueWait += waited;
        }
        if (__atomic_load_n(&rqFailed, __ATOMIC_SEQ_CST))
        {
            DiscardFailed();
            return RQ_FAILED;
        }
    }
    return RQ_DONE;
}

// PC: what wakes the queue's thread (rwmbr_os.cpp's PortRenderQueueSleep, #4654): commands, a flush, a finish or the
// kill, each stored before the main thread's PortRenderQueueWake
static bool GraphicsThreadHasWork()
{
    return __atomic_load_n(&IsAndroidPaused, __ATOMIC_SEQ_CST) ||
           __atomic_load_n(&KillGraphicsThread, __ATOMIC_SEQ_CST) ||
           __atomic_load_n(&renderQueue->flushQueue, __ATOMIC_SEQ_CST) ||
           __atomic_load_n(&renderQueue->finishQueue, __ATOMIC_SEQ_CST) ||
           __atomic_load_n(&renderQueue->renderPointer, __ATOMIC_SEQ_CST) <
               __atomic_load_n(&renderQueue->mainPointer, __ATOMIC_SEQ_CST);
}

// EOL 73 P04: predicate while parked in PORT_RQ_PAUSED so resume, a new pause generation, or kill wakes immediately.
static bool GraphicsThreadParkedHasWork()
{
    unsigned reqGen = __atomic_load_n(&rqPauseRequestGen, __ATOMIC_SEQ_CST);
    unsigned ackGen = __atomic_load_n(&rqPauseAckGen, __ATOMIC_SEQ_CST);
    return !__atomic_load_n(&IsAndroidPaused, __ATOMIC_SEQ_CST) ||
           __atomic_load_n(&KillGraphicsThread, __ATOMIC_SEQ_CST) ||
           (int)(reqGen - ackGen) > 0;
}

static unsigned RQ_Milliseconds()
{
    return (unsigned)(RQ_Nanoseconds() / 1000000ull);
}

// v1.0.4 (v54): the lifecycle's state for the others (the hang watchdog, the pause's handshake), and its changes logged
static void PublishLifecycle(int before)
{
    __atomic_store_n(&rqLifecycleState, rqLife.state, __ATOMIC_SEQ_CST);
    if (before == rqLife.state)
        return;
    if (rqLife.state == PORT_RQ_REBINDING && before == PORT_RQ_RUNNING)
        PortLogf("[rq] ", "lost the window (%s, surfaceGen=%u): no frame is drawn until the context and the surface are back",
                 PortRqReasonName(rqLife.reason), PortRenderQueueSurfaceGen());
    else if (rqLife.state == PORT_RQ_RUNNING && before == PORT_RQ_REBINDING)
        PortLogf("[rq] ", "context and surface back after %u attempts (rebind %u, surfaceGen=%u)",
                 rqLife.attempts, rqLife.rebinds, PortRenderQueueSurfaceGen());
}

// v1.0.4 (v54): once, when the queue fails: the reason, then every waiter of a flush or a finish is woken with rqFailed
// set (it gets RQ_FAILED and drops the queue), and the game is asked to quit
static void FailQueue()
{
    static bool said;
    if (!said)
    {
        said = true;
        bool context = false, surface = false;
#if defined(__ANDROID__)
        context = PortWindowGLContextCurrent();
        surface = PortWindowGLSurfaceReady();
#endif
        PortLogf("[rq] ", "the render queue failed (%s; context %s, surface %s, %u bind attempts): nothing more is "
                 "drawn, the game quits", PortRqReasonName(rqLife.reason), context ? "bound" : "not bound",
                 surface ? "ready" : "not ready", rqLife.attempts);
        __atomic_store_n(&rqFailed, 1, __ATOMIC_SEQ_CST);
        PortWindowRequestQuit("the render queue could not get its window back");
    }
    if (__atomic_load_n(&renderQueue->flushQueue, __ATOMIC_SEQ_CST))
    {
        __atomic_store_n(&renderQueue->flushQueue, false, __ATOMIC_SEQ_CST);
        OS_SemaphorePost(GraphicsFlushSemaphore);
    }
    if (__atomic_load_n(&renderQueue->finishQueue, __ATOMIC_SEQ_CST))
    {
        __atomic_store_n(&renderQueue->finishQueue, false, __ATOMIC_SEQ_CST);
        OS_SemaphorePost(GraphicsFinishSemaphore);
    }
}

// v1.0.4 (v54): the loop is render_lifecycle.h's: every turn reads the pause and the kill atomically (v53 read them
// plainly, which the compiler may keep in a register), parks for a pause after letting go of the context, rebinds on
// the way back with a growing wait and draws nothing until the context and the surface are both there (v53 gave up
// after 1500 tries and drew into the dead surface), and fails in a controlled way after 20 s of foreground time
static PortRqProcessStatus RqDrainFn() { return (PortRqProcessStatus)renderQueue->ProcessEx(); }
static bool RqAtLimitFn()
{
    return __atomic_load_n(&renderQueue->renderPointer, __ATOMIC_ACQUIRE) >=
           __atomic_load_n(&renderQueue->mainPointer, __ATOMIC_ACQUIRE);
}
static bool RqIsPausedFn() { return __atomic_load_n(&IsAndroidPaused, __ATOMIC_SEQ_CST) != 0; }
static bool RqIsKillFn() { return __atomic_load_n(&KillGraphicsThread, __ATOMIC_SEQ_CST); }
static bool RqIsFailedFn() { return __atomic_load_n(&rqFailed, __ATOMIC_SEQ_CST) != 0; }
static void RqSetSafeFn()
{
    RQIndexBuffer::SetSafe();
    RQVertexBuffer::SetSafe();
}
static void RqResetFn() { renderQueue->Reset(); }
static void RqClearFlushFn() { __atomic_store_n(&renderQueue->flushQueue, false, __ATOMIC_SEQ_CST); }
static void RqPostFlushFn() { OS_SemaphorePost(GraphicsFlushSemaphore); }
static void RqClearFinishFn() { __atomic_store_n(&renderQueue->finishQueue, false, __ATOMIC_SEQ_CST); }
static void RqPostFinishFn() { OS_SemaphorePost(GraphicsFinishSemaphore); }

unsigned int GraphicsThread(void *data)
{
    OS_ThreadMakeCurrent();
    OS_ThreadSetValue(renderQueue);
    rqLife.Init();
    __atomic_store_n(&rqThreadAlive, 1, __ATOMIC_SEQ_CST);
    PublishLifecycle(PORT_RQ_RUNNING);
    unsigned nextSurfaceCheck = RQ_Milliseconds() + PORT_RQ_SURFACE_CHECK_MS;
#if defined(__ANDROID__)
    unsigned boundContextGen = PortWindowGLContextGeneration();
#endif
    bool deferredFlushLogged = false;
    bool deferredFinishLogged = false;
    static int barrierTelemetryLines = 0;
    for (;;)
    {
        unsigned now = RQ_Milliseconds();
        unsigned seenPauseGen = __atomic_load_n(&rqPauseRequestGen, __ATOMIC_SEQ_CST);
        bool paused = __atomic_load_n(&IsAndroidPaused, __ATOMIC_SEQ_CST) != 0;
        bool kill = __atomic_load_n(&KillGraphicsThread, __ATOMIC_SEQ_CST);
        int before = rqLife.state;
        PortRqAction action = rqLife.Step(paused, kill, now);
        if (action == PORT_RQ_EXIT)
            break;
        unsigned curAckGen = __atomic_load_n(&rqPauseAckGen, __ATOMIC_SEQ_CST);
        if (rqLife.state == PORT_RQ_PAUSED && (before != PORT_RQ_PAUSED || (int)(seenPauseGen - curAckGen) > 0))
        {
            // Android destroys the window's surface while the activity is away, and a context still current on it
            // stays bound to the dead surface: let go of it here, before the surface goes (each pause, also one that
            // came in the middle of a rebind, whose try may have bound it)
            OS_ThreadUnmakeCurrent();
            __atomic_store_n(&rqPauseAckGen, seenPauseGen, __ATOMIC_SEQ_CST);
            __atomic_store_n(&AndroidPausedAck, 1, __ATOMIC_SEQ_CST);
        }
        else if (before == PORT_RQ_PAUSED && rqLife.state != PORT_RQ_PAUSED)
            __atomic_store_n(&AndroidPausedAck, 0, __ATOMIC_SEQ_CST);
        PublishLifecycle(before);

        if (action == PORT_RQ_PARK)
        {
            if (rqLife.state == PORT_RQ_PAUSED)
            {
                PortRenderQueueSleep(GraphicsThreadParkedHasWork);
                continue;
            }
            if (rqLife.ShouldLog(now))
                PortLogf("[rq] ", "still waiting for the context and the surface (%s, %u attempts, %u ms of %u, surfaceGen=%u)",
                         PortRqReasonName(rqLife.reason), rqLife.attempts, now - rqLife.rebindStartMs,
                         PORT_RQ_REBIND_BUDGET_MS, PortRenderQueueSurfaceGen());
            OS_ThreadSleep(10000);
            continue;
        }
        if (action == PORT_RQ_TRY_BIND)
        {
            before = rqLife.state;
#if defined(__ANDROID__)
            // SDL's own restore on the game's thread can have taken the context while this thread still believes it
            // is current (SDL skips the EGL call then): let go first, so the bind is really made. A surfaceless
            // context can be made current, so the surface is asked for too
            OS_ThreadUnmakeCurrent();
            OS_ThreadMakeCurrent();
            rqLife.BindResult(PortWindowGLContextCurrent(), PortWindowGLSurfaceReady(), now);
#else
            OS_ThreadMakeCurrent();
            rqLife.BindResult(true, true, now);
#endif
            if (rqLife.state == PORT_RQ_RUNNING)
            {
#if defined(__ANDROID__)
                const unsigned nowContextGen = PortWindowGLContextGeneration();
                const bool hasPending = !RqAtLimitFn() ||
                                        __atomic_load_n(&renderQueue->flushQueue, __ATOMIC_SEQ_CST) ||
                                        __atomic_load_n(&renderQueue->finishQueue, __ATOMIC_SEQ_CST);
                if (!PortRqContextCompatibleAfterRebind(boundContextGen, nowContextGen, hasPending))
                {
                    rqLife.Lost(PORT_RQ_REASON_EGL_CONTEXT_LOST, now);
                    PublishLifecycle(before);
                    continue;
                }
                boundContextGen = nowContextGen;
                // the first frame after the return is drawn but not presented: it can be a frame the surface before
                // the pause never finished showing
                skipFrame = 1;
#endif
                nextSurfaceCheck = now + PORT_RQ_SURFACE_CHECK_MS;
                PortWindowTakeSwapFailure();  // a failure of the lost surface's last swap is over
            }
            PublishLifecycle(before);
            continue;
        }
        if (action == PORT_RQ_FAIL)
        {
            FailQueue();
            PublishLifecycle(before);
            OS_ThreadSleep(10000);
            continue;
        }

        const PortRqProcessStatus procStatus = (PortRqProcessStatus)renderQueue->ProcessEx();
        const bool processed = (procStatus == PORT_RQ_PROC_DRAINED || procStatus == PORT_RQ_PROC_YIELDED_PAUSE);
        // EOL 74 P01: if a pause or kill arrived while draining commands, immediately handle lifecycle transition
        // before flushing/presenting so the EGL context detaches prior to Android surface destruction.
        if (procStatus == PORT_RQ_PROC_YIELDED_PAUSE || procStatus == PORT_RQ_PROC_ABORTED_KILL ||
            PortRqPauseHandshake::ShouldYieldQueue(RqIsPausedFn(), RqIsKillFn()))
            continue;
        // EOL 74 P01: Flush/Finish barriers use the shared completion contract (render_lifecycle.h).
        // If pause/kill arrives mid-drain, completion is DEFERRED: no SetSafe(), no Reset(), no semaphore post,
        // and renderPointer stays at the exact next command to resume seamlessly after rebind.
        if (__atomic_load_n(&renderQueue->flushQueue, __ATOMIC_SEQ_CST))
        {
            const PortRqBarrierResult br = PortRqExecuteFlushBarrier(
                RqDrainFn, RqAtLimitFn, RqIsPausedFn, RqIsKillFn, RqIsFailedFn, RqSetSafeFn, RqResetFn, RqClearFlushFn,
                RqPostFlushFn);
            if (br == PORT_RQ_BARRIER_DEFERRED)
            {
                if (!deferredFlushLogged && barrierTelemetryLines < 16)
                {
                    deferredFlushLogged = true;
                    barrierTelemetryLines++;
                    const size_t pendingBytes =
                        (size_t)(__atomic_load_n(&renderQueue->mainPointer, __ATOMIC_ACQUIRE) -
                                 __atomic_load_n(&renderQueue->renderPointer, __ATOMIC_ACQUIRE));
                    PortLogf("[rq-life] ", "deferred flush gen=%u pendingBytes=%u surfaceGen=%u",
                             __atomic_load_n(&rqFlushGen, __ATOMIC_ACQUIRE), (unsigned)pendingBytes,
                             PortRenderQueueSurfaceGen());
                }
                continue;
            }
            if (br == PORT_RQ_BARRIER_ABORTED)
                continue;
            if (deferredFlushLogged)
            {
                deferredFlushLogged = false;
                if (barrierTelemetryLines < 16)
                {
                    barrierTelemetryLines++;
                    PortLogf("[rq-life] ", "resumed flush completed gen=%u surfaceGen=%u",
                             __atomic_load_n(&rqFlushGen, __ATOMIC_ACQUIRE), PortRenderQueueSurfaceGen());
                }
            }
        }
        if (__atomic_load_n(&renderQueue->finishQueue, __ATOMIC_SEQ_CST))
        {
            const PortRqBarrierResult br = PortRqExecuteFinishBarrier(
                RqDrainFn, RqAtLimitFn, RqIsPausedFn, RqIsKillFn, RqIsFailedFn, RqClearFinishFn, RqPostFinishFn);
            if (br == PORT_RQ_BARRIER_DEFERRED)
            {
                if (!deferredFinishLogged && barrierTelemetryLines < 16)
                {
                    deferredFinishLogged = true;
                    barrierTelemetryLines++;
                    const size_t pendingBytes =
                        (size_t)(__atomic_load_n(&renderQueue->mainPointer, __ATOMIC_ACQUIRE) -
                                 __atomic_load_n(&renderQueue->renderPointer, __ATOMIC_ACQUIRE));
                    PortLogf("[rq-life] ", "deferred finish gen=%u pendingBytes=%u surfaceGen=%u",
                             __atomic_load_n(&rqFinishGen, __ATOMIC_ACQUIRE), (unsigned)pendingBytes,
                             PortRenderQueueSurfaceGen());
                }
                continue;
            }
            if (br == PORT_RQ_BARRIER_ABORTED)
                continue;
            if (deferredFinishLogged)
            {
                deferredFinishLogged = false;
                if (barrierTelemetryLines < 16)
                {
                    barrierTelemetryLines++;
                    PortLogf("[rq-life] ", "resumed finish completed gen=%u surfaceGen=%u",
                             __atomic_load_n(&rqFinishGen, __ATOMIC_ACQUIRE), PortRenderQueueSurfaceGen());
                }
            }
        }

        // v1.0.4 (v54): a swap that failed (window_sdl2.cpp's check), and once a second the context and the surface:
        // either gone sends the queue to REBINDING before the next frame is drawn into nothing
        before = rqLife.state;
        now = RQ_Milliseconds();
        int swapFailure = PortWindowTakeSwapFailure();
        if (swapFailure)
            rqLife.Lost(swapFailure, now);
#if defined(__ANDROID__)
        else if ((int)(now - nextSurfaceCheck) >= 0)
        {
            nextSurfaceCheck = now + PORT_RQ_SURFACE_CHECK_MS;
            if (!PortWindowGLContextCurrent())
                rqLife.Lost(PORT_RQ_REASON_NO_CONTEXT, now);
            else if (!PortWindowGLSurfaceReady())
                rqLife.Lost(PORT_RQ_REASON_NO_SURFACE, now);
        }
#endif
        PublishLifecycle(before);

        if (!processed && rqLife.state == PORT_RQ_RUNNING)
        {
            unsigned long long start = rateTrace ? RQ_Nanoseconds() : 0;
            // PC: sleeps until there is work (Android's: OS_ThreadSleep(30))
            PortRenderQueueSleep(GraphicsThreadHasWork);
            if (rateTrace)
            {
                rateSleeps++;
                rateIdle += RQ_Nanoseconds() - start;
            }
        }
        if (rateTrace)
            TraceRate();
    }
    // a kill: a waiter still blocked gets RQ_FAILED, not a flush that never ran
    if (__atomic_load_n(&renderQueue->flushQueue, __ATOMIC_SEQ_CST) ||
        __atomic_load_n(&renderQueue->finishQueue, __ATOMIC_SEQ_CST))
    {
        __atomic_store_n(&rqFailed, 1, __ATOMIC_SEQ_CST);
        if (__atomic_exchange_n(&renderQueue->flushQueue, false, __ATOMIC_SEQ_CST))
            OS_SemaphorePost(GraphicsFlushSemaphore);
        if (__atomic_exchange_n(&renderQueue->finishQueue, false, __ATOMIC_SEQ_CST))
            OS_SemaphorePost(GraphicsFinishSemaphore);
    }
    OS_ThreadUnmakeCurrent();
    __atomic_store_n(&rqThreadAlive, 0, __ATOMIC_SEQ_CST);
    return 0;
}

void RenderQueue::Initialize()
{
    __atomic_store_n(&rqFailed, 0, __ATOMIC_SEQ_CST);
    __atomic_store_n(&KillGraphicsThread, false, __ATOMIC_SEQ_CST);
    __atomic_store_n(&rqThreadAlive, 0, __ATOMIC_SEQ_CST);
    __atomic_store_n(&rqPauseRequestGen, 0u, __ATOMIC_SEQ_CST);
    __atomic_store_n(&rqPauseAckGen, 0u, __ATOMIC_SEQ_CST);
    __atomic_store_n(&rqSurfaceGen, 0u, __ATOMIC_SEQ_CST);
    __atomic_store_n(&rqFlushGen, 0u, __ATOMIC_SEQ_CST);
    __atomic_store_n(&rqFinishGen, 0u, __ATOMIC_SEQ_CST);
    renderQueue = new RenderQueue();
    rateTrace = getenv("GTASA_PORT_RATE") != NULL;
    if (renderQueue->multiThread)
    {
        OS_ThreadUnmakeCurrent();
        GraphicsFlushSemaphore = OS_SemaphoreCreate();
        GraphicsFinishSemaphore = OS_SemaphoreCreate();
        GraphicsThreadHandle = OS_ThreadLaunch(GraphicsThread, NULL, 2, "RenderQueue", 0, OSTP_MAX);
    }
}

void RenderQueue::Kill()
{
    if (renderQueue->multiThread)
    {
        __atomic_store_n(&KillGraphicsThread, true, __ATOMIC_SEQ_CST);
        PortRenderQueueWake();  // PC: #4654
        OS_ThreadWait(GraphicsThreadHandle);
        OS_ThreadClose(GraphicsThreadHandle);
        GraphicsThreadHandle = NULL;
    }
    delete renderQueue;
}

void RQ_CheckThread()
{
}

void RQ_Command_rqFree(char *&qData)
{
    void *ptr = RQ_PopFromQueue<void *>(qData);
    free(ptr);
}

void RQ_Command_rqCopy(char *&qData)
{
    void *destPtr = RQ_PopFromQueue<void *>(qData);
    void *srcPtr = RQ_PopFromQueue<void *>(qData);
    unsigned int size = RQ_PopFromQueue<unsigned int>(qData);
    memcpy(destPtr, srcPtr, size);
}
