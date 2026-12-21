// REG-018 Black screen and render recovery, REG-042 Render lifecycle, XF-37 pause/resume x render context.
// Production header: render_lifecycle.h.
#include "harness.h"
#include "render_lifecycle.h"

int main()
{
    CASE("running processes frames; kill exits at once", "REG-042");
    {
        PortRqLifecycle q;
        q.Init();
        CHECK_EQ(q.Step(false, false, 0), PORT_RQ_PROCESS);
        CHECK_EQ(q.Step(false, true, 0), PORT_RQ_EXIT);
    }

    CASE("pause parks; resume rebinds; no frame until context and surface are both there", "REG-018,REG-042,XF-37");
    {
        PortRqLifecycle q;
        q.Init();
        CHECK_EQ(q.Step(true, false, 100), PORT_RQ_PARK);
        CHECK_EQ(q.state, (int)PORT_RQ_PAUSED);
        CHECK_EQ(q.Step(false, false, 200), PORT_RQ_TRY_BIND);
        q.BindResult(true, false, 200);  // context only
        CHECK_EQ(q.state, (int)PORT_RQ_REBINDING);
        CHECK_EQ(q.Step(false, false, 205), PORT_RQ_PARK);  // backoff 20 ms
        CHECK_EQ(q.Step(false, false, 220), PORT_RQ_TRY_BIND);
        q.BindResult(true, true, 220);
        CHECK_EQ(q.state, (int)PORT_RQ_RUNNING);
        CHECK_EQ(q.rebinds, 1u);
        CHECK_EQ(q.Step(false, false, 221), PORT_RQ_PROCESS);
    }

    CASE("backoff doubles 20 -> 250 ms", "REG-042");
    {
        PortRqLifecycle q;
        q.Init();
        q.StartRebind(PORT_RQ_REASON_NO_SURFACE, 0);
        unsigned now = 0;
        for (int i = 0; i < 6; i++)
            q.BindResult(false, false, now);
        CHECK_EQ(q.backoffMs, (unsigned)PORT_RQ_BACKOFF_MAX_MS);
        CHECK_EQ(q.attempts, 6u);
    }

    CASE("a rebind past 20 s of foreground time fails with RQ_FAILED, never a fake completion", "REG-018");
    {
        PortRqLifecycle q;
        q.Init();
        q.StartRebind(PORT_RQ_REASON_SWAP_ERROR, 1000);
        CHECK_EQ(q.Step(false, false, 1000 + PORT_RQ_REBIND_BUDGET_MS), PORT_RQ_FAIL);
        CHECK_EQ(q.state, (int)PORT_RQ_FAILED);
        CHECK_EQ(q.reason, (int)PORT_RQ_REASON_BUDGET);
        CHECK_EQ(q.Step(false, false, 999999), PORT_RQ_FAIL);
    }

    CASE("a pause during the rebind restarts its budget", "REG-042,XF-37");
    {
        PortRqLifecycle q;
        q.Init();
        q.StartRebind(PORT_RQ_REASON_RESUME, 0);
        CHECK_EQ(q.Step(false, false, 19000), PORT_RQ_TRY_BIND);
        q.BindResult(false, false, 19000);
        CHECK_EQ(q.Step(true, false, 19500), PORT_RQ_PARK);
        CHECK(q.Step(false, false, 40000) != PORT_RQ_FAIL);
    }

    CASE("lost context fails at once; lost surface rebinds", "REG-018");
    {
        PortRqLifecycle q;
        q.Init();
        q.Lost(PORT_RQ_REASON_EGL_BAD_SURFACE, 10);
        CHECK_EQ(q.state, (int)PORT_RQ_REBINDING);
        PortRqLifecycle r;
        r.Init();
        r.Lost(PORT_RQ_REASON_EGL_CONTEXT_LOST, 10);
        CHECK_EQ(r.state, (int)PORT_RQ_FAILED);
    }

    CASE("swap error classification from SDL text and EGL codes", "REG-018");
    {
        CHECK_EQ(PortRqClassifySwap("eglSwapBuffers() failed: EGL_BAD_SURFACE", 0), (int)PORT_RQ_REASON_EGL_BAD_SURFACE);
        CHECK_EQ(PortRqClassifySwap("eglSwapBuffers() failed: EGL_CONTEXT_LOST", 0),
                 (int)PORT_RQ_REASON_EGL_CONTEXT_LOST);
        CHECK_EQ(PortRqClassifySwap("eglSwapBuffers() failed", 0), (int)PORT_RQ_REASON_SWAP_ERROR);
        CHECK_EQ(PortRqClassifySwap("", 0), (int)PORT_RQ_REASON_NONE);
        CHECK_EQ(PortRqClassifySwap(0, 0), (int)PORT_RQ_REASON_NONE);
        CHECK_EQ(PortRqClassifySwap("Parameter 'x' is invalid", 0), (int)PORT_RQ_REASON_NONE);
    }

    CASE("the watchdog reads a lifecycle pause as intentional", "REG-018");
    {
        CHECK(PortRqStallIsLifecyclePause(PORT_RQ_PAUSED, false));
        CHECK(PortRqStallIsLifecyclePause(PORT_RQ_RUNNING, true));
        CHECK(!PortRqStallIsLifecyclePause(PORT_RQ_REBINDING, false));
    }

    CASE("P04 generation handshake prevents stale ack on rapid pause/resume & immediate return when not alive", "RQ-P04-01");
    {
        PortRqPauseHandshake hs;
        hs.Init();
        // Before render thread starts: pause wait must return immediately (no 500ms UI stall)
        unsigned g0 = hs.RequestPause();
        CHECK(hs.IsPauseWaitSatisfied(g0, PORT_RQ_RUNNING));

        hs.threadAlive = true;
        unsigned g1 = hs.RequestPause();
        CHECK(!hs.IsPauseWaitSatisfied(g1, PORT_RQ_RUNNING));
        CHECK(hs.NeedsPauseAck(PORT_RQ_RUNNING, PORT_RQ_PAUSED, g1));
        hs.AcknowledgePause(g1);
        CHECK(hs.IsPauseWaitSatisfied(g1, PORT_RQ_PAUSED));

        // Rapid resume -> pause #2 before thread leaves PAUSED: stale ackGen g1 must NOT satisfy g2!
        hs.RequestResume();
        unsigned g2 = hs.RequestPause();
        CHECK(!hs.IsPauseWaitSatisfied(g2, PORT_RQ_PAUSED));
        CHECK(hs.NeedsPauseAck(PORT_RQ_PAUSED, PORT_RQ_PAUSED, g2));
        hs.AcknowledgePause(g2);
        CHECK(hs.IsPauseWaitSatisfied(g2, PORT_RQ_PAUSED));

        // Queue FAILED or thread dead satisfies waiter immediately
        unsigned g3 = hs.RequestPause();
        CHECK(hs.IsPauseWaitSatisfied(g3, PORT_RQ_FAILED));
        hs.threadAlive = false;
        CHECK(hs.IsPauseWaitSatisfied(g3, PORT_RQ_RUNNING));
        CHECK(PortRqPauseHandshake::ShouldYieldQueue(true, false));
        CHECK(PortRqPauseHandshake::ShouldYieldQueue(false, true));
        CHECK(!PortRqPauseHandshake::ShouldYieldQueue(false, false));
    }

    CASE("P04 1200-transition lifecycle stress test (pause/resume/rebind/surface-loss/kill)", "RQ-P04-02");
    {
        PortRqLifecycle q;
        PortRqPauseHandshake hs;
        q.Init();
        hs.Init();
        hs.threadAlive = true;
        unsigned now = 0;
        unsigned state = 1234567u;
        int pausedFlag = 0;
        int pauseCount = 0, rebindSuccess = 0, surfaceLosses = 0;
        for (int step = 0; step < 1200; ++step)
        {
            state = state * 1664525u + 1013904223u;
            unsigned r = (state >> 16) & 0xffu;
            now += 15u + (r & 31u);
            if (r < 45u)
            {
                pausedFlag = 1;
                unsigned g = hs.RequestPause();
                int before = q.state;
                PortRqAction act = q.Step(true, false, now);
                CHECK_EQ(act, PORT_RQ_PARK);
                CHECK_EQ(q.state, (int)PORT_RQ_PAUSED);
                if (hs.NeedsPauseAck(before, q.state, g))
                    hs.AcknowledgePause(g);
                CHECK(hs.IsPauseWaitSatisfied(g, q.state));
                pauseCount++;
            }
            else if (r < 95u)
            {
                pausedFlag = 0;
                hs.RequestResume();
                PortRqAction act = q.Step(false, false, now);
                if (act == PORT_RQ_TRY_BIND)
                {
                    bool ok = ((r & 1u) == 0u);
                    q.BindResult(true, ok, now);
                    if (ok && q.state == PORT_RQ_RUNNING)
                        rebindSuccess++;
                }
            }
            else if (r < 110u && !pausedFlag && q.state == PORT_RQ_RUNNING)
            {
                q.Lost(PORT_RQ_REASON_EGL_BAD_SURFACE, now);
                CHECK_EQ(q.state, (int)PORT_RQ_REBINDING);
                surfaceLosses++;
            }
            else
            {
                PortRqAction act = q.Step(pausedFlag != 0, false, now);
                if (act == PORT_RQ_TRY_BIND)
                {
                    q.BindResult(true, true, now);
                    if (q.state == PORT_RQ_RUNNING)
                        rebindSuccess++;
                }
                else if (act == PORT_RQ_FAIL)
                {
                    // Recovery via fresh init for continued stress coverage
                    q.Init();
                }
            }
        }
        CHECK(pauseCount > 100);
        CHECK(rebindSuccess > 50);
        CHECK(surfaceLosses > 10);
        // Shutdown while paused exits immediately
        q.Step(true, false, now + 10);
        CHECK_EQ(q.Step(true, true, now + 20), PORT_RQ_EXIT);
    }

    return gtaind_test::Finish("render_lifecycle");
}
