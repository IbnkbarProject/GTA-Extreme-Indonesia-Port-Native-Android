#include "harness.h"
#include "shadow_policy.h"
#include <stdlib.h>
#include <fstream>
#include <sstream>
#include <string>

// Compile the actual Android setting reader and frame handoff against controlled launch values.
static const char *setting;
static int preset = -1;
extern "C" int PortPerfPresetShadows() { return preset; }
static const char *TestSetting(const char *name)
{
    return strcmp(name, "GTASA_PORT_SHADOWS") == 0 ? setting : NULL;
}
#define __ANDROID__ 1
#define getenv TestSetting
#include "shadow_quality.cpp"
#undef getenv
#undef __ANDROID__

static std::string Game(const char *name)
{
    const char *root = getenv("GTAIND_GAME_SRC");
    std::ifstream f((std::string(root ? root : "src") + "/Game/" + name).c_str());
    std::ostringstream text;
    text << f.rdbuf();
    return text.str();
}

int main()
{
    using namespace shadow_policy;
    CASE("Manual OFF wins over preset, live changes apply only at frame boundaries", "REG-291");
    CHECK(ReadShadowQuality() == 1);
    preset = 2;
    CHECK(ReadShadowQuality() == 2);
    setting = "low";
    CHECK(ReadShadowQuality() == 1);
    setting = "off";
    CHECK(PortShadowQuality() == 0);
    CHECK(!PortBeginShadowFrame());
    for (int n = 0; n < 200; ++n) {
        int was = PortShadowQuality();
        int next = (n * 2 + 2) % 3;
        PortSetShadowQuality(1);
        PortSetShadowQuality(next);
        CHECK(PortRequestedShadowQuality() == next);
        CHECK(PortShadowQuality() == was);
        CHECK(PortBeginShadowFrame() == (was != next));
        CHECK(PortShadowQuality() == next);
        CHECK(PortRequestedShadowQuality() == next);
        CHECK(!PortBeginShadowFrame());
        CHECK(Cameras(next) == (next == 2));
    }
    PortSetShadowQuality(-1);
    PortBeginShadowFrame();
    CHECK(PortShadowQuality() == 0);
    PortSetShadowQuality(3);
    PortBeginShadowFrame();
    CHECK(PortShadowQuality() == 2);

    CASE("LOW keeps a compact orthogonal patch around the feet in every sun direction", "REG-290");
    for (int angle = 0; angle < 360; ++angle) {
        const float r = angle * 0.01745329252f;
        for (int i = 0; i <= 100; ++i) {
            float x = cosf(r) * (i * 0.01f), y = sinf(r) * (i * 0.01f);
            Contact c = PedContact(x, y);
            float d = c.frontX * c.frontX + c.frontY * c.frontY;
            CHECK(d > 0.22f && d < 0.47f);
            CHECK(fabs(c.sideX * c.sideX + c.sideY * c.sideY - 0.1764f) < 0.0001f);
            CHECK(fabs(c.frontX * c.sideX + c.frontY * c.sideY) < 0.0001f);
            CHECK(c.frontX * c.sideY - c.frontY * c.sideX < -0.19f);
            CHECK(c.dx * x + c.dy * y <= 0.0f);
            CHECK(c.dx * c.dx + c.dy * c.dy < d * 0.16f);
        }
    }
    CASE("No car shadow on OFF, LOW includes parked vehicles, HIGH keeps PC routing", "REG-290");
    for (int m = 0; m < 4; ++m) {
        CHECK(!DynamicCar(0, m & 1, m & 2));
        CHECK(DynamicCar(1, m & 1, m & 2));
        CHECK(DynamicCar(2, m & 1, m & 2) == (m != 0));
    }
    CASE("Mode changes clear the old queue before pre-render and release all camera owners", "REG-291");
    const std::string mainSrc = Game("Core/Main.cpp");
    size_t frame = mainSrc.find("if (PortBeginShadowFrame())");
    size_t reset = mainSrc.find("CShadows::ShadowsStoredToBeRendered = 0;", frame);
    CHECK(frame < reset && reset < mainSrc.find("CRenderer::PreRender();", frame));
    const std::string rt = Game("Renderer/RealTimeShadow.cpp");
    size_t update = rt.find("void CRealTimeShadowManager::Update()");
    size_t skip = rt.find("if (!shadow_policy::Cameras(PortShadowQuality()))", update);
    size_t detach = rt.find("ReturnRealTimeShadow(m_pRealTimeShadows[i]);", skip);
    size_t destroy = rt.find("Exit();", detach);
    CHECK(update < skip && skip < detach && detach < destroy && destroy < rt.find("m_pRealTimeShadows[i]->Update();", update));
    const std::string ped = Game("Peds/Ped.cpp");
    CHECK(ped.find("if (pedShadowQuality != 0 &&") != std::string::npos);
    CHECK(ped.find("shouldUseRealTimeShadow = false;") < ped.find("if (shouldUseRealTimeShadow)"));
    const std::string s = Game("Renderer/Shadows.cpp");
    CHECK(s.find("shadow_policy::PedContact(sun.x, sun.y)") != std::string::npos);
    CHECK(s.find("shadow_policy::DynamicCar(PortShadowQuality()") != std::string::npos);
    return gtaind_test::Finish("shadow_modes");
}
