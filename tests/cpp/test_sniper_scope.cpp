// REG-052 Sniper scope black mask, XF-26/27 (scope x HUD / overlay geometry). Production header: sniper_scope.h.
#include "harness.h"
#include "sniper_scope.h"

namespace {

// every pixel centre on a coarse grid plus the edges around the scope is covered (no world showing between)
bool NoGap(float w, float h, float multX, float multY, float size, long *uncovered)
{
    PortSniperScope s;
    PortSniperScopeCompute(w, h, multX, multY, size, &s);
    long miss = 0;
    for (int y = 0; y < (int)h; y += 3)
        for (int x = 0; x < (int)w; x += 3)
            if (!PortSniperScopeCovers(s, x + 0.5f, y + 0.5f))
                miss++;
    // the columns right at the texture's edges
    for (int y = 0; y < (int)h; y++)
    {
        for (int dx = -2; dx <= 2; dx++)
        {
            float l = (float)floor(s.bounds.x0) + dx + 0.5f, r = (float)floor(s.bounds.x1) + dx + 0.5f;
            if (l >= 0 && l < w && !PortSniperScopeCovers(s, l, y + 0.5f))
                miss++;
            if (r >= 0 && r < w && !PortSniperScopeCovers(s, r, y + 0.5f))
                miss++;
        }
    }
    *uncovered = miss;
    return miss == 0;
}

}  // namespace

int main()
{
    // the HUD multiplier the widescreen fix uses: by the screen's height (448-unit HUD)
    const float size = 210.0f;  // a representative HUD_SNIPER_SCOPE_SIZE-like half extent in HUD units

    CASE("1600x720 (the v53 gap screenshot): no uncovered pixel", "REG-052,XF-26");
    {
        long miss = -1;
        CHECK(NoGap(1600, 720, 720.0f / 448.0f, 720.0f / 448.0f, size, &miss));
        CHECK_EQ(miss, 0L);
    }

    CASE("1920x1080 and 2400x1080: no uncovered pixel", "REG-052,XF-26");
    {
        long miss = -1;
        CHECK(NoGap(1920, 1080, 1080.0f / 448.0f, 1080.0f / 448.0f, size, &miss));
        CHECK(NoGap(2400, 1080, 1080.0f / 448.0f, 1080.0f / 448.0f, size, &miss));
    }

    CASE("quadrants are centred hw/2 from the centre with half size hw/2, flipped right/bottom", "REG-052");
    {
        PortSniperScope s;
        PortSniperScopeCompute(1600, 720, 2.0f, 2.0f, 100.0f, &s);
        CHECK_NEAR(s.hw, 200.0, 1e-4);
        CHECK_NEAR(s.quad[0].x, 800.0 - 100.0, 1e-4);
        CHECK_NEAR(s.quad[3].x, 800.0 + 100.0, 1e-4);
        CHECK_NEAR(s.quad[3].y, 360.0 + 100.0, 1e-4);
        CHECK(!s.quad[0].flipX && s.quad[1].flipX && !s.quad[1].flipY && s.quad[2].flipY);
    }

    CASE("borders overlap the texture by 1 px and are dropped when empty", "REG-052");
    {
        PortSniperScope s;
        PortSniperScopeCompute(1000, 1000, 1.0f, 1.0f, 600.0f, &s);  // texture larger than the viewport
        CHECK_EQ(s.numMask, 0);
        PortSniperScopeCompute(1600, 720, 1.0f, 1.0f, 200.0f, &s);
        CHECK(s.numMask >= 2);
        CHECK_NEAR(s.mask[0].x1, floor(s.bounds.x0) + 1.0, 1e-4);
    }

    return gtaind_test::Finish("sniper_scope");
}
