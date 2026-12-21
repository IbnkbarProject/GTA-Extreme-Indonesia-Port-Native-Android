// REG-034 Streaming priority counter, REG-035 Dependency scheduling, REG-036 Pending TXD/IFP, REG-037 queue progress.
// Production header: stream_dependency.h.
#include "harness.h"
#include "stream_dependency.h"

int main()
{
    CASE("dependency classification (a TXD in the other channel is waited for)", "REG-035,REG-036");
    {
        CHECK_EQ(PortClassifyDep(PORT_SI_LOADED, false), PORT_DEP_READY);
        CHECK_EQ(PortClassifyDep(PORT_SI_LOADING, true), PORT_DEP_SAME_BATCH);
        CHECK_EQ(PortClassifyDep(PORT_SI_LOADING, false), PORT_DEP_IN_FLIGHT);
        CHECK_EQ(PortClassifyDep(PORT_SI_LOADING_LARGEFILE, true), PORT_DEP_IN_FLIGHT);
        CHECK_EQ(PortClassifyDep(PORT_SI_LOADREQUESTED, false), PORT_DEP_QUEUED);
        CHECK_EQ(PortClassifyDep(PORT_SI_NOTLOADED, false), PORT_DEP_NEED_REQUEST);
        CHECK_EQ(PortClassifyDep(77, false), PORT_DEP_INVALID);
        CHECK(PortDepAllowsRead(PORT_DEP_READY) && PortDepAllowsRead(PORT_DEP_SAME_BATCH));
        CHECK(!PortDepAllowsRead(PORT_DEP_IN_FLIGHT) && !PortDepAllowsRead(PORT_DEP_QUEUED));
    }

    CASE("TXD slot -1 and past the pool are invalid", "REG-036");
    {
        CHECK(!PortValidSlot(-1, 5000));
        CHECK(!PortValidSlot(5000, 5000));
        CHECK(PortValidSlot(0, 5000) && PortValidSlot(4999, 5000));
    }

    CASE("hints: queued deps recorded once, overflow counted, flights capped", "REG-035,REG-037");
    {
        PortDepHints h;
        h.Reset();
        for (int i = 0; i < PORT_DEP_HINTS + 3; i++)
            h.Note(PORT_BLOCK_QUEUED, 100 + i);
        h.Note(PORT_BLOCK_QUEUED, 100);
        CHECK_EQ(h.count, PORT_DEP_HINTS);
        CHECK_EQ(h.overflow, 3u);
        CHECK_EQ(h.queued, (unsigned)(PORT_DEP_HINTS + 4));
        for (int i = 0; i < 12; i++)
            h.Note(PORT_BLOCK_IN_FLIGHT, 7);
        CHECK_EQ(h.flightCount, 1);
        CHECK_EQ(h.inFlight, 12u);
    }

    CASE("no priority candidate: wait only on a fresh in-flight read, else walk all", "REG-034,REG-037");
    {
        PortDepHints h;
        h.Reset();
        CHECK_EQ(PortDecideNoPriorityCandidate(0, h, false), PORT_PRI_WALK_ALL);
        h.Note(PORT_BLOCK_IN_FLIGHT, 3);
        CHECK_EQ(PortDecideNoPriorityCandidate(2, h, false), PORT_PRI_WAIT);
        CHECK_EQ(PortDecideNoPriorityCandidate(2, h, true), PORT_PRI_WALK_ALL);
        h.Note(PORT_BLOCK_QUEUED, 9);
        CHECK_EQ(PortDecideNoPriorityCandidate(2, h, false), PORT_PRI_WALK_ALL);
    }

    CASE("in-flight wait goes stale after its limit (2000 ms), wrap-safe", "REG-037");
    {
        PortInFlightWatch w;
        w.Clear();
        CHECK(!w.Stale(0xFFFFFF00u, PORT_INFLIGHT_WAIT_MS));
        CHECK(!w.Stale(0xFFFFFF00u + PORT_INFLIGHT_WAIT_MS, PORT_INFLIGHT_WAIT_MS));
        CHECK(w.Stale(0xFFFFFF00u + PORT_INFLIGHT_WAIT_MS + 1, PORT_INFLIGHT_WAIT_MS));
    }

    CASE("priority counter resync and batch gate", "REG-034");
    {
        CHECK_EQ(PortResyncPriorityCount(-3), 0);
        CHECK_EQ(PortResyncPriorityCount(4), 4);
        CHECK(PortBatchStopsAtNonPriority(true, 2, false));
        CHECK(!PortBatchStopsAtNonPriority(false, 2, false));
        CHECK(!PortBatchStopsAtNonPriority(true, 0, false));
        CHECK(!PortBatchStopsAtNonPriority(true, 2, true));
    }

    return gtaind_test::Finish("stream_dependency");
}
