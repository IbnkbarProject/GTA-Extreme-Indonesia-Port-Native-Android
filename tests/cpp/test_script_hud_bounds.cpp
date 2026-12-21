// Build 69 (P04 / P06 / P07): CLEO script HUD queue bounds, rate-limited diagnostics and viewport scaling.
#include "harness.h"
#include "cleo_diag.h"
#include "display_tuning.h"
#include "script_hud_guard.h"

#include <math.h>
#include <stdio.h>

namespace
{

const unsigned kNumIntroTextLines = 96;
const unsigned kNumIntroRectangles = 128;

}  // namespace

int main()
{
    CASE("IntroTextLines and IntroRectangles reject excess draws cleanly without OOB writes", "P04-BOUNDS");
    {
        cleo_diag::GlobalOnce().Clear();
        for (unsigned i = 0; i < kNumIntroTextLines; i++)
            CHECK(script_hud_guard::CanAppendTextLine(i, kNumIntroTextLines, "RZL-Trainer", "DISPLAY_TEXT"));
        CHECK(!script_hud_guard::CanAppendTextLine(kNumIntroTextLines, kNumIntroTextLines, "RZL-Trainer",
                                                   "DISPLAY_TEXT"));
        CHECK(!script_hud_guard::CanEditPendingTextLine(kNumIntroTextLines, kNumIntroTextLines, "RZL-Trainer",
                                                        "SET_TEXT_COLOUR"));
        CHECK_EQ(script_hud_guard::ClampLineIndex(kNumIntroTextLines, kNumIntroTextLines), kNumIntroTextLines - 1);
        CHECK_EQ(script_hud_guard::ClampLineIndex(5, kNumIntroTextLines), 5u);

        for (unsigned i = 0; i < kNumIntroRectangles; i++)
            CHECK(script_hud_guard::CanAppendRectangle(i, kNumIntroRectangles, "RZL-Trainer", "DRAW_RECT"));
        CHECK(!script_hud_guard::CanAppendRectangle(kNumIntroRectangles, kNumIntroRectangles, "RZL-Trainer",
                                                    "DRAW_RECT"));
    }

    CASE("cleo_diag rate limits duplicate events and caps unique records", "P06-DIAG");
    {
        cleo_diag::OnceLog log;
        CHECK(log.Note("[cleo-render] ", "site_a", "queue full once"));
        CHECK(!log.Note("[cleo-render] ", "site_a", "queue full spam"));
        CHECK_EQ(log.Count(), (size_t)1);

        char key[32];
        for (int i = 0; i < 200; i++)
        {
            snprintf(key, sizeof(key), "key_%d", i);
            log.Note("[pcbridge] ", key, "event %d", i);
        }
        CHECK_EQ(log.Count(), (size_t)cleo_diag::kMaxDedupKeys);
        log.Clear();
        CHECK_EQ(log.Count(), (size_t)0);
    }

    CASE("HUD virtual 640x448 projection scales cleanly across 4:3, 16:9, 20:9 and ultrawide", "P04-VIEWPORTS");
    {
        const struct
        {
            int w;
            int h;
        } viewports[] = {
            {640, 480},    // 4:3
            {1280, 720},   // 16:9
            {2400, 1080},  // 20:9
            {2560, 1080},  // ~21:9 ultrawide
        };
        for (size_t i = 0; i < sizeof(viewports) / sizeof(viewports[0]); i++)
        {
            float sx = (float)viewports[i].w / 640.0f;
            float sy = (float)viewports[i].h / 448.0f;
            CHECK(sx > 0.5f && sy > 0.5f);
            float baseAspect = (float)viewports[i].w / (float)viewports[i].h;
            float asp100 = display_tuning::ProjectionAspect(baseAspect, 100);
            float asp90 = display_tuning::ProjectionAspect(baseAspect, 90);
            CHECK(fabsf(asp100 - baseAspect) < 1e-5f);
            CHECK(asp90 > asp100);
        }
    }

    return gtaind_test::Finish("script_hud_bounds");
}
