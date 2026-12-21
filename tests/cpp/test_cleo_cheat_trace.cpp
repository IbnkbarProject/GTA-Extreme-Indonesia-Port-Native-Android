// P01 FIX 3 (REG-106): port/linux/platform/cleo_cheat_trace.h: a script's cheat test and its match, once each.
#include "harness.h"
#include "cleo_cheat_trace.h"

int main()
{
    using namespace cleo_cheat_trace;
    CASE("first test logged once, a match once, per script and word", "REG-106,REG-079");
    {
        Trace t;
        CHECK_EQ(t.Note("neon_by_DK22", "NEONON", false), (int)EV_FIRST_TEST);
        for (int i = 0; i < 1000; ++i)
            CHECK_EQ(t.Note("neon_by_DK22", "NEONON", false), (int)EV_NONE);
        CHECK_EQ(t.Note("neon_by_DK22", "NEONON", true), (int)EV_FIRST_MATCH);
        CHECK_EQ(t.Note("neon_by_DK22", "NEONON", true), (int)EV_NONE);
        CHECK_EQ(t.Note("neon_by_DK22", "NEONOFF", true), EV_FIRST_TEST | EV_FIRST_MATCH);
        CHECK_EQ(t.Note("other", "NEONON", false), (int)EV_FIRST_TEST);
        CHECK_EQ(t.Entries(), 3);
    }
    CASE("bounded: a full table says so once, then nothing", "REG-106");
    {
        Trace t;
        char word[8] = "W00";
        for (int i = 0; i < kMaxEntries; ++i)
        {
            word[1] = (char)('A' + i / 26);
            word[2] = (char)('A' + i % 26);
            CHECK_EQ(t.Note("s", word, false), (int)EV_FIRST_TEST);
        }
        CHECK_EQ(t.Note("s", "LAST", false), (int)EV_FULL);
        CHECK_EQ(t.Note("s", "LAST2", true), (int)EV_NONE);
        CHECK_EQ(t.Entries(), (int)kMaxEntries);
    }
    CASE("empty or missing names, long names cut safely, Reset", "REG-106");
    {
        Trace t;
        CHECK_EQ(t.Note(0, "X", true), (int)EV_NONE);
        CHECK_EQ(t.Note("s", "", true), (int)EV_NONE);
        CHECK_EQ(t.Note("a_very_long_script_name_beyond_the_table", "ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJ", false),
                 (int)EV_FIRST_TEST);
        CHECK_EQ(t.Note("a_very_long_script_name_beyond_the_table", "ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJ", false),
                 (int)EV_NONE);
        t.Reset();
        CHECK_EQ(t.Entries(), 0);
        CHECK_EQ(t.Note("s", "X", false), (int)EV_FIRST_TEST);
    }
    return gtaind_test::Finish("cleo_cheat_trace");
}
