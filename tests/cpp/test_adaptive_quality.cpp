// P02 (REG-108): adaptive_quality.h: OFF by default, 10 s windows, hysteresis, 30 s cooldown, suppressed windows.
#include "harness.h"
#include "adaptive_quality.h"

using namespace adaptive_quality;

// seconds of 1 s samples at fps frames a second; returns how many level changes happened
static int Feed(Controller &c, int seconds, unsigned fps, bool suppressed = false)
{
    int changes = 0;
    for (int i = 0; i < seconds; ++i)
        changes += c.Sample(1000.0, fps, suppressed) ? 1 : 0;
    return changes;
}

int main()
{
    CASE("OFF: nothing moves however slow", "REG-108");
    {
        Controller c;
        CHECK(!c.Enabled());
        CHECK_EQ(Feed(c, 600, 12), 0);
        CHECK_EQ(c.Level(), 0);
        CHECK(DrawDistScale(c.Level()) == 1.0f && GrassDensityScale(c.Level()) == 1.0f);
    }
    CASE("ON: slow lowers one level per window, then waits the cooldown", "REG-108");
    {
        Controller c;
        c.Reset(true);
        CHECK_EQ(Feed(c, 9, 20), 0);  // no decision before a full 10 s window
        CHECK_EQ(Feed(c, 1, 20), 1);
        CHECK_EQ(c.Level(), 1);
        CHECK_EQ(Feed(c, 29, 20), 0);  // cooldown: 30 s
        CHECK_EQ(Feed(c, 1, 20), 1);
        CHECK_EQ(c.Level(), 2);
        CHECK_EQ(Feed(c, 300, 10), 0);  // never past the lightest level
        CHECK_EQ(c.Level(), 2);
    }
    CASE("hysteresis: between the bands nothing moves", "REG-108");
    {
        Controller c;
        c.Reset(true);
        CHECK_EQ(Feed(c, 10, 20), 1);
        CHECK_EQ(Feed(c, 300, 32), 0);  // 31 ms: inside 26.7..38.3 ms
        CHECK_EQ(Feed(c, 300, 28), 0);  // 35.7 ms: inside
        CHECK_EQ(c.Level(), 1);
        CHECK_EQ(Feed(c, 40, 45), 1);  // 22 ms: back up
        CHECK_EQ(c.Level(), 0);
    }
    CASE("suppressed windows are thrown away whole", "REG-108");
    {
        Controller c;
        c.Reset(true);
        for (int w = 0; w < 10; ++w)
        {
            CHECK_EQ(Feed(c, 9, 10), 0);
            CHECK_EQ(Feed(c, 1, 10, true), 0);  // one cutscene/loading/DYOM second in each window
        }
        CHECK_EQ(c.Level(), 0);
        CHECK_EQ(Feed(c, 100, 10, true), 0);
        CHECK_EQ(c.Level(), 0);
    }
    CASE("no oscillation on a frame rate at a band's edge, Reset restores the preset", "REG-108");
    {
        Controller c;
        c.Reset(true);
        int changes = 0;
        for (int i = 0; i < 1200; ++i)
            changes += c.Sample(1000.0, (i / 10) % 2 ? 29 : 27, false) ? 1 : 0;  // 34.5 / 37 ms
        CHECK_EQ(changes, 0);
        CHECK_EQ(Feed(c, 10, 15), 1);
        c.Reset(true);
        CHECK_EQ(c.Level(), 0);
        CHECK(c.Sample(0.0, 0, false) == false);
    }
    return gtaind_test::Finish("adaptive_quality");
}
