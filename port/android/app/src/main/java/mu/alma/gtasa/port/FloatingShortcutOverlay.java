package mu.alma.gtasa.port;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.graphics.Typeface;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;

/**
 * v1.0.3: the floating keyboard shortcuts (FloatingShortcut) on the game's screen, drawn and touched by
 * TouchControlsView above everything else, the keyboard panel shut or open.
 *
 * - A tap runs the shortcut at once: SINGLE and COMBO keys go down when the finger lands (and stay while it does: X
 *   held charges Saitama's jump), a SEQUENCE is typed when the finger lifts (a drag must not type it).
 * - A finger that moves past the drag slop drags the button instead: its keys go up at once. While it drags, the
 *   trash (Buang) shows at the top middle; let go over it and the shortcut is gone, anywhere else and it stays there.
 * - Positions are kept inside the screen and the cutout's safe insets.
 */
final class FloatingShortcutOverlay {

    interface Listener {
        /** The list or a place changed: save it (prefs and hud_layout.ini). */
        void shortcutsChanged(List<FloatingShortcut> shortcuts);

        void toast(String text);
    }

    private final ModToolbar.Host host;
    private final Listener listener;
    private final List<FloatingShortcut> shortcuts = new ArrayList<FloatingShortcut>();
    private final Map<Integer, Touch> touches = new HashMap<Integer, Touch>();
    // the keys the game's own keyboard holds for a shortcut (ModToolbar.ENGINE_KEYS)
    private final Set<Integer> engineDown = new HashSet<Integer>();
    private final RectF rect = new RectF();
    private final Path path = new Path();
    private int width, height;
    private float scale = 1f;
    private float[] insets = new float[4];
    private boolean dyomTyping;

    private static final class Touch {
        final FloatingShortcut shortcut;
        final float downX, downY, grabX, grabY;
        boolean dragging, keysDown, overTrash;

        Touch(FloatingShortcut shortcut, float downX, float downY, float grabX, float grabY) {
            this.shortcut = shortcut;
            this.downX = downX;
            this.downY = downY;
            this.grabX = grabX;
            this.grabY = grabY;
        }
    }

    FloatingShortcutOverlay(ModToolbar.Host host, Listener listener) {
        this.host = host;
        this.listener = listener;
    }

    void setSize(int w, int h) {
        width = w;
        height = h;
        clampAll();
    }

    void setScale(float scale) {
        this.scale = Math.max(0.7f, Math.min(scale, 1.3f));
    }

    void setSafeInsets(float[] fractions) {
        insets = fractions == null ? new float[4] : fractions.clone();
        clampAll();
    }

    void setDyomTyping(boolean typing) {
        if (typing && !dyomTyping)
            releaseEngine();
        dyomTyping = typing;
    }

    void load(List<FloatingShortcut> list) {
        releaseAll();
        shortcuts.clear();
        for (FloatingShortcut s : list) {
            if (shortcuts.size() >= FloatingShortcut.MAX_SHORTCUTS)
                break;
            shortcuts.add(s);
        }
        clampAll();
    }

    List<FloatingShortcut> shortcuts() {
        return new ArrayList<FloatingShortcut>(shortcuts);
    }

    boolean full() {
        return shortcuts.size() >= FloatingShortcut.MAX_SHORTCUTS;
    }

    /** A new shortcut, placed right of the middle (a little lower each time): false when there are 16 already. */
    boolean add(FloatingShortcut shortcut) {
        if (full())
            return false;
        int n = shortcuts.size();
        shortcut.x = 0.60f + (n % 4) * 0.06f;
        shortcut.y = 0.40f + (n / 4) * 0.10f;
        shortcuts.add(shortcut);
        clampAll();
        listener.shortcutsChanged(shortcuts());
        return true;
    }

    boolean dragging() {
        for (Touch t : touches.values())
            if (t.dragging)
                return true;
        return false;
    }

    // ---- geometry ----------------------------------------------------------------------------------------------

    private float unit() {
        return Math.max(1f, Math.min(width, height));
    }

    private float buttonH() {
        return unit() * 0.078f * scale;
    }

    private float halfW(FloatingShortcut s, Paint label) {
        float h = buttonH();
        label.setTextSize(h * 0.40f);
        return Math.max(h * 0.62f, label.measureText(s.label) * 0.5f + h * 0.36f);
    }

    private static final Paint MEASURE = new Paint(Paint.ANTI_ALIAS_FLAG);

    private void bounds(FloatingShortcut s, RectF out) {
        MEASURE.setTypeface(Typeface.DEFAULT_BOLD);
        float hw = halfW(s, MEASURE), hh = buttonH() * 0.5f;
        float cx = s.x * width, cy = s.y * height;
        out.set(cx - hw, cy - hh, cx + hw, cy + hh);
    }

    private void clampAll() {
        if (width <= 0 || height <= 0)
            return;
        for (FloatingShortcut s : shortcuts)
            clamp(s, s.x * width, s.y * height);
    }

    private void clamp(FloatingShortcut s, float cx, float cy) {
        MEASURE.setTypeface(Typeface.DEFAULT_BOLD);
        float[] c = FloatingShortcut.clampCentre(cx, cy, halfW(s, MEASURE), buttonH() * 0.5f, width, height,
                insets[0], insets[1]);
        s.x = c[0] / width;
        s.y = c[1] / height;
    }

    private FloatingShortcut hit(float x, float y) {
        float slack = unit() * 0.008f;
        // the last drawn is on top
        for (int i = shortcuts.size() - 1; i >= 0; i--) {
            FloatingShortcut s = shortcuts.get(i);
            bounds(s, rect);
            rect.inset(-slack, -slack);
            if (rect.contains(x, y))
                return s;
        }
        return null;
    }

    // ---- touch -------------------------------------------------------------------------------------------------

    boolean owns(int id) {
        return touches.containsKey(id);
    }

    List<Integer> ownedPointers() {
        return new ArrayList<Integer>(touches.keySet());
    }

    /** True if the finger landed on a shortcut (it is this class's until it lifts). */
    boolean pointerDown(int id, float x, float y) {
        FloatingShortcut s = hit(x, y);
        if (s == null)
            return false;
        for (Touch t : touches.values())
            if (t.shortcut == s)
                return true;  // a second finger on a button already held: swallowed
        Touch touch = new Touch(s, x, y, x - s.x * width, y - s.y * height);
        touches.put(id, touch);
        if (s.type != FloatingShortcut.SEQUENCE) {
            keysDown(s.keys);
            touch.keysDown = true;
        }
        return true;
    }

    /** True when something moved (to redraw). */
    boolean pointerMove(int id, float x, float y) {
        Touch t = touches.get(id);
        if (t == null)
            return false;
        if (!t.dragging) {
            if (!FloatingShortcut.pastDragSlop(t.downX, t.downY, x, y, unit()))
                return false;
            // a drag, not a press: the keys go up now
            t.dragging = true;
            if (t.keysDown) {
                keysUp(t.shortcut.keys);
                t.keysDown = false;
            }
        }
        clamp(t.shortcut, x - t.grabX, y - t.grabY);
        t.overTrash = FloatingShortcut.overTrash(x, y, width, height);
        return true;
    }

    void pointerUp(int id, float x, float y) {
        Touch t = touches.remove(id);
        if (t == null)
            return;
        if (t.keysDown)
            keysUp(t.shortcut.keys);
        if (t.dragging) {
            boolean trash = !Float.isNaN(x) && FloatingShortcut.overTrash(x, y, width, height);
            if (trash) {
                shortcuts.remove(t.shortcut);
                listener.toast("Shortcut dihapus");
            }
            listener.shortcutsChanged(shortcuts());
            return;
        }
        if (t.shortcut.type == FloatingShortcut.SEQUENCE && !Float.isNaN(x))
            typeSequence(t.shortcut.keys);
    }

    /** A finger the system took away: its keys go up, a drag keeps the place it reached. */
    void pointerLost(int id) {
        Touch t = touches.get(id);
        if (t == null)
            return;
        if (t.dragging) {
            touches.remove(id);
            if (t.keysDown)
                keysUp(t.shortcut.keys);
            listener.shortcutsChanged(shortcuts());
            return;
        }
        pointerUp(id, Float.NaN, Float.NaN);
    }

    /** Lets go of every key and finger (a pause, a menu, the eye). */
    void releaseAll() {
        for (Integer id : new ArrayList<Integer>(touches.keySet()))
            pointerLost(id);
        touches.clear();
        releaseEngine();
    }

    // ---- the keys ------------------------------------------------------------------------------------------------

    private void keysDown(int[] keys) {
        // the tap's pulse and the finger's hold, together (ModToolbar's press)
        host.pulse(keys, ModToolbar.PULSE_FRAMES);
        boolean modifier = false;
        for (int key : keys) {
            host.key(key, true);
            if (!dyomTyping && ModToolbar.engineKey(key) && engineDown.add(key))
                host.engineKey(key, true);
            modifier |= key == ModControls.VK_SHIFT || key == ModControls.VK_CONTROL || key == ModToolbar.VK_ALT;
        }
        // a single letter or digit goes into PC's cheat string as a keyboard's would (not F: the game types that)
        if (!dyomTyping && !modifier && keys.length == 1 && ModToolbar.cheatKey(keys[0])
                && !ModToolbar.engineKey(keys[0]))
            host.cheatChar((char) keys[0]);
    }

    private void keysUp(int[] keys) {
        for (int key : keys) {
            host.key(key, false);
            if (engineDown.remove(key))
                host.engineKey(key, false);
        }
    }

    private void releaseEngine() {
        for (int key : new ArrayList<Integer>(engineDown))
            host.engineKey(key, false);
        engineDown.clear();
    }

    /** STM: the letters into PC's cheat string (test_cheat) and the keys one by one into CLEO's 0AB0. */
    private void typeSequence(int[] keys) {
        if (dyomTyping)
            return;
        for (int key : keys)
            if (ModToolbar.cheatKey(key))
                host.cheatChar((char) key);
        host.typeKeys(keys);
    }

    // ---- drawing -------------------------------------------------------------------------------------------------

    void draw(Canvas canvas, Paint fill, Paint border, Paint label) {
        if (width <= 0 || height <= 0)
            return;
        float u = unit();
        Touch dragged = null;
        for (Touch t : touches.values())
            if (t.dragging)
                dragged = t;
        if (dragged != null)
            drawTrash(canvas, fill, border, label, dragged.overTrash);
        label.setTypeface(Typeface.DEFAULT_BOLD);
        border.setStyle(Paint.Style.STROKE);
        border.setStrokeWidth(Math.max(1.5f, u * 0.0018f));
        for (FloatingShortcut s : shortcuts) {
            boolean pressed = false, moving = false;
            for (Touch t : touches.values()) {
                if (t.shortcut == s) {
                    pressed = !t.dragging;
                    moving = t.dragging;
                }
            }
            bounds(s, rect);
            float corner = rect.height() * 0.5f;
            fill.setStyle(Paint.Style.FILL);
            fill.setColor(pressed ? ModToolbar.QWERTY_KEY_ON : moving ? 0xA0202A36 : ModToolbar.QWERTY_KEY);
            canvas.drawRoundRect(rect, corner, corner, fill);
            border.setColor(pressed || moving ? ModToolbar.GOLD : ModToolbar.QWERTY_RIM);
            canvas.drawRoundRect(rect, corner, corner, border);
            float size = rect.height() * 0.40f;
            label.setTextSize(size);
            float wide = label.measureText(s.label);
            if (wide > rect.width() * 0.86f)
                label.setTextSize(size * rect.width() * 0.86f / wide);
            label.setColor(0xFFF5F7F8);
            label.setShadowLayer(Math.max(1.5f, u * 0.003f), 0f, Math.max(1f, u * 0.0012f), 0xE6000000);
            canvas.drawText(s.label, rect.centerX(), rect.centerY() - (label.ascent() + label.descent()) * 0.5f, label);
            label.clearShadowLayer();
        }
    }

    private void drawTrash(Canvas canvas, Paint fill, Paint border, Paint label, boolean hot) {
        float[] t = FloatingShortcut.trash(width, height);
        float r = t[2] * (hot ? 1.25f : 1f);
        fill.setStyle(Paint.Style.FILL);
        fill.setColor(hot ? 0xE6E5393B : 0xB0101418);
        canvas.drawCircle(t[0], t[1], r, fill);
        border.setStyle(Paint.Style.STROKE);
        border.setStrokeWidth(Math.max(2f, r * 0.06f));
        border.setColor(hot ? 0xFFFFD6D6 : 0xCCE5393B);
        canvas.drawCircle(t[0], t[1], r, border);
        // a bin: the lid, its handle and the can with three lines
        float s = r * 0.42f, cx = t[0], cy = t[1] - r * 0.12f;
        border.setColor(0xFFFFFFFF);
        border.setStrokeWidth(Math.max(2f, r * 0.07f));
        canvas.drawLine(cx - s * 0.75f, cy - s * 0.62f, cx + s * 0.75f, cy - s * 0.62f, border);
        canvas.drawLine(cx - s * 0.22f, cy - s * 0.8f, cx + s * 0.22f, cy - s * 0.8f, border);
        path.reset();
        path.moveTo(cx - s * 0.58f, cy - s * 0.48f);
        path.lineTo(cx - s * 0.46f, cy + s * 0.72f);
        path.lineTo(cx + s * 0.46f, cy + s * 0.72f);
        path.lineTo(cx + s * 0.58f, cy - s * 0.48f);
        canvas.drawPath(path, border);
        for (int i = -1; i <= 1; i++)
            canvas.drawLine(cx + i * s * 0.22f, cy - s * 0.26f, cx + i * s * 0.2f, cy + s * 0.52f, border);
        label.setTypeface(Typeface.DEFAULT_BOLD);
        label.setTextSize(r * 0.26f);
        label.setColor(0xFFFFFFFF);
        canvas.drawText("Buang", cx, t[1] + r * 0.72f, label);
    }
}
