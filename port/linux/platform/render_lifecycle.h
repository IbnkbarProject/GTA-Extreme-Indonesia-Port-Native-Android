// v1.0.4 (v54): the render queue thread's lifecycle (rq/RenderQueue.cpp's GraphicsThread). Standard C++98 only, no
// game or GL header: host-tested.
//
//   RUNNING --pause--> PAUSED --resume--> REBINDING --context and surface--> RUNNING
//      |                  ^                  |   |
//      |                  +------pause-------+   +--20 s of foreground time without them--> FAILED
//      +--a failed swap, or no context / surface on the 1 s check--> REBINDING
//
// v53 parked on a pause, then on the way back tried 1500 times every 20 ms to bind, and processed frames anyway when the
// surface had not come: every frame after went to a dead surface, a black screen for good. Here no frame is processed
// until the context and the surface are both there; a new pause cancels the rebind and its budget (only foreground
// time counts); the kill leaves at once; and a rebind that cannot finish ends in FAILED, which Flush and Finish report
// as RQ_FAILED, never as done.
#pragma once

enum PortRqState
{
    PORT_RQ_RUNNING = 0,
    PORT_RQ_PAUSED = 1,
    PORT_RQ_REBINDING = 2,
    PORT_RQ_FAILED = 3
};

enum PortRqAction
{
    PORT_RQ_PROCESS,   // draw what is queued
    PORT_RQ_PARK,      // paused, or waiting for the next bind attempt: sleep a little
    PORT_RQ_TRY_BIND,  // make the context current again and see whether the surface is there
    PORT_RQ_FAIL,      // failed: report RQ_FAILED to every waiter, draw nothing
    PORT_RQ_EXIT       // the kill
};

// why a running queue went to REBINDING, or failed
enum PortRqReason
{
    PORT_RQ_REASON_NONE = 0,
    PORT_RQ_REASON_RESUME,
    PORT_RQ_REASON_SWAP_ERROR,
    PORT_RQ_REASON_EGL_BAD_SURFACE,
    PORT_RQ_REASON_EGL_CONTEXT_LOST,
    PORT_RQ_REASON_NO_SURFACE,
    PORT_RQ_REASON_NO_CONTEXT,
    PORT_RQ_REASON_BUDGET
};

#define PORT_RQ_REBIND_BUDGET_MS 20000u
#define PORT_RQ_BACKOFF_MIN_MS 20u
#define PORT_RQ_BACKOFF_MAX_MS 250u
#define PORT_RQ_REBIND_LOG_MS 2000u
#define PORT_RQ_SURFACE_CHECK_MS 1000u

// RenderQueue::Flush / Finish
#define RQ_DONE 0
#define RQ_FAILED 1

inline const char *PortRqStateName(int state)
{
    switch (state)
    {
    case PORT_RQ_RUNNING: return "running";
    case PORT_RQ_PAUSED: return "paused";
    case PORT_RQ_REBINDING: return "rebinding";
    case PORT_RQ_FAILED: return "failed";
    default: return "?";
    }
}

inline const char *PortRqReasonName(int reason)
{
    switch (reason)
    {
    case PORT_RQ_REASON_RESUME: return "resume";
    case PORT_RQ_REASON_SWAP_ERROR: return "swap error";
    case PORT_RQ_REASON_EGL_BAD_SURFACE: return "EGL surface lost";
    case PORT_RQ_REASON_EGL_CONTEXT_LOST: return "EGL context lost";
    case PORT_RQ_REASON_NO_SURFACE: return "no window surface";
    case PORT_RQ_REASON_NO_CONTEXT: return "context not current";
    case PORT_RQ_REASON_BUDGET: return "rebind budget spent";
    default: return "none";
    }
}

// the EGL error codes the swap check looks at (EGL/egl.h's values, so this header needs no EGL header)
#define PORT_EGL_SUCCESS 0x3000
#define PORT_EGL_BAD_CURRENT_SURFACE 0x3007
#define PORT_EGL_BAD_NATIVE_WINDOW 0x300B
#define PORT_EGL_BAD_SURFACE 0x300D
#define PORT_EGL_CONTEXT_LOST 0x300E

// SDL_GL_SwapWindow returns nothing (SDL2's SDL_video.h): its failure is SDL_GetError after an SDL_ClearError (SDL's EGL
// layer sets "eglSwapBuffers() failed" or similar), and eglGetError's code. 0: the swap went
inline bool PortRqContains(const char *text, const char *needle)
{
    for (; *text; text++)
    {
        const char *a = text, *b = needle;
        while (*a && *b && *a == *b)
            a++, b++;
        if (!*b)
            return true;
    }
    return false;
}

inline int PortRqClassifySwap(const char *sdlError, int eglError)
{
    if (eglError == PORT_EGL_CONTEXT_LOST)
        return PORT_RQ_REASON_EGL_CONTEXT_LOST;
    if (eglError == PORT_EGL_BAD_SURFACE || eglError == PORT_EGL_BAD_NATIVE_WINDOW ||
        eglError == PORT_EGL_BAD_CURRENT_SURFACE)
        return PORT_RQ_REASON_EGL_BAD_SURFACE;
    if (sdlError && *sdlError)
    {
        // SDL's EGL layer names the code it read itself (SDL_EGL_SetError: "eglSwapBuffers() failed: EGL_BAD_SURFACE"),
        // so eglGetError has nothing left to say after it
        if (PortRqContains(sdlError, "CONTEXT_LOST"))
            return PORT_RQ_REASON_EGL_CONTEXT_LOST;
        if (PortRqContains(sdlError, "BAD_SURFACE") || PortRqContains(sdlError, "BAD_NATIVE_WINDOW") ||
            PortRqContains(sdlError, "BAD_CURRENT_SURFACE"))
            return PORT_RQ_REASON_EGL_BAD_SURFACE;
        // only an error of the swap: SDL keeps the last error of any call, the clear before the swap leaves only its own
        const char *p = sdlError;
        for (; *p; p++)
        {
            if ((p[0] == 'e' || p[0] == 'E') && (p[1] == 'g' || p[1] == 'G') && (p[2] == 'l' || p[2] == 'L'))
                return PORT_RQ_REASON_SWAP_ERROR;
        }
    }
    return PORT_RQ_REASON_NONE;
}

struct PortRqLifecycle
{
    int state;
    int reason;               // why it is rebinding, or failed
    unsigned rebindStartMs;   // the rebind's start, in foreground time (a pause starts it again)
    unsigned nextTryMs;
    unsigned backoffMs;
    unsigned attempts;
    unsigned lastLogMs;
    unsigned rebinds;         // finished rebinds (telemetry)

    void Init()
    {
        state = PORT_RQ_RUNNING;
        reason = PORT_RQ_REASON_NONE;
        rebindStartMs = nextTryMs = lastLogMs = 0;
        backoffMs = PORT_RQ_BACKOFF_MIN_MS;
        attempts = rebinds = 0;
    }

    void StartRebind(int why, unsigned now)
    {
        state = PORT_RQ_REBINDING;
        reason = why;
        rebindStartMs = now;
        nextTryMs = now;
        lastLogMs = now;
        backoffMs = PORT_RQ_BACKOFF_MIN_MS;
        attempts = 0;
    }

    // what the thread does now. paused: IsAndroidPaused; kill: KillGraphicsThread; now: a monotonic clock in ms
    PortRqAction Step(bool paused, bool kill, unsigned now)
    {
        if (kill)
            return PORT_RQ_EXIT;
        if (state == PORT_RQ_FAILED)
            return PORT_RQ_FAIL;
        if (paused)
        {
            // a pause cancels a rebind, and its budget with it
            state = PORT_RQ_PAUSED;
            return PORT_RQ_PARK;
        }
        if (state == PORT_RQ_PAUSED)
            StartRebind(PORT_RQ_REASON_RESUME, now);
        if (state == PORT_RQ_REBINDING)
        {
            if (now - rebindStartMs >= PORT_RQ_REBIND_BUDGET_MS)
            {
                state = PORT_RQ_FAILED;
                reason = PORT_RQ_REASON_BUDGET;
                return PORT_RQ_FAIL;
            }
            if ((int)(now - nextTryMs) >= 0)
                return PORT_RQ_TRY_BIND;
            return PORT_RQ_PARK;
        }
        return PORT_RQ_PROCESS;
    }

    // after a TRY_BIND: both there, running again; else the next try after a longer wait (20 ms doubling to 250 ms)
    void BindResult(bool contextBound, bool surfaceReady, unsigned now)
    {
        if (state != PORT_RQ_REBINDING)
            return;
        if (contextBound && surfaceReady)
        {
            state = PORT_RQ_RUNNING;
            reason = PORT_RQ_REASON_NONE;
            rebinds++;
            return;
        }
        attempts++;
        nextTryMs = now + backoffMs;
        backoffMs = backoffMs * 2 > PORT_RQ_BACKOFF_MAX_MS ? PORT_RQ_BACKOFF_MAX_MS : backoffMs * 2;
    }

    // a running queue found its swap failed, or the context or the surface gone: rebind. A lost context is not made
    // again by binding (SDL owns it): it fails at once, with its reason
    void Lost(int why, unsigned now)
    {
        if (state != PORT_RQ_RUNNING)
            return;
        if (why == PORT_RQ_REASON_EGL_CONTEXT_LOST)
        {
            state = PORT_RQ_FAILED;
            reason = why;
            return;
        }
        StartRebind(why, now);
    }

    // a rebind line every 2 s
    bool ShouldLog(unsigned now)
    {
        if (state != PORT_RQ_REBINDING || now - lastLogMs < PORT_RQ_REBIND_LOG_MS)
            return false;
        lastLogMs = now;
        return true;
    }
};

// the hang watchdog's reading of a stalled main thread: true when the queue is parked for a pause (intentional, by
// the activity's lifecycle), not stuck
inline bool PortRqStallIsLifecyclePause(int state, bool androidPaused)
{
    return androidPaused || state == PORT_RQ_PAUSED;
}

// EOL 73 P04: Generation-based pause/resume handshake preventing stale acknowledgements across rapid
// pause/resume cycles, eliminating 500ms UI stalls when the render thread is not alive/failed, and
// allowing command-loop yield so EGL context detaches promptly even when the render queue is full.
struct PortRqPauseHandshake
{
    unsigned requestGen;
    unsigned ackGen;
    unsigned surfaceGen;
    bool threadAlive;

    void Init()
    {
        requestGen = 0;
        ackGen = 0;
        surfaceGen = 0;
        threadAlive = false;
    }

    unsigned RequestPause()
    {
        return ++requestGen;
    }

    unsigned RequestResume()
    {
        return ++surfaceGen;
    }

    bool IsPauseWaitSatisfied(unsigned targetGen, int lifecycleState) const
    {
        if (!threadAlive || lifecycleState == PORT_RQ_FAILED)
            return true;
        return (int)(ackGen - targetGen) >= 0;
    }

    bool NeedsPauseAck(int beforeState, int afterState, unsigned seenRequestGen) const
    {
        if (afterState != PORT_RQ_PAUSED)
            return false;
        return beforeState != PORT_RQ_PAUSED || (int)(seenRequestGen - ackGen) > 0;
    }

    void AcknowledgePause(unsigned seenRequestGen)
    {
        if ((int)(seenRequestGen - ackGen) > 0)
            ackGen = seenRequestGen;
    }

    static inline bool ShouldYieldQueue(bool paused, bool kill)
    {
        return paused || kill;
    }
};

// EOL 74 P01: Unambiguous command-drain status and barrier-completion contract shared directly by
// RenderQueue.cpp (GraphicsThread) and host behavioral/stress tests. Prevents premature Reset(),
// premature SetSafe(), dropped commands, and premature Flush/Finish semaphore posts on cooperative yield.
enum PortRqProcessStatus
{
    PORT_RQ_PROC_NO_WORK = 0,
    PORT_RQ_PROC_DRAINED = 1,
    PORT_RQ_PROC_YIELDED_PAUSE = 2,
    PORT_RQ_PROC_ABORTED_KILL = 3,
    PORT_RQ_PROC_FAILED = 4
};

enum PortRqBarrierResult
{
    PORT_RQ_BARRIER_COMPLETED = 0,
    PORT_RQ_BARRIER_DEFERRED = 1,
    PORT_RQ_BARRIER_ABORTED = 2
};

inline const char *PortRqProcessStatusName(int status)
{
    switch (status)
    {
    case PORT_RQ_PROC_NO_WORK: return "no_work";
    case PORT_RQ_PROC_DRAINED: return "drained";
    case PORT_RQ_PROC_YIELDED_PAUSE: return "yielded_pause";
    case PORT_RQ_PROC_ABORTED_KILL: return "aborted_kill";
    case PORT_RQ_PROC_FAILED: return "failed";
    default: return "?";
    }
}

inline bool PortRqMayCompleteBarrier(PortRqProcessStatus status, bool cursorReachedLimit, bool paused, bool kill,
                                     bool failed)
{
    if (failed || kill || paused)
        return false;
    if (status != PORT_RQ_PROC_DRAINED && status != PORT_RQ_PROC_NO_WORK)
        return false;
    return cursorReachedLimit;
}

// Distinguishes surface recreation (same GL context generation -> safe to resume pending commands) from actual
// GL context loss/recreation (new context generation -> must NOT replay commands referencing dead GL handles).
inline bool PortRqContextCompatibleAfterRebind(unsigned prevContextGen, unsigned newContextGen, bool hasPendingWork)
{
    if (!hasPendingWork || prevContextGen == 0u)
        return true;
    return newContextGen == prevContextGen;
}

// Shared Flush barrier state machine used directly by RenderQueue.cpp and tests:
// Only calls setSafe -> reset -> clearFlag -> postSem when ProcessEx() drained completely to limit without pause/kill/fail.
template <typename DrainFn, typename AtLimitFn, typename BoolFn, typename VoidFn>
inline PortRqBarrierResult PortRqExecuteFlushBarrier(DrainFn drainFn, AtLimitFn atLimitFn, BoolFn isPausedFn,
                                                     BoolFn isKillFn, BoolFn isFailedFn, VoidFn setSafeFn,
                                                     VoidFn resetFn, VoidFn clearFlagFn, VoidFn postSemFn)
{
    const PortRqProcessStatus st = drainFn();
    const bool paused = isPausedFn();
    const bool kill = isKillFn();
    const bool failed = isFailedFn();
    if (!PortRqMayCompleteBarrier(st, atLimitFn(), paused, kill, failed))
    {
        if (kill || failed || st == PORT_RQ_PROC_ABORTED_KILL || st == PORT_RQ_PROC_FAILED)
            return PORT_RQ_BARRIER_ABORTED;
        return PORT_RQ_BARRIER_DEFERRED;
    }
    setSafeFn();
    resetFn();
    clearFlagFn();
    postSemFn();
    return PORT_RQ_BARRIER_COMPLETED;
}

// Shared Finish barrier state machine used directly by RenderQueue.cpp and tests:
// Only clears finishQueue and posts GraphicsFinishSemaphore when every published command has executed.
template <typename DrainFn, typename AtLimitFn, typename BoolFn, typename VoidFn>
inline PortRqBarrierResult PortRqExecuteFinishBarrier(DrainFn drainFn, AtLimitFn atLimitFn, BoolFn isPausedFn,
                                                      BoolFn isKillFn, BoolFn isFailedFn, VoidFn clearFlagFn,
                                                      VoidFn postSemFn)
{
    const PortRqProcessStatus st = drainFn();
    const bool paused = isPausedFn();
    const bool kill = isKillFn();
    const bool failed = isFailedFn();
    if (!PortRqMayCompleteBarrier(st, atLimitFn(), paused, kill, failed))
    {
        if (kill || failed || st == PORT_RQ_PROC_ABORTED_KILL || st == PORT_RQ_PROC_FAILED)
            return PORT_RQ_BARRIER_ABORTED;
        return PORT_RQ_BARRIER_DEFERRED;
    }
    clearFlagFn();
    postSemFn();
    return PORT_RQ_BARRIER_COMPLETED;
}
