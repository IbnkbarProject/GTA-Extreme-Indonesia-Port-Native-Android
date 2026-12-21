package mu.alma.gtasa.port;

import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;

/**
 * v1.1.0 (55) P10: the Lua scripts' gtaind.* touch buttons on the Android side (no Android classes: host-tested).
 * TouchControlsView draws {@link #buttons()} and hands its pointers here; GameActivity loads the native snapshot
 * (moonloader.cpp, moon_touch.h) when it changes. A finger that goes down on a button belongs to it until it is lifted,
 * lost (ACTION_CANCEL), or everything is released (pause, lost focus, hidden controls); each ends in exactly one release
 * sent to native, so no button stays held.
 */
final class LuaTouchButtons {
    /** native's side: action 0 press, 1 move, 2 release; x, y are 0..1 inside the button; nonzero = taken */
    interface Sink {
        int event(int handle, int action, float x, float y);
    }

    static final class Button {
        final int handle;
        final float x, y, w, h, opacity;
        final boolean toggle, on, area;
        final String label;

        Button(int handle, float x, float y, float w, float h, float opacity, boolean toggle, boolean on, boolean area,
               String label) {
            this.handle = handle;
            this.x = x;
            this.y = y;
            this.w = w;
            this.h = h;
            this.opacity = opacity;
            this.toggle = toggle;
            this.on = on;
            this.area = area;
            this.label = label;
        }
    }

    // the overlay's reasons for native's Suspend (moon_touch.h); 1 and 2 are native's own (pause, DYOM typing)
    static final int SUSPEND_HIDDEN = 4, SUSPEND_CUTSCENE = 8, SUSPEND_MENU = 16, SUSPEND_SCOPE = 32;
    static final int MAX_BUTTONS = 32;  // moon_touch.h

    /** every overlay reason; native keeps 1 (pause) and 2 (DYOM typing) for itself */
    static int suspendBits() {
        return SUSPEND_HIDDEN | SUSPEND_CUTSCENE | SUSPEND_MENU | SUSPEND_SCOPE;
    }

    private final Sink sink;
    private List<Button> buttons = Collections.emptyList();
    private final Map<Integer, Integer> owned = new HashMap<Integer, Integer>();  // pointer -> handle
    private final Map<Integer, float[]> lastSent = new HashMap<Integer, float[]>();
    private int width, height;

    LuaTouchButtons(Sink sink) {
        this.sink = sink;
    }

    void setSize(int w, int h) {
        width = w;
        height = h;
    }

    /**
     * The snapshot's lines (moon_touch.h Snapshot): the first is the change count, then one per shown button. A line
     * that does not parse is skipped; numbers out of range are clamped; at most {@link #MAX_BUTTONS}.
     */
    static List<Button> parse(String snapshot) {
        List<Button> out = new ArrayList<Button>();
        if (snapshot == null)
            return out;
        String[] lines = snapshot.split("\n");
        for (int i = 1; i < lines.length && out.size() < MAX_BUTTONS; i++) {
            String[] c = lines[i].split("\t", 10);
            if (c.length < 9)
                continue;
            try {
                int handle = Integer.parseInt(c[0]);
                float w = clamp(num(c[3]), 0.02f, 1f), h = clamp(num(c[4]), 0.02f, 1f);
                float x = clamp(num(c[1]), 0f, 1f - w), y = clamp(num(c[2]), 0f, 1f - h);
                float opacity = clamp(num(c[5]), 0.1f, 1f);
                if (handle == 0)
                    continue;
                out.add(new Button(handle, x, y, w, h, opacity, "1".equals(c[6]), "1".equals(c[7]), "1".equals(c[8]),
                        c.length > 9 ? c[9] : ""));
            } catch (NumberFormatException e) {
                // skipped
            }
        }
        return out;
    }

    /** C's %g spells NaN and infinity in lower case */
    static float num(String s) {
        String t = s.trim().toLowerCase(java.util.Locale.ROOT);
        if (t.equals("nan") || t.equals("-nan"))
            return Float.NaN;
        if (t.equals("inf") || t.equals("-inf"))
            return t.startsWith("-") ? Float.NEGATIVE_INFINITY : Float.POSITIVE_INFINITY;
        return Float.parseFloat(t);
    }

    static float clamp(float v, float lo, float hi) {
        if (Float.isNaN(v))
            return lo;
        return v < lo ? lo : v > hi ? hi : v;
    }

    /** A new snapshot: a finger on a button that is no longer shown is released (native has let it go too). */
    void load(String snapshot) {
        List<Button> next = parse(snapshot);
        Set<Integer> shown = new HashSet<Integer>();
        for (Button b : next)
            shown.add(b.handle);
        for (Integer id : new ArrayList<Integer>(owned.keySet()))
            if (!shown.contains(owned.get(id)))
                release(id);
        buttons = next;
    }

    List<Button> buttons() {
        return buttons;
    }

    boolean empty() {
        return buttons.isEmpty();
    }

    /** the topmost shown button under the point (the last drawn is on top) */
    Button hit(float px, float py) {
        if (width <= 0 || height <= 0)
            return null;
        float fx = px / width, fy = py / height;
        for (int i = buttons.size() - 1; i >= 0; i--) {
            Button b = buttons.get(i);
            if (fx >= b.x && fx < b.x + b.w && fy >= b.y && fy < b.y + b.h)
                return b;
        }
        return null;
    }

    private float[] inside(Button b, float px, float py) {
        return new float[]{clamp((px / width - b.x) / b.w, 0f, 1f), clamp((py / height - b.y) / b.h, 0f, 1f)};
    }

    /** true when the finger is now this overlay's (native took the press) */
    boolean pointerDown(int id, float px, float py) {
        if (owned.containsKey(id))
            return true;
        Button b = hit(px, py);
        if (b == null)
            return false;
        float[] at = inside(b, px, py);
        if (sink.event(b.handle, 0, at[0], at[1]) == 0)
            return false;  // suspended, hidden or already held: the finger is not claimed
        owned.put(id, b.handle);
        lastSent.put(id, at);
        return true;
    }

    boolean owns(int id) {
        return owned.containsKey(id);
    }

    Set<Integer> ownedPointers() {
        return new HashSet<Integer>(owned.keySet());
    }

    /** sent only when the finger moved a little (0.5 % of the button), not per motion event */
    boolean pointerMove(int id, float px, float py) {
        Integer handle = owned.get(id);
        if (handle == null)
            return false;
        Button b = find(handle);
        if (b == null)
            return false;
        float[] at = inside(b, px, py), last = lastSent.get(id);
        if (last != null && Math.abs(at[0] - last[0]) < 0.005f && Math.abs(at[1] - last[1]) < 0.005f)
            return false;
        lastSent.put(id, at);
        sink.event(handle, 1, at[0], at[1]);
        return true;
    }

    void pointerUp(int id) {
        release(id);
    }

    /** ACTION_CANCEL, or a finger the event no longer has */
    void pointerLost(int id) {
        release(id);
    }

    /** pause, lost focus, hidden controls, a menu: every held button released once */
    void releaseAll() {
        for (Integer id : new ArrayList<Integer>(owned.keySet()))
            release(id);
    }

    private void release(int id) {
        Integer handle = owned.remove(id);
        lastSent.remove(id);
        if (handle != null)
            sink.event(handle, 2, 0f, 0f);
    }

    private Button find(int handle) {
        for (Button b : buttons)
            if (b.handle == handle)
                return b;
        return null;
    }

    /** the label drawn on a button: a toggle shows its state */
    static String shownLabel(Button b) {
        String text = b.label == null ? "" : b.label.trim();
        if (b.toggle)
            text = text + (text.isEmpty() ? "" : " ") + (b.on ? "ON" : "OFF");
        return text.toUpperCase(Locale.ROOT);
    }
}
