// P02 (REG-107): stream_telemetry.h's PortCatchUpPacer: the catch-up's overshoot past its 4 ms budget.
// A simulated frame runs passes as streaming.cpp does (the test before a pass, the pass, Note) with pass costs from a
// fixed sequence that holds the v54 5033D outlier (a 39.4 ms DFF conversion) among sub-millisecond passes.
#include "harness.h"
#include "stream_telemetry.h"

static const uint64_t kBudget = 4000000ULL, kMs = 1000000ULL;

struct Result
{
    uint64_t worstOvershoot, overshootSum, passes;
};

// costs: each pass's cost in turn (the last repeats); frames: how many frames; pacer: the v55 rule, else v54's (the
// time test alone)
static Result Run(const uint64_t *costs, int n, int frames, bool pacer)
{
    PortCatchUpPacer p;
    p.Reset();
    Result r = {0, 0, 0};
    int next = 0;
    for (int f = 0; f < frames; ++f)
    {
        p.Frame();
        uint64_t elapsed = 0;
        for (int pass = 0; pass < 12; ++pass)
        {
            bool go = pacer ? p.MayStart(elapsed, kBudget) : elapsed <= kBudget;
            if (!go)
                break;
            uint64_t cost = costs[next < n ? next : n - 1];
            ++next;
            elapsed += cost;
            p.Note(cost);
            r.passes++;
        }
        if (elapsed > kBudget)
        {
            uint64_t over = elapsed - kBudget;
            r.overshootSum += over;
            if (over > r.worstOvershoot)
                r.worstOvershoot = over;
        }
    }
    return r;
}

int main()
{
    CASE("idle pacer: every pass fits, like v54", "REG-107");
    {
        PortCatchUpPacer p;
        p.Reset();
        CHECK(p.MayStart(0, kBudget));
        CHECK(p.MayStart(3 * kMs, kBudget));
        CHECK(!p.MayStart(kBudget, kBudget));
        CHECK(!p.MayStart(5 * kMs, kBudget));
    }
    CASE("a pass's cost is remembered and fades by 1/8 a frame", "REG-107");
    {
        PortCatchUpPacer p;
        p.Reset();
        p.Note(39400000ULL);
        CHECK(!p.MayStart(0, kBudget));  // no 39 ms pass is started into a 4 ms frame right after one
        int frames = 0;
        while (!p.MayStart(0, kBudget) && frames < 100)
        {
            p.Frame();
            ++frames;
        }
        CHECK(frames >= 10 && frames <= 25);  // it rests, then streams again (never forever)
        p.Note(500000ULL);  // a smaller pass does not lower the peak
        CHECK(p.estimateNs > 500000ULL);
    }
    CASE("the remaining budget must hold the estimate", "REG-107");
    {
        PortCatchUpPacer p;
        p.Reset();
        p.Note(1500000ULL);
        CHECK(p.MayStart(2 * kMs, kBudget));
        CHECK(p.MayStart(2500000ULL, kBudget));
        CHECK(!p.MayStart(2600000ULL, kBudget));
    }
    CASE("5033D-like sequence: overshoot bounded, streaming continues", "REG-107");
    {
        // 30 s at 60 fps of a busy stretch: small passes with a long conversion now and then (the 5141 line: 154
        // passes, longest 39.40 ms; 5026's longest dff conversion 22.61 ms)
        static uint64_t costs[4000];
        for (int i = 0; i < 4000; ++i)
            costs[i] = (uint64_t)(200000 + (i * 7919) % 900000);  // 0.2-1.1 ms passes
        costs[17] = 39400000ULL;
        costs[1500] = 22600000ULL;
        costs[3100] = 39400000ULL;
        Result old = Run(costs, 4000, 1800, false), now = Run(costs, 4000, 1800, true);
        printf("    v54 rule: worst %.2f ms, total %.1f ms, passes %u; v55: worst %.2f ms, total %.1f ms, "
               "passes %u\n",
               old.worstOvershoot / 1e6, old.overshootSum / 1e6, (unsigned)old.passes, now.worstOvershoot / 1e6,
               now.overshootSum / 1e6, (unsigned)now.passes);
        CHECK(now.overshootSum < old.overshootSum / 2);
        CHECK(now.passes * 10 > old.passes * 8);  // the catch-up still does at least 80% of its passes
        // small passes alone never overshoot by more than one small pass's cost
        uint64_t small[8] = {900000, 800000, 1100000, 700000, 1000000, 950000, 600000, 1050000};
        Result s = Run(small, 8, 300, true);
        CHECK(s.worstOvershoot == 0);
    }
    return gtaind_test::Finish("stream_pacing");
}
