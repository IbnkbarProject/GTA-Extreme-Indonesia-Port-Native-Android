// v1.1.0 (56) P05 (REG-246..249): port/linux/platform/aerial_policy.h, the renderer's model requests in the sky, and
// its guarded call sites (Renderer.cpp) and opt-in trace. A flight: a helicopter takes off, crosses the rooftops,
// hovers at the 50 m edge, comes down and lands; CJ jumps out, falls and opens a parachute (on foot: never "in the
// sky", PC's test wants a vehicle).
#include "harness.h"
#include "aerial_policy.h"

#include <stdio.h>
#include <stdlib.h>
#include <string>

namespace
{

std::string Read(const std::string &path)
{
    std::string text;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return text;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        for (size_t i = 0; i < n; i++)
            if (buf[i] != '\r')
                text += buf[i];
    fclose(f);
    return text;
}

// the repository this test was compiled from (__FILE__): main.c and the Java sources
std::string Root(const char *rel)
{
    std::string self = __FILE__;
    for (size_t i = 0; i < self.size(); i++)
        if (self[i] == '\\')
            self[i] = '/';
    size_t at = self.rfind("/tests/cpp/");
    if (at == std::string::npos)
        return "";
    return Read(self.substr(0, at) + "/" + rel);
}

// the game's source as run_all.py gives it (a cppsrc mutation's copy), else the repository's
std::string Game(const char *rel)  // relative to src/
{
    const char *root = getenv("GTAIND_GAME_SRC");
    if (root)
        return Read(std::string(root) + "/" + rel);
    return Root((std::string("src/") + rel).c_str());
}

// the platform source the suite was built from (a cpp mutation's copy)
std::string Platform(const char *name)
{
    const char *root = getenv("GTAIND_PLATFORM_SRC");
    return Read(std::string(root ? root : ".") + "/" + name);
}

bool Has(const std::string &text, const char *what)
{
    return text.find(what) != std::string::npos;
}

std::string Between(const std::string &text, const std::string &from, const std::string &to)
{
    size_t a = text.find(from);
    if (a == std::string::npos)
        return "";
    size_t b = text.find(to, a + from.size());
    return b == std::string::npos ? "" : text.substr(a, b - a);
}

aerial_policy::Frame At(unsigned long long ms, bool sky, float x = 0, float y = 0, float vx = 0, float vy = 0,
                        long long used = 100, long long available = 400)
{
    aerial_policy::Frame f;
    f.nowMs = ms;
    f.pcInTheSky = sky;
    f.camX = x;
    f.camY = y;
    f.velX = vx;
    f.velY = vy;
    f.memoryUsed = used;
    f.memoryAvailable = available;
    return f;
}

}  // namespace

int main()
{
    using namespace aerial_policy;

    CASE("on the ground and the first kEnterMs in the sky: as the game; then near and ahead only, bounded", "REG-246");
    {
        Policy p;
        CHECK(!p.Begin(At(1000, false)));
        CHECK(!p.Active());
        CHECK_EQ(p.Decide(5000, 5000, false), (int)GROUND);  // far, but on the ground: the game's own rules
        CHECK(Requests(GROUND));
        CHECK(!p.Begin(At(1100, true)));  // PC says sky: not long enough yet
        CHECK(!p.Active());
        CHECK_EQ(p.Decide(5000, 5000, false), (int)GROUND);
        CHECK(!p.Begin(At(1100 + kEnterMs - 1, true)));
        CHECK(p.Begin(At(1100 + kEnterMs, true)));  // entered
        CHECK(p.Active());
        CHECK_EQ(p.Enters(), 1u);
        CHECK_EQ(p.Decide(100, 0, false), (int)NEAR);
        CHECK_EQ(p.Decide(0, kNearRadius - 1, false), (int)NEAR);
        CHECK_EQ(p.Decide(0, kNearRadius + 1, false), (int)FAR_AWAY);  // PC's answer for the far ones
        CHECK(!Requests(FAR_AWAY));
        CHECK_EQ(p.Decide(3000, 3000, true), (int)FAR_AWAY);  // a far loaded one is left to the streamer
        CHECK_EQ(p.Decide(10, 10, true), (int)TOUCH);         // a near loaded one: touched, no budget
        int asked = 2;                                        // two NEAR above
        while (asked < 1000 && p.Decide(20, 20, false) == NEAR)  // bounded: a broken budget fails, not hangs
            asked++;
        CHECK_EQ(asked, kBudgetPerFrame);
        CHECK_EQ(p.Decide(20, 20, false), (int)NO_BUDGET);
        CHECK_EQ(p.Decide(20, 20, true), (int)TOUCH);  // touching still goes
        CHECK(!p.Begin(At(1600, true)));               // the next frame: a new budget
        CHECK_EQ(p.Decide(20, 20, false), (int)NEAR);
        CHECK(p.Begin(At(1700, false)));  // left the sky at once
        CHECK(!p.Active());
        CHECK(!p.Begin(At(1750, true)));  // and needs kEnterMs again
        CHECK(!p.Active());
    }

    CASE("look ahead: where the helicopter will be in kLookAheadS s, capped at kMaxLookAhead; memory pressure",
         "REG-247");
    {
        Policy p;
        const unsigned long long t0 = 1000;  // a clock past 0 (0 is "not yet")
        p.Begin(At(t0, true, 1000, 1000, 40, 0));
        p.Begin(At(t0 + kEnterMs, true, 1000, 1000, 40, 0));  // 40 m/s east
        CHECK(p.Active());
        CHECK(p.AheadX() > 1000 + 40 * kLookAheadS - 0.5f && p.AheadX() < 1000 + 40 * kLookAheadS + 0.5f);
        CHECK_EQ(p.Decide(1000 + 200, 1000, false), (int)AHEAD);  // the rooftop it is heading for
        CHECK_EQ(p.Decide(1000 - 200, 1000, false), (int)FAR_AWAY);  // behind it
        p.Begin(At(t0 + kEnterMs + 20, true, 0, 0, 300, 400));  // 500 m/s: capped
        float ax = p.AheadX(), ay = p.AheadY();
        float len = Policy::Sqrt(ax * ax + ay * ay);
        CHECK(len > kMaxLookAhead - 0.5f && len < kMaxLookAhead + 0.5f);
        CHECK(Policy::Sqrt(16.0f) > 3.999f && Policy::Sqrt(16.0f) < 4.001f);
        CHECK(Policy::Sqrt(0.25f) > 0.4999f && Policy::Sqrt(0.25f) < 0.5001f);
        CHECK(Policy::Sqrt(0.0f) == 0.0f && Policy::Sqrt(-4.0f) == 0.0f);
        // memory: over kMemoryPressure of the budget, nothing new; touching goes on
        p.Begin(At(t0 + kEnterMs + 40, true, 0, 0, 0, 0, 86, 100));
        CHECK_EQ(p.Decide(10, 10, false), (int)MEMORY);
        CHECK_EQ(p.Decide(10, 10, true), (int)TOUCH);
        p.Begin(At(t0 + kEnterMs + 60, true, 0, 0, 0, 0, 85, 100));
        CHECK_EQ(p.Decide(10, 10, false), (int)NEAR);
        p.Begin(At(t0 + kEnterMs + 80, true, 0, 0, 0, 0, 999, 0));  // no budget known: no pressure claimed
        CHECK_EQ(p.Decide(10, 10, false), (int)NEAR);
        CHECK(std::string(AnswerName(MEMORY)) == "memory" && std::string(AnswerName(ANSWER_COUNT)) == "?");
    }

    CASE("a flight: take-off, rooftops, a hover at the edge, landing, a jump and a parachute", "REG-248");
    {
        Policy p;
        unsigned long long t = 0;
        int flips = 0, requested = 0, groundFrames = 0;
        // take-off: 2 s at 30 FPS climbing, PC's test true from frame 20
        for (int i = 0; i < 60; i++, t += 33)
        {
            flips += p.Begin(At(t, i >= 20, 0, 0, 0, 0)) ? 1 : 0;
            requested += Requests(p.Decide(30, 30, false)) ? 1 : 0;
        }
        CHECK(p.Active());
        // rooftops: 6 s east at 30 m/s; buildings 60 m ahead, 400 m to the side
        int ahead = 0, side = 0;
        for (int i = 0; i < 180; i++, t += 33)
        {
            float x = i * 1.0f;
            flips += p.Begin(At(t, true, x, 0, 30, 0)) ? 1 : 0;
            ahead += Requests(p.Decide(x + 60, 0, false)) ? 1 : 0;
            side += Requests(p.Decide(x, 400, false)) ? 1 : 0;
        }
        CHECK_EQ(ahead, 180);
        CHECK_EQ(side, 0);
        // a hover at the 50 m edge: PC's test flips every 5 frames; the policy leaves at once and does not come back
        // until kEnterMs of sky: at most one entry in this second
        unsigned enters = p.Enters();
        for (int i = 0; i < 30; i++, t += 33)
        {
            p.Begin(At(t, (i / 5) % 2 == 1, 180, 0));
            requested += Requests(p.Decide(5000, 0, false)) ? 1 : 0;  // a far one: requested while not active
        }
        CHECK(p.Enters() - enters <= 1);
        // landing and the jump: on foot, falling and under a parachute, PC's test is false: the ground's rules
        for (int i = 0; i < 90; i++, t += 33)
        {
            p.Begin(At(t, false, 180, 0, 0, 0));
            groundFrames += p.Decide(5000, 0, false) == GROUND ? 1 : 0;
        }
        CHECK_EQ(groundFrames, 90);
        CHECK(!p.Active());
        CHECK(flips >= 1);
        CHECK(requested > 0);
    }

    CASE("wiring: guarded call sites, PC's code kept in #else, no loading priority in the sky, trace off by default",
         "REG-249");
    {
        std::string r = Game("Game/Core/Renderer.cpp");
        CHECK(!r.empty());
        std::string frame = Between(r, "ms_lowLodDistScale = CTimeCycle::GetLODMultiplier() * ms_lowLodDistScale;",
                                    "CMirrors::BeforeConstructRenderList();");
        CHECK(Has(frame, "#if defined(PLATFORM_LINUX)"));
        CHECK(Has(frame, "PortAerialFrame(ms_bInTheSky, skyCamera.x, skyCamera.y, skySpeed.x, skySpeed.y"));
        CHECK(Has(frame, "GetMoveSpeed() * 50.0f"));
        std::string stream = Between(r, "case ENTITY_STREAM_MODEL:", "case ENTITY_VISIBLE:");
        CHECK(Has(stream, "ms_bInTheSky &&\n                        PortAerialActive())"));
        CHECK(Has(stream, "CStreaming::RequestModel(pEntity->GetModelIndex(), 0);\n                        break;"));
        std::string sky = Between(stream, "PortAerialActive())", "break;");
        CHECK(!Has(sky, "m_loadingPriority"));  // never raised up there
        CHECK(Has(stream, "#else\n                    if (!CStreaming::IsStreamingDisabled() && pEntity->GetIsOnScreen() && "
                          "!ms_bInTheSky)\n#endif"));  // PC's line, kept
        std::string perf = Platform("perf_tuning.cpp");
        CHECK(Has(perf, "const char *v = getenv(\"GTASA_PORT_AERIAL_TRACE\");"));
        CHECK(Has(perf, "gAerialTrace = v && !strcmp(v, \"1\") ? 1 : 0;"));
        CHECK(Has(perf, "static const unsigned kAerialMaxLines = 600;"));
        CHECK(Has(Between(perf, "static void AerialLog(", "}"), "if (gAerialLines >= kAerialMaxLines)\n        return;"));
        CHECK(Has(Between(perf, "bool PortAerialMayRequest(", "}"), "aerial_policy::Requests(gAerial.Decide(x, y, loaded))"));
        std::string main = Root("port/android/app/src/main/cpp/main.c");
        CHECK(!main.empty() && !perf.empty());
        CHECK(Has(main, "setenv(\"GTASA_PORT_AERIAL_TRACE\", value, 1);"));
        std::string gate = Root("port/android/app/src/main/java/mu/alma/gtasa/port/GateActivity.java");
        CHECK(Has(gate, "out.append(\"aerial_trace=\").append(prefs.getBoolean(LauncherSettings.KEY_AERIAL_TRACE, false)"));
        // the streamer's own height rule (LODs only above 50 m) is the game's: not changed
        std::string st = Game("Game/Renderer/streaming.cpp");
        CHECK(Has(st, "        if (height < 50.0f)\n        {\n            if (CRenderer::ms_bRenderOutsideTunnels)\n"
                      "                AddModelsToRequestList(TheCamera.GetPosition(), 0);"));
    }
    return gtaind_test::Finish("aerial_policy");
}
