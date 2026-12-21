#include "harness.h"
#include "swim_steering.h"
#include <math.h>

int main()
{
    CASE("Surface and dive: dragging has priority even at full stick deflection", "SWIM-01");
    for (int x=-128;x<=128;x+=8)
    {
        CHECK(PortSwimYaw((float)x, 3.f, 1.f)==0.f);
        CHECK(PortSwimYaw((float)x,-3.f, 1.f)==0.f);
        CHECK_NEAR(PortSwimYaw((float)x,0,1),-PortSwimYaw((float)-x,0,1),1e-6f);
    }
    CASE("No idle drift or paused turn, turn speed independent of refresh", "SWIM-02");
    CHECK(PortSwimYaw(20,0,1)==0.f);
    CHECK(PortSwimYaw(128,0,0)==0.f);
    CHECK(PortSwimYaw(100,0,1)<0.f && PortSwimYaw(-100,0,1)>0.f);
    CHECK_NEAR(PortSwimYaw(128,0,8),-0.135f,1e-6f);
    for (int fps=30;fps<=120;fps+=30)
        CHECK_NEAR(PortSwimYaw(128,0,50.f/fps)*fps,-2.25f,1e-5f);
    return gtaind_test::Finish("swim_steering");
}
