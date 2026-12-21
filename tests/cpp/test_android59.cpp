#include "harness.h"
#include "world_scale.h"
#include "modloader_policy.h"
#include "pool_controls.h"
#include "native_state.h"

int main()
{
    {
        using namespace native_state;
        CASE("Canopy forward input has a ceiling and never competes with braking", "REG-302");
        CHECK_NEAR(GlideCorrection(CAP_PARACHUTE_CANOPY,-128,.1f),.32f,.0001f);
        CHECK(GlideCorrection(CAP_PARACHUTE_CANOPY,-128,.42f)==0);
        CHECK(GlideCorrection(CAP_PARACHUTE_OPEN_ALLOWED,-128,.1f)==0);
        CHECK(GlideCorrection(CAP_PARACHUTE_CANOPY|CAP_CONTROLS_DISABLED,-128,.1f)==0);
        for (int y=-20;y<=128;++y) CHECK(GlideCorrection(CAP_PARACHUTE_CANOPY,y,.1f)==0);
    }
    CASE("World resolution stays bounded and adapts with hysteresis", "REG-293");
    using namespace world_scale;
    Config c=parse("3,75,45,1,30,1");
    CHECK(c.mode==3 && c.hud && c.sharp==45);
    CHECK(!parse(NULL).mode && !parse("2,39,55,1,30,1").mode && !parse("4,100,0,0,30,1").mode);
    CHECK(!parse("2,50,55,1,35,1").mode && !parse("1,75,0,0,60,1x").mode);
    Control b;
    b.reset(c.ceiling);
    double now=1;
    for (int i=0;i<200;i++) b.tick(c, now+=0.067);
    CHECK(b.scale==40);
    CHECK(!b.tick(c,now+=2) && b.scale==40);
    for (int i=0;i<150;i++) b.tick(c, now+=0.020);
    CHECK(b.scale==40);
    for (int i=0;i<2000;i++) b.tick(c, now+=0.020);
    CHECK(b.scale==75);
    c.dynamic=0;
    for (int i=0;i<60;i++) CHECK(!b.tick(c,now+=0.10));
    for (int w=320;w<=3200;w+=13)
        for (int pct=40;pct<=100;pct+=5) {
            int target=scaled(pct,100,w);
            CHECK(scaled(w,w,target)==target && scaled(0,w,target)==0);
            CHECK(scaled(-w,w,target)==-target);
        }
    CASE("Only the exact nested duplicate follows the switch", "REG-294");
    using port_modloader_policy::HiddenSpbuCopy;
    const char *duplicate="important files/mushala di spbu/gta3.img/laepetrol1a.dff";
    CHECK(HiddenSpbuCopy(duplicate,true,false));
    CHECK(!HiddenSpbuCopy(duplicate,true,true) && !HiddenSpbuCopy(duplicate,false,false));
    CHECK(!HiddenSpbuCopy("important files/mushala di spbu 2/foo",true,false));
    CHECK(!HiddenSpbuCopy("important files/other/foo",true,false));
    CASE("Pool2 only, not the ambient script or ordinary numeric keys", "REG-295");
    CHECK(PortPoolPlayer("POOL2") && PortPoolPlayer("Pool2"));
    CHECK(!PortPoolPlayer("POOL") && !PortPoolPlayer("POOL2X") && !PortPoolPlayer(NULL));
    CHECK(PortPoolButtonForKey(0x60)==17 && PortPoolButtonForKey('0')==-1);
    CHECK(PortPoolButtonForKey(0x10)==14 && PortPoolButtonForKey(0xa0)==14);
    CHECK(PortPoolButtonForKey(32)==16 && PortPoolButtonForKey(13)==15);
    return gtaind_test::Finish("android59");
}
