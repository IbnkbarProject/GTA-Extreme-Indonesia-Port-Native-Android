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
#endif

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

// Phase 7I: drains what the main thread has published, a batch at a time, with no lock: the acquire load of
// mainPointer makes every command written before ApplyQueued's store visible here; renderPointer is stored once per
// batch (GraphicsThreadHasWork compares the two before the thread sleeps). Android's took the mutex twice per command
bool RenderQueue::Process()
{
    bool ret = false;
    char *cur = renderPointer;
    while (true)
    {
        char *limit = __atomic_load_n(&mainPointer, __ATOMIC_ACQUIRE);
        if (cur >= limit)
            break;
        while (cur < limit)
            cur = ProcessCommand(cur);
        __atomic_store_n(&renderPointer, cur, __ATOMIC_RELEASE);
        ret = true;
    }
    return ret;
}

void RenderQueue::Flush()
{
    if (multiThread)
    {
        unsigned long long start = rateTrace ? RQ_Nanoseconds() : 0;
        gPortQueueFlushes++;  // the main thread's only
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
    }
    else
        Reset();
}

void RenderQueue::Finish()
{
    if (multiThread)
    {
        unsigned long long start = rateTrace ? RQ_Nanoseconds() : 0;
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
    }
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

unsigned int GraphicsThread(void *data)
{
    OS_ThreadMakeCurrent();
    OS_ThreadSetValue(renderQueue);
    while (!KillGraphicsThread)
    {
        if (IsAndroidPaused)
        {
            // Android destroys the window's surface while the activity is away, and
            // a context still current on it stays bound to the dead surface: every
            // frame after the return would go nowhere (a black screen). Let go of
            // the context here, before the surface goes, and take the new surface
            // on the way back.
            OS_ThreadUnmakeCurrent();
            __atomic_store_n(&AndroidPausedAck, 1, __ATOMIC_SEQ_CST);
            while (IsAndroidPaused)
                OS_ThreadSleep(10000);
#if defined(__ANDROID__)
            // The surface is recreated after the activity resumes, and a surfaceless
            // context can still be made current: bind only when both the context and the
            // new EGL surface are there, or every frame goes into a dead surface (black).
            bool ready = false;
            for (int attempt = 0; attempt < 1500; attempt++)
            {
                if (__atomic_load_n(&IsAndroidPaused, __ATOMIC_SEQ_CST))
                    break;
                // SDL's own restore on the game's thread can have taken the context
                // while this thread still believes it is current (SDL skips the EGL
                // call then): let go first, so the bind is really made
                OS_ThreadUnmakeCurrent();
                OS_ThreadMakeCurrent();
                if (PortWindowGLContextCurrent() && PortWindowGLSurfaceReady())
                {
                    ready = true;
                    break;
                }
                OS_ThreadSleep(20000);
            }
            if (getenv("GTASA_PORT_TRACE"))
                fprintf(stderr, "android: resume context %s, surface %s\n",
                        PortWindowGLContextCurrent() ? "bound" : "not bound",
                        ready ? "ready" : "not ready");
            // the first frame after the return is drawn but not presented: it can be
            // a frame the surface before the pause never finished showing
            skipFrame = 1;
#else
            OS_ThreadMakeCurrent();
#endif
            __atomic_store_n(&AndroidPausedAck, 0, __ATOMIC_SEQ_CST);
        }
        bool processed = renderQueue->Process();
        // Phase 7I: the flags read and cleared atomically (Process no longer takes the mutex that ordered them); the
        // main thread stored them after publishing its commands, so the Process after each sees them all
        if (__atomic_load_n(&renderQueue->flushQueue, __ATOMIC_SEQ_CST))
        {
            renderQueue->Process();
            RQIndexBuffer::SetSafe();
            RQVertexBuffer::SetSafe();
            renderQueue->Reset();
            __atomic_store_n(&renderQueue->flushQueue, false, __ATOMIC_SEQ_CST);
            OS_SemaphorePost(GraphicsFlushSemaphore);
        }
        if (__atomic_load_n(&renderQueue->finishQueue, __ATOMIC_SEQ_CST))
        {
            renderQueue->Process();
            __atomic_store_n(&renderQueue->finishQueue, false, __ATOMIC_SEQ_CST);
            OS_SemaphorePost(GraphicsFinishSemaphore);
        }
        if (!processed)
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
    OS_ThreadUnmakeCurrent();
    return 0;
}

void RenderQueue::Initialize()
{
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
