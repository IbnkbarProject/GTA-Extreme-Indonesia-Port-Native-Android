// EOL 74 P01: Behavioral & 10,000-transition stress tests for RenderQueue Flush/Finish barrier completion
// using the exact production functions in render_lifecycle.h (PortRqExecuteFlushBarrier, PortRqExecuteFinishBarrier,
// PortRqMayCompleteBarrier, PortRqContextCompatibleAfterRebind, PortRqLifecycle, PortRqPauseHandshake).
#include "harness.h"
#include "render_lifecycle.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

namespace
{

struct MockQueue
{
    std::vector<uint32_t> cmds;
    size_t renderIdx;
    bool flushQueue;
    bool finishQueue;
    bool paused;
    bool kill;
    bool failed;
    int pauseAtExecuted;  // trigger pause when executed.size() == pauseAtExecuted (-1 = disabled)
    int killAtExecuted;   // trigger kill when executed.size() == killAtExecuted (-1 = disabled)
    int setSafeCalls;
    int resetCalls;
    int flushPosts;
    int finishPosts;
    std::vector<uint32_t> executed;

    MockQueue()
        : renderIdx(0), flushQueue(false), finishQueue(false), paused(false), kill(false), failed(false),
          pauseAtExecuted(-1), killAtExecuted(-1), setSafeCalls(0), resetCalls(0), flushPosts(0), finishPosts(0)
    {
    }

    void PushCommands(uint32_t firstId, size_t count)
    {
        for (size_t i = 0; i < count; ++i)
            cmds.push_back(firstId + (uint32_t)i);
    }

    PortRqProcessStatus ProcessEx()
    {
        if (failed)
            return PORT_RQ_PROC_FAILED;
        bool ranAny = false;
        size_t cur = renderIdx;
        while (true)
        {
            if (kill)
            {
                renderIdx = cur;
                return PORT_RQ_PROC_ABORTED_KILL;
            }
            if (paused)
            {
                renderIdx = cur;
                return PORT_RQ_PROC_YIELDED_PAUSE;
            }
            size_t limit = cmds.size();
            if (cur >= limit)
                break;
            unsigned batchCmds = 0;
            while (cur < limit)
            {
                executed.push_back(cmds[cur]);
                cur++;
                ranAny = true;
                if (pauseAtExecuted >= 0 && (int)executed.size() == pauseAtExecuted)
                {
                    paused = true;
                    pauseAtExecuted = -1;
                }
                if (killAtExecuted >= 0 && (int)executed.size() == killAtExecuted)
                {
                    kill = true;
                    killAtExecuted = -1;
                }
                if ((++batchCmds & 63u) == 0u)
                {
                    if (kill)
                    {
                        renderIdx = cur;
                        return PORT_RQ_PROC_ABORTED_KILL;
                    }
                    if (paused)
                    {
                        renderIdx = cur;
                        return PORT_RQ_PROC_YIELDED_PAUSE;
                    }
                }
            }
            renderIdx = cur;
        }
        return ranAny ? PORT_RQ_PROC_DRAINED : PORT_RQ_PROC_NO_WORK;
    }
};

MockQueue *gQ = NULL;

PortRqProcessStatus CbDrain() { return gQ->ProcessEx(); }
bool CbAtLimit() { return gQ->renderIdx >= gQ->cmds.size(); }
bool CbPaused() { return gQ->paused; }
bool CbKill() { return gQ->kill; }
bool CbFailed() { return gQ->failed; }
void CbSetSafe() { gQ->setSafeCalls++; }
void CbReset()
{
    gQ->resetCalls++;
    gQ->cmds.clear();
    gQ->renderIdx = 0;
}
void CbClearFlush() { gQ->flushQueue = false; }
void CbPostFlush() { gQ->flushPosts++; }
void CbClearFinish() { gQ->finishQueue = false; }
void CbPostFinish() { gQ->finishPosts++; }

std::string ReadRendererFile(const char *rel)
{
    const char *base = getenv("GTAIND_RENDERER_SRC");
    std::string path = (base && base[0]) ? std::string(base) + "/" + rel : std::string("port/linux/renderer/") + rel;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return std::string();
    std::string out;
    char buf[4096];
    size_t n = 0;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        out.append(buf, n);
    fclose(f);
    return out;
}

void VerifyExactSequence(const std::vector<uint32_t> &exec, uint32_t startId, size_t count)
{
    CHECK_EQ(exec.size(), count);
    for (size_t i = 0; i < exec.size() && i < count; ++i)
        CHECK_EQ(exec[i], startId + (uint32_t)i);
}

}  // namespace

int main()
{
    CASE("Reproducer: Flush with 128 cmds paused at cmd 64 defers Reset/SetSafe/Post and completes 128/128 on resume",
         "RQ74-01");
    {
        MockQueue q;
        gQ = &q;
        q.PushCommands(1, 128);
        q.flushQueue = true;
        q.pauseAtExecuted = 64;

        PortRqBarrierResult r1 = PortRqExecuteFlushBarrier(CbDrain, CbAtLimit, CbPaused, CbKill, CbFailed, CbSetSafe,
                                                           CbReset, CbClearFlush, CbPostFlush);
        CHECK_EQ((int)r1, (int)PORT_RQ_BARRIER_DEFERRED);
        CHECK(!PortRqMayCompleteBarrier(PORT_RQ_PROC_YIELDED_PAUSE, true, false, false, false));
        CHECK(!PortRqMayCompleteBarrier(PORT_RQ_PROC_ABORTED_KILL, true, false, false, false));
        CHECK(PortRqMayCompleteBarrier(PORT_RQ_PROC_DRAINED, true, false, false, false));
        CHECK_EQ((int)q.executed.size(), 64);
        CHECK_EQ((int)(q.cmds.size() - q.renderIdx), 64);
        CHECK(q.flushQueue);
        CHECK_EQ(q.flushPosts, 0);
        CHECK_EQ(q.resetCalls, 0);
        CHECK_EQ(q.setSafeCalls, 0);

        // Resume on same GL context generation -> remaining 64 commands drain, then Reset/SetSafe/Post run once!
        q.paused = false;
        PortRqBarrierResult r2 = PortRqExecuteFlushBarrier(CbDrain, CbAtLimit, CbPaused, CbKill, CbFailed, CbSetSafe,
                                                           CbReset, CbClearFlush, CbPostFlush);
        CHECK_EQ((int)r2, (int)PORT_RQ_BARRIER_COMPLETED);
        CHECK(!q.flushQueue);
        CHECK_EQ(q.flushPosts, 1);
        CHECK_EQ(q.resetCalls, 1);
        CHECK_EQ(q.setSafeCalls, 1);
        CHECK_EQ((int)q.cmds.size(), 0);
        VerifyExactSequence(q.executed, 1, 128);
        gQ = NULL;
    }

    CASE("Reproducer: Finish with 128 cmds paused at cmd 64 defers Post and completes 128/128 on resume", "RQ74-02");
    {
        MockQueue q;
        gQ = &q;
        q.PushCommands(1001, 128);
        q.finishQueue = true;
        q.pauseAtExecuted = 64;

        PortRqBarrierResult r1 = PortRqExecuteFinishBarrier(CbDrain, CbAtLimit, CbPaused, CbKill, CbFailed,
                                                            CbClearFinish, CbPostFinish);
        CHECK_EQ((int)r1, (int)PORT_RQ_BARRIER_DEFERRED);
        CHECK(!PortRqMayCompleteBarrier(PORT_RQ_PROC_YIELDED_PAUSE, true, false, false, false));
        CHECK(!PortRqMayCompleteBarrier(PORT_RQ_PROC_ABORTED_KILL, true, false, false, false));
        CHECK(PortRqMayCompleteBarrier(PORT_RQ_PROC_DRAINED, true, false, false, false));
        CHECK_EQ((int)q.executed.size(), 64);
        CHECK_EQ((int)(q.cmds.size() - q.renderIdx), 64);
        CHECK(q.finishQueue);
        CHECK_EQ(q.finishPosts, 0);

        q.paused = false;
        PortRqBarrierResult r2 = PortRqExecuteFinishBarrier(CbDrain, CbAtLimit, CbPaused, CbKill, CbFailed,
                                                            CbClearFinish, CbPostFinish);
        CHECK_EQ((int)r2, (int)PORT_RQ_BARRIER_COMPLETED);
        CHECK(!q.finishQueue);
        CHECK_EQ(q.finishPosts, 1);
        VerifyExactSequence(q.executed, 1001, 128);
        gQ = NULL;
    }

    CASE("Boundary sizes (0, 1, 63, 64, 65, 127, 128, 129, 1024) with pause before/at/after last cmd", "RQ74-03");
    {
        const size_t sizes[] = {0, 1, 63, 64, 65, 127, 128, 129, 1024};
        for (size_t si = 0; si < sizeof(sizes) / sizeof(sizes[0]); ++si)
        {
            const size_t n = sizes[si];
            MockQueue q;
            gQ = &q;
            q.PushCommands(1, n);
            q.flushQueue = true;
            if (n > 0)
                q.pauseAtExecuted = (int)n;  // pause right on last command before barrier commit!

            PortRqBarrierResult r1 = PortRqExecuteFlushBarrier(CbDrain, CbAtLimit, CbPaused, CbKill, CbFailed,
                                                               CbSetSafe, CbReset, CbClearFlush, CbPostFlush);
            if (n == 0)
            {
                CHECK_EQ((int)r1, (int)PORT_RQ_BARRIER_COMPLETED);
                CHECK_EQ(q.flushPosts, 1);
            }
            else
            {
                CHECK_EQ((int)r1, (int)PORT_RQ_BARRIER_DEFERRED);
                CHECK_EQ(q.flushPosts, 0);
                CHECK_EQ(q.resetCalls, 0);
                // Resume -> NO duplicate command execution, barrier completes cleanly!
                q.paused = false;
                PortRqBarrierResult r2 = PortRqExecuteFlushBarrier(CbDrain, CbAtLimit, CbPaused, CbKill, CbFailed,
                                                                   CbSetSafe, CbReset, CbClearFlush, CbPostFlush);
                CHECK_EQ((int)r2, (int)PORT_RQ_BARRIER_COMPLETED);
                CHECK_EQ(q.flushPosts, 1);
                CHECK_EQ(q.resetCalls, 1);
                VerifyExactSequence(q.executed, 1, n);
            }
            gQ = NULL;
        }
    }

    CASE("Shutdown or context loss aborts pending Flush/Finish without fake success or Reset", "RQ74-04");
    {
        MockQueue q;
        gQ = &q;
        q.PushCommands(1, 128);
        q.flushQueue = true;
        q.killAtExecuted = 64;

        PortRqBarrierResult r = PortRqExecuteFlushBarrier(CbDrain, CbAtLimit, CbPaused, CbKill, CbFailed, CbSetSafe,
                                                          CbReset, CbClearFlush, CbPostFlush);
        CHECK_EQ((int)r, (int)PORT_RQ_BARRIER_ABORTED);
        CHECK_EQ(q.flushPosts, 0);
        CHECK_EQ(q.resetCalls, 0);
        CHECK_EQ(q.setSafeCalls, 0);

        // Context generation check: same context -> safe to resume pending; new context -> must fail!
        CHECK(PortRqContextCompatibleAfterRebind(1u, 1u, true));
        CHECK(!PortRqContextCompatibleAfterRebind(1u, 2u, true));
        CHECK(PortRqContextCompatibleAfterRebind(1u, 2u, false));
        gQ = NULL;
    }

    CASE("10,000 randomized deterministic interleavings: 0 lost, 0 duplicate, 0 premature ack/reset", "RQ74-05");
    {
        MockQueue q;
        gQ = &q;
        PortRqLifecycle life;
        PortRqPauseHandshake hs;
        life.Init();
        hs.Init();
        hs.threadAlive = true;

        uint32_t nextId = 1u;
        uint32_t expectedNextExec = 1u;
        unsigned rng = 0x51a7beefu;
        unsigned now = 0u;
        int completedFlushes = 0, completedFinishes = 0, deferredCount = 0;

        for (int step = 0; step < 10000; ++step)
        {
            rng = rng * 1664525u + 1013904223u;
            unsigned r = (rng >> 16) & 0xffu;
            now += 10u + (r & 15u);

            // Producer pushes commands if no barrier is already waiting
            if (!q.flushQueue && !q.finishQueue && r < 140u)
            {
                size_t count = (size_t)(1u + (r % 95u));
                q.PushCommands(nextId, count);
                nextId += (uint32_t)count;
                if ((r & 3u) == 0u)
                    q.flushQueue = true;
                else if ((r & 3u) == 1u)
                    q.finishQueue = true;
            }

            // Random pause/resume toggling
            if (r >= 210u && r < 235u)
            {
                q.paused = true;
                unsigned g = hs.RequestPause();
                int before = life.state;
                life.Step(true, false, now);
                if (hs.NeedsPauseAck(before, life.state, g))
                    hs.AcknowledgePause(g);
                CHECK(hs.IsPauseWaitSatisfied(g, life.state));
            }
            else if (r >= 235u)
            {
                q.paused = false;
                hs.RequestResume();
            }

            // GraphicsThread tick
            PortRqAction act = life.Step(q.paused, false, now);
            if (act == PORT_RQ_TRY_BIND)
            {
                life.BindResult(true, true, now);
            }
            else if (act == PORT_RQ_PROCESS)
            {
                if ((r & 7u) == 0u && q.cmds.size() > q.renderIdx)
                    q.pauseAtExecuted = (int)q.executed.size() + 64;
                if (q.flushQueue)
                {
                    int beforePosts = q.flushPosts;
                    PortRqBarrierResult br = PortRqExecuteFlushBarrier(CbDrain, CbAtLimit, CbPaused, CbKill, CbFailed,
                                                                       CbSetSafe, CbReset, CbClearFlush, CbPostFlush);
                    if (br == PORT_RQ_BARRIER_COMPLETED)
                    {
                        completedFlushes++;
                        CHECK_EQ(q.flushPosts, beforePosts + 1);
                        CHECK_EQ((int)q.cmds.size(), 0);
                        CHECK_EQ(expectedNextExec + (uint32_t)q.executed.size(), nextId);
                        for (size_t i = 0; i < q.executed.size(); ++i)
                        {
                            CHECK_EQ(q.executed[i], expectedNextExec);
                            expectedNextExec++;
                        }
                        q.executed.clear();
                    }
                    else if (br == PORT_RQ_BARRIER_DEFERRED)
                    {
                        deferredCount++;
                        CHECK_EQ(q.flushPosts, beforePosts);
                        CHECK(q.flushQueue);
                    }
                }
                else if (q.finishQueue)
                {
                    int beforePosts = q.finishPosts;
                    PortRqBarrierResult br = PortRqExecuteFinishBarrier(CbDrain, CbAtLimit, CbPaused, CbKill, CbFailed,
                                                                        CbClearFinish, CbPostFinish);
                    if (br == PORT_RQ_BARRIER_COMPLETED)
                    {
                        completedFinishes++;
                        CHECK_EQ(q.finishPosts, beforePosts + 1);
                        CHECK(q.renderIdx == q.cmds.size());
                        for (size_t i = 0; i < q.executed.size(); ++i)
                        {
                            CHECK_EQ(q.executed[i], expectedNextExec);
                            expectedNextExec++;
                        }
                        q.executed.clear();
                        // Safe queue trim since all executed
                        q.cmds.clear();
                        q.renderIdx = 0;
                    }
                    else if (br == PORT_RQ_BARRIER_DEFERRED)
                    {
                        deferredCount++;
                        CHECK_EQ(q.finishPosts, beforePosts);
                        CHECK(q.finishQueue);
                    }
                }
                else
                {
                    q.ProcessEx();
                }
            }
        }

        // Final drain after unpausing: every single published command must execute in exact order!
        q.paused = false;
        q.pauseAtExecuted = -1;
        if (life.state != PORT_RQ_RUNNING)
        {
            life.Step(false, false, now + 100);
            life.BindResult(true, true, now + 100);
        }
        if (q.flushQueue)
            CHECK_EQ((int)PortRqExecuteFlushBarrier(CbDrain, CbAtLimit, CbPaused, CbKill, CbFailed, CbSetSafe, CbReset,
                                                    CbClearFlush, CbPostFlush),
                     (int)PORT_RQ_BARRIER_COMPLETED);
        else if (q.finishQueue)
            CHECK_EQ((int)PortRqExecuteFinishBarrier(CbDrain, CbAtLimit, CbPaused, CbKill, CbFailed, CbClearFinish,
                                                     CbPostFinish),
                     (int)PORT_RQ_BARRIER_COMPLETED);
        else
            q.ProcessEx();

        for (size_t i = 0; i < q.executed.size(); ++i)
        {
            CHECK_EQ(q.executed[i], expectedNextExec);
            expectedNextExec++;
        }
        CHECK_EQ(expectedNextExec, nextId);
        CHECK(completedFlushes > 200);
        CHECK(completedFinishes > 200);
        CHECK(deferredCount > 20);
        gQ = NULL;
    }

    CASE("Production RenderQueue.cpp wiring uses ProcessEx & shared barrier helpers", "RQ74-06");
    {
        const std::string rq = ReadRendererFile("RWMBR/SDK/rq/RenderQueue.cpp");
        CHECK(rq.find("RenderQueue::ProcessEx()") != std::string::npos);
        CHECK(rq.find("PortRqExecuteFlushBarrier(") != std::string::npos);
        CHECK(rq.find("PortRqExecuteFinishBarrier(") != std::string::npos);
        CHECK(rq.find("PortRqContextCompatibleAfterRebind(") != std::string::npos);
    }

    return gtaind_test::Finish("render_queue_completion");
}
