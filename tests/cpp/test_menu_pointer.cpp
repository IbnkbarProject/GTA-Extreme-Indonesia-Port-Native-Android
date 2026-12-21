#include "harness.h"
#include "menu_touch.h"

int main()
{
    using namespace menutouch;
    CASE("Android owns the single arrow in menu, overlay and free mode", "REG-304");
    for (int prev=SOURCE_NONE;prev<=SOURCE_MOUSE;++prev)
        for (int flags=0;flags<4;++flags) {
            bool finger=(flags&1)!=0, motion=(flags&2)!=0;
            CHECK(MenuSource(prev,finger,motion,true)==SOURCE_TOUCH);
            CHECK(MenuSource(prev,finger,motion,false)==NextSource(prev,finger,motion));
        }
    State s;
    Reset(s);
    bool moved=false;
    int x=0,y=0;
    Push(s,HOVER,.5f,.25f);
    CHECK(!Step(s,1920,1080,&moved,&x,&y));
    CHECK(moved && x==960 && y==270);
    Push(s,CLICK,.5f,.25f);
    int down=0;
    for(int i=0;i<12;++i) if(Step(s,1920,1080,&moved,&x,&y)) ++down;
    CHECK(down==kClickFrames);
    Push(s,DRAG_BEGIN,.3f,.4f);
    for(int i=0;i<8;++i) Step(s,1280,720,&moved,&x,&y);
    CHECK(s.phase==HOLD);
    Push(s,CANCEL,0,0);
    CHECK(!Step(s,1280,720,&moved,&x,&y) && !moved && s.phase==IDLE);
    return gtaind_test::Finish("menu_pointer");
}
