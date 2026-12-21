// REG-003 Atomic preemption, REG-004 CLEO execution budget. Production header: port/linux/platform/cleo_budget.h.
#include "harness.h"
#include "cleo_budget.h"

int main()
{
    using namespace port_cleo_budget;

    CASE("under the limit a thread keeps running", "REG-004");
    {
        Gate g;
        CHECK(!g.MustYield(10, false, false));
        CHECK(!g.Pending());
    }

    CASE("limit reached outside AND/OR: yields at once", "REG-003,REG-004");
    {
        Gate g;
        CHECK(g.MustYield(2500, true, false));
        CHECK(g.Pending());
    }

    CASE("limit reached inside AND/OR: waits for the block to close", "REG-003");
    {
        Gate g;
        CHECK(!g.MustYield(2500, true, true));
        CHECK(g.Pending());
        CHECK(!g.MustYield(2501, false, true));  // still pending, block open
        CHECK(g.MustYield(2502, false, false));  // block closed: yield
    }

    CASE("a block that never closes is still cut kAndOrMaxSteps after the limit", "REG-003,REG-004");
    {
        Gate g;
        CHECK(!g.MustYield(1000, true, true));
        CHECK(!g.MustYield(1000 + kAndOrMaxSteps - 1, false, true));
        CHECK(g.MustYield(1000 + kAndOrMaxSteps, false, true));
    }

    CASE("thread limits: decrypt burst, grace, HUD budget", "REG-004");
    {
        long budget = 8, hud = 12, decrypt = 100, grace = 2;
        CHECK_EQ(ThreadLimitNs(false, true, budget, hud, decrypt, grace), decrypt);
        CHECK_EQ(ThreadLimitNs(false, false, budget, hud, decrypt, grace), budget + grace);
        CHECK_EQ(ThreadLimitNs(true, false, budget, hud, decrypt, grace), hud);
        CHECK_EQ(ThreadLimitNs(true, false, budget, (long)5, decrypt, grace), budget + grace);
    }

    return gtaind_test::Finish("cleo_budget");
}
