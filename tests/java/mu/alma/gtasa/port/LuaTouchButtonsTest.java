// PRODUCTION: LuaTouchButtons.java
package mu.alma.gtasa.port;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.ArrayList;
import java.util.List;

/**
 * v1.1.0 (55) P10: the Lua buttons' Android side (REG-183..REG-184): the snapshot, pointer ownership, one release per
 * finger whatever ends it, and the wiring to TouchControlsView, GameActivity and main.c.
 */
public class LuaTouchButtonsTest {
    static final class Sink implements LuaTouchButtons.Sink {
        final List<String> sent = new ArrayList<String>();
        boolean refuse;

        @Override
        public int event(int handle, int action, float x, float y) {
            sent.add(handle + ":" + action + (action == 2 ? "" : String.format(java.util.Locale.ROOT, "@%.2f,%.2f", x, y)));
            return refuse && action == 0 ? 0 : 1;
        }
    }

    static String read(String path) throws Exception {
        return new String(Files.readAllBytes(Paths.get(path)), StandardCharsets.UTF_8).replace("\r\n", "\n");
    }

    public static void main(String[] args) throws Exception {
        Check.begin("the snapshot: moon_touch.h's lines, clamped, bad lines skipped, at most 32", "REG-183");
        String snap = "7\n257\t0.8\t0.5\t0.1\t0.1\t0.75\t1\t1\t0\tLAMPU\n"
                + "513\t-1\t2\t5\t0\tnan\t0\t0\t1\t\nbroken line\n0\t0.1\t0.1\t0.1\t0.1\t1\t0\t0\t0\tX\n";
        List<LuaTouchButtons.Button> b = LuaTouchButtons.parse(snap);
        Check.eq(b.size(), 2, "two buttons (a bad line and handle 0 skipped)");
        Check.that(b.get(0).handle == 257 && b.get(0).toggle && b.get(0).on && !b.get(0).area
                && b.get(0).label.equals("LAMPU") && Math.abs(b.get(0).opacity - 0.75f) < 1e-6, "fields");
        LuaTouchButtons.Button c = b.get(1);
        Check.that(c.w == 1f && c.h == 0.02f && c.x == 0f && c.y == 0.98f && c.opacity == 0.1f && c.area,
                "clamped to the screen: " + c.x + " " + c.y + " " + c.w + " " + c.h + " " + c.opacity);
        StringBuilder many = new StringBuilder("1\n");
        for (int i = 1; i <= 40; i++)
            many.append(i).append("\t0\t0\t0.1\t0.1\t1\t0\t0\t0\tB\n");
        Check.eq(LuaTouchButtons.parse(many.toString()).size(), LuaTouchButtons.MAX_BUTTONS, "at most 32");
        Check.eq(LuaTouchButtons.parse(null).size(), 0, "null");
        Check.eq(LuaTouchButtons.parse("").size(), 0, "empty (suspended)");
        Check.eq(LuaTouchButtons.shownLabel(b.get(0)), "LAMPU ON", "a toggle shows its state");
        Check.eq(LuaTouchButtons.suspendBits(), 4 | 8 | 16 | 32, "the overlay's reasons are 4 and up (1, 2 native)");

        Check.begin("pointers: a press native takes is owned; moves thinned; exactly one release however it ends",
                "REG-184");
        Sink sink = new Sink();
        LuaTouchButtons t = new LuaTouchButtons(sink);
        t.setSize(1000, 500);
        t.load("1\n257\t0.8\t0.5\t0.1\t0.1\t1\t0\t0\t0\tN\n258\t0.1\t0.1\t0.2\t0.2\t1\t0\t0\t0\tM\n");
        Check.that(!t.pointerDown(1, 10, 10), "outside every button: not taken");
        Check.that(t.pointerDown(2, 850, 275) && t.owns(2), "on N: taken");
        Check.eq(sink.sent.get(sink.sent.size() - 1), "257:0@0.50,0.50", "the place inside the button");
        t.pointerMove(2, 850.2f, 275);
        Check.eq(sink.sent.size(), 1, "a tiny move is not sent");
        t.pointerMove(2, 890, 275);
        Check.eq(sink.sent.get(sink.sent.size() - 1), "257:1@0.90,0.50", "a real move is");
        t.pointerMove(2, 2000, 275);
        Check.eq(sink.sent.get(sink.sent.size() - 1), "257:1@1.00,0.50", "out of the button: clamped, still owned");
        t.pointerUp(2);
        t.pointerUp(2);
        t.pointerLost(2);
        int releases = 0;
        for (String s : sink.sent)
            if (s.equals("257:2"))
                releases++;
        Check.eq(releases, 1, "one release for up, up again and lost");
        Check.that(!t.owns(2), "the finger is free");

        sink.sent.clear();
        sink.refuse = true;
        Check.that(!t.pointerDown(3, 850, 275) && !t.owns(3) && sink.sent.size() == 1, "refused by native: not claimed");
        sink.refuse = false;

        sink.sent.clear();
        t.pointerDown(4, 850, 275);
        t.pointerDown(5, 150, 100);
        t.releaseAll();
        t.releaseAll();
        Check.eq(sink.sent.toString(), "[257:0@0.50,0.50, 258:0@0.25,0.50, 257:2, 258:2]",
                "releaseAll (pause, focus, ACTION_CANCEL): each once");
        Check.that(t.ownedPointers().isEmpty(), "nothing owned");

        sink.sent.clear();
        t.pointerDown(6, 850, 275);
        t.load("2\n258\t0.1\t0.1\t0.2\t0.2\t1\t0\t0\t0\tM\n");
        Check.eq(sink.sent.toString(), "[257:0@0.50,0.50, 257:2]", "a button gone from the snapshot lets go of its finger");
        t.load("3\n");
        Check.that(t.empty() && t.hit(150, 150) == null, "suspended: no button to hit");
        LuaTouchButtons z = new LuaTouchButtons(sink);
        z.load("1\n257\t0\t0\t1\t1\t1\t0\t0\t0\tN\n");
        Check.that(z.hit(10, 10) == null, "no size yet: nothing hit");

        Check.begin("wiring: TouchControlsView, GameActivity and main.c", "REG-184");
        String root = System.getProperty("gtaind.javasrc", "port/android/app/src/main/java") + "/mu/alma/gtasa/port/";
        String view = read(root + "TouchControlsView.java");
        String game = read(root + "GameActivity.java");
        String mainc = read("port/android/app/src/main/cpp/main.c");
        int rel = view.indexOf("public void releaseAll()");
        String relBody = view.substring(rel, view.indexOf("\n    }\n", rel));
        Check.that(relBody.contains("luaButtons.releaseAll();"), "releaseAll lets go of the Lua buttons");
        int down = view.indexOf("private void pointerDown(MotionEvent event, int index)");
        String downBody = view.substring(down, view.indexOf("\n    }\n", down));
        int fl = downBody.indexOf("floating.pointerDown(id, x, y)"), lu = downBody.indexOf("luaButtons.pointerDown(id, x, y)"),
                tb = downBody.indexOf("toolbar.pointerDown(id, x, y)"), menu = downBody.indexOf("menu.pointerDown(id, x, y)");
        Check.that(menu >= 0 && menu < fl && fl < lu && lu < tb, "order: menu, floating, Lua, toolbar");
        Check.that(downBody.contains("luaButtonsShown() && luaButtons.pointerDown"), "only when shown");
        Check.that(view.contains("luaButtons.pointerUp(id);") && view.contains("luaButtons.pointerLost(id);")
                && view.contains("luaButtons.pointerMove(id, x, y);"), "up, lost, move");
        int mask = view.indexOf("int luaSuspendMask()");
        String maskBody = view.substring(mask, view.indexOf("\n    }\n", mask));
        Check.that(maskBody.contains("userHidden") && maskBody.contains("cutscene") && maskBody.contains("frontend")
                && maskBody.contains("openMenu() != null") && maskBody.contains("scopeShown"), "the reasons");
        int sync = view.indexOf("private void syncLuaSuspend()");
        String syncBody = view.substring(sync, view.indexOf("\n    }\n", sync));
        Check.that(syncBody.indexOf("luaButtons.releaseAll();") < syncBody.indexOf("GameActivity.luaTouchSuspend(mask);")
                && syncBody.contains("if (mask == luaSuspendSent)"), "sent on change, fingers released first");
        int poll = game.indexOf("private final Runnable luaPoll");
        String pollBody = game.substring(poll, game.indexOf("\n    };\n", poll));
        Check.that(pollBody.indexOf("nativeLuaTouchChanges()") < pollBody.indexOf("nativeLuaTouchSnapshot()")
                && pollBody.contains("if (changes != luaTouchSeen)"), "the snapshot only when it changed");
        int pause = game.indexOf("protected void onPause()");
        String pauseBody = game.substring(pause, game.indexOf("\n    }\n", pause));
        Check.that(pauseBody.contains("packHandler.removeCallbacks(luaPoll);"), "pause: no poll");
        for (String fn : new String[]{"nativeLuaTouch(", "nativeLuaTouchSuspend(", "nativeLuaTouchChanges(",
                "nativeLuaTouchSnapshot("}) {
            Check.that(game.contains("private static native ") && game.contains(fn), "declared: " + fn);
            Check.that(mainc.contains("Java_mu_alma_gtasa_port_GameActivity_" + fn.substring(0, fn.length() - 1) + "("),
                    "JNI: " + fn);
        }
        Check.finish("LuaTouchButtons");
    }
}
