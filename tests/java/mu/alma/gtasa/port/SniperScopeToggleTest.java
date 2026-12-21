// PRODUCTION: SniperScopeToggle.java
package mu.alma.gtasa.port;

import java.util.ArrayList;
import java.util.List;

/** REG-053 Toggle scope sniper, REG-054 scope reset on weapon change, REG-055 multitouch and focus loss, XF-28. */
public final class SniperScopeToggleTest {
    static final class Sink implements SniperScopeToggle.Sink {
        final List<String> events = new ArrayList<String>();

        public void aim(boolean down) {
            events.add(down ? "DOWN" : "UP");
        }

        public void reassertScript() {
            events.add("REASSERT");
        }
    }

    public static void main(String[] args) {
        final int rifle = SniperScopeToggle.SNIPER_EQUIPPED_BIT;
        final int scope = SniperScopeToggle.SNIPER_SCOPE_BIT;

        Check.begin("off by default: no latch", "REG-053");
        Sink sink = new Sink();
        SniperScopeToggle t = new SniperScopeToggle(sink);
        t.onState(rifle, 0);
        Check.that(!t.onPress(1, 0), "disabled toggle ignores the press");
        Check.eq(sink.events.size(), 0, "nothing sent");

        Check.begin("tap latches, second tap releases: one DOWN, one UP", "REG-053");
        t.setEnabled(true);
        t.onState(rifle, 0);
        Check.that(t.onPress(1, 10), "press taken");
        t.onRelease(1);
        Check.that(t.latched() && t.outputDown(), "latched");
        t.onState(rifle | scope, 20);
        t.onPress(1, 500);
        t.onRelease(1);
        Check.that(!t.latched() && !t.outputDown(), "released");
        Check.eq(sink.events.toString(), "[DOWN, UP]", "balanced");

        Check.begin("weapon change resets at once (UP once)", "REG-054");
        sink.events.clear();
        t.onState(rifle, 0);
        t.onPress(2, 0);
        t.onRelease(2);
        t.onState(0, 50);  // rifle gone
        Check.that(!t.latched() && !t.outputDown(), "reset");
        Check.eq(sink.events.toString(), "[DOWN, UP]", "one UP");

        Check.begin("a second finger while the owner holds does not toggle", "REG-055,XF-28");
        sink.events.clear();
        t.onState(rifle, 0);
        t.onPress(3, 0);
        Check.that(t.onPress(4, 5), "second finger consumed");
        Check.that(t.latched(), "still latched");
        Check.eq(sink.events.toString(), "[DOWN]", "no double toggle");
        t.onRelease(-1);  // lost pointer (focus loss)
        Check.eq(t.ownerPointer(), -1, "owner freed");

        Check.begin("another screen over the game resets", "REG-055");
        t.onState(rifle | 2, 10);
        Check.that(!t.latched() && !t.outputDown(), "reset by context");

        Check.begin("scope gone with the rifle in hand resets after the debounce", "REG-053");
        sink.events.clear();
        t.onState(rifle, 0);
        t.onPress(5, 0);
        t.onRelease(5);
        t.onState(rifle, 100);  // no scope yet: counts from latch + entry time
        Check.that(t.tick(SniperScopeToggle.SCOPE_ENTRY_MS + 10), "still waiting");
        t.tick(SniperScopeToggle.SCOPE_ENTRY_MS + SniperScopeToggle.SCOPE_DEBOUNCE_MS);
        Check.that(!t.latched(), "reset after debounce");
        Check.eq(sink.events.toString(), "[DOWN, UP]", "balanced");

        Check.begin("setting off while latched lets go", "REG-053");
        sink.events.clear();
        t.onState(rifle, 0);
        t.onPress(6, 0);
        t.setEnabled(false);
        Check.eq(sink.events.toString(), "[DOWN, UP]", "UP on switch off");

        Check.finish("SniperScopeToggleTest");
    }
}
