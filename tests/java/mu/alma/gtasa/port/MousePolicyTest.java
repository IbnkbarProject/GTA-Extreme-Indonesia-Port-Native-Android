// PRODUCTION: MousePolicy.java
package mu.alma.gtasa.port;

import java.nio.file.Files;
import java.nio.file.Paths;
import static mu.alma.gtasa.port.MousePolicy.Mode.*;

public final class MousePolicyTest {
    private static void check(MousePolicy p, MousePolicy.Mode expect) {
        Check.that(p.mode()==expect, "expected "+expect+" got "+p.mode());
        Check.that(p.capture()==(expect==MOUSE_CAPTURED_PLAY),"capture in play only");
        Check.that(p.arrow()==(expect==MOUSE_FRONTEND || expect==MOUSE_OVERLAY || expect==MOUSE_FREE),
                "one OS arrow in UI only");
    }
    public static void main(String[] args) throws Exception {
        Check.begin("Mouse capture, Android menus and touch ownership","REG-303");
        MousePolicy p=new MousePolicy();
        check(p,TOUCH);
        for (int i=0; i<32; i++) {
            boolean foreground=(i&1)!=0, menu=(i&2)!=0, overlay=(i&4)!=0, free=(i&8)!=0, mouse=(i&16)!=0;
            p.reset();
            if(free) p.toggle();
            if(mouse) p.physicalEvent();
            p.update(foreground,menu,overlay);
            check(p,!foreground || !mouse ? TOUCH : overlay ? MOUSE_OVERLAY : menu ? MOUSE_FRONTEND
                    : free ? MOUSE_FREE : MOUSE_CAPTURED_PLAY);
            p.update(false,false,false);
            check(p,TOUCH);
            Check.that(!p.free(),"no free latch after losing focus");
            p.update(true,true,false);
            check(p,TOUCH);
        }
        p.physicalEvent();
        p.update(true,false,false); check(p,MOUSE_CAPTURED_PLAY);
        p.update(true,true,false); check(p,MOUSE_FRONTEND);
        p.update(true,true,true); check(p,MOUSE_OVERLAY);
        p.update(true,false,false); check(p,MOUSE_CAPTURED_PLAY);
        p.toggle(); p.update(true,false,false); check(p,MOUSE_FREE);
        p.update(true,false,true); check(p,MOUSE_OVERLAY);
        p.update(true,false,false); check(p,MOUSE_FREE);
        p.reset(); p.update(true,true,false); check(p,TOUCH);
        String dir="port/android/app/src/main/java/";
        String game=Files.readString(Paths.get(dir+"mu/alma/gtasa/port/GameActivity.java"));
        String sdl=Files.readString(Paths.get(dir+"org/libsdl/app/SDLActivity.java"));
        Check.that(game.contains("dispatchGenericMotionEvent(") && game.contains("onCapturedPointerEvent(")
                && game.contains("onPointerCaptureChange(") && game.contains("TOOL_TYPE_FINGER")
                && game.contains("SOURCE_MOUSE_RELATIVE") && game.contains("controls.mouseMenu(")
                && game.contains("controls.dispatchTouchEvent(local)") && game.contains("KEYCODE_BREAK")
                && game.contains("controls.setPointerIcon(icon)") && game.contains("mSurface.setPointerIcon(icon)")
                && sdl.contains("mSingleton.ownsAndroidPointer()"),"mouse routing, both surfaces and SDL");
        Check.finish("MousePolicyTest");
    }
}
