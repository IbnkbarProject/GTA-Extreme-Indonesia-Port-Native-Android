package mu.alma.gtasa.port;

import java.util.Locale;

/**
 * v1.0.0: where a draggable overlay panel sits (the CHEAT and CLEO menus, the keyboard panel). The panel has its own
 * default place; a finger on its header moves it by an offset kept as fractions of the screen, so it stays put on a
 * screen of another size or after a rotation. Pure Java (no Android classes), so the host tests can drive it.
 *
 * The offset is always clamped so the whole header (the strip with the title, the switch and the close button) stays
 * on the screen, inside the display cutout's safe insets. A double tap on the header, or reset(), puts the panel back
 * at its default place.
 */
final class PanelPlacement {

    /** Two header taps closer than this (and close together) are a double tap. */
    static final long DOUBLE_TAP_MS = 320;
    /** A finger must move this far (a share of the screen's short side) before the panel follows it. */
    static final float DRAG_SLOP = 0.012f;

    // the offset from the default place, as fractions of the screen's width and height
    private float offsetFx, offsetFy;

    // the drag
    private int pointer = -1;
    private float downX, downY, startFx, startFy;
    private boolean dragging;
    private long lastTapTime = Long.MIN_VALUE / 2;
    private float lastTapX, lastTapY;

    float offsetFx() {
        return offsetFx;
    }

    float offsetFy() {
        return offsetFy;
    }

    boolean isDefault() {
        return offsetFx == 0f && offsetFy == 0f;
    }

    void reset() {
        offsetFx = 0f;
        offsetFy = 0f;
        pointer = -1;
        dragging = false;
    }

    // ---- placing ---------------------------------------------------------

    /**
     * The offset in pixels for a panel whose default place is (left, top, right, bottom) with a header headerH tall,
     * on a w x h screen whose safe insets are the fractions insets {left, right, top, bottom} (null for none). The
     * stored offset is clamped to it, so a later rotation or a smaller screen never leaves the header off screen.
     */
    float[] offsetPx(float left, float top, float right, float bottom, float headerH, float w, float h,
                     float[] insets) {
        if (w <= 0f || h <= 0f)
            return new float[]{0f, 0f};
        float safeL = w * inset(insets, 0), safeR = w - w * inset(insets, 1);
        float safeT = h * inset(insets, 2), safeB = h - h * inset(insets, 3);
        float dx = offsetFx * w, dy = offsetFy * h;
        // the header's left and right edges inside [safeL, safeR]; a header wider than that keeps its left edge in
        float minDx = safeL - left, maxDx = safeR - right;
        if (maxDx < minDx)
            maxDx = minDx;
        dx = clamp(dx, minDx, maxDx);
        // the header's top and bottom inside [safeT, safeB]: the rest of the panel may go below the screen
        float minDy = safeT - top, maxDy = safeB - (top + headerH);
        if (maxDy < minDy)
            maxDy = minDy;
        dy = clamp(dy, minDy, maxDy);
        offsetFx = dx / w;
        offsetFy = dy / h;
        return new float[]{dx, dy};
    }

    private static float inset(float[] insets, int side) {
        if (insets == null || insets.length <= side)
            return 0f;
        float v = insets[side];
        return Float.isNaN(v) || v < 0f ? 0f : Math.min(v, 0.25f);
    }

    private static float clamp(float v, float lo, float hi) {
        return v < lo ? lo : v > hi ? hi : v;
    }

    // ---- the finger ----------------------------------------------------------

    /**
     * A finger landed on the header (not on one of its buttons). Returns true when it was the second tap of a double
     * tap: the panel went back to its default place.
     */
    boolean begin(int id, float x, float y, long time, float unit) {
        boolean doubleTap = time - lastTapTime <= DOUBLE_TAP_MS
                && Math.hypot(x - lastTapX, y - lastTapY) <= unit * 0.06f;
        if (doubleTap) {
            reset();
            lastTapTime = Long.MIN_VALUE / 2;
            return true;
        }
        pointer = id;
        downX = x;
        downY = y;
        startFx = offsetFx;
        startFy = offsetFy;
        dragging = false;
        return false;
    }

    boolean owns(int id) {
        return pointer == id;
    }

    boolean dragging() {
        return dragging;
    }

    /** The finger moved: true when the panel moved (the caller lays it out again, which clamps it). */
    boolean move(int id, float x, float y, float w, float h) {
        if (id != pointer || w <= 0f || h <= 0f)
            return false;
        if (!dragging && Math.hypot(x - downX, y - downY) <= Math.min(w, h) * DRAG_SLOP)
            return false;
        dragging = true;
        offsetFx = startFx + (x - downX) / w;
        offsetFy = startFy + (y - downY) / h;
        return true;
    }

    /** The finger lifted: true when it had dragged the panel (the place is then to be saved). */
    boolean end(int id, float x, float y, long time) {
        if (id != pointer)
            return false;
        pointer = -1;
        boolean moved = dragging;
        dragging = false;
        if (!moved) {
            lastTapTime = time;
            lastTapX = x;
            lastTapY = y;
        }
        return moved;
    }

    /** Android took the finger: the panel stays where it got to. */
    void cancel(int id) {
        if (id == pointer) {
            pointer = -1;
            dragging = false;
        }
    }

    /** A new gesture began with fingers still marked down: no drag goes on. */
    void cancelAll() {
        pointer = -1;
        dragging = false;
    }

    // ---- saving --------------------------------------------------------------

    String save() {
        return String.format(Locale.ROOT, "%.5f,%.5f", offsetFx, offsetFy);
    }

    void load(String value) {
        offsetFx = 0f;
        offsetFy = 0f;
        if (value == null)
            return;
        String[] parts = value.split(",");
        if (parts.length != 2)
            return;
        try {
            float x = Float.parseFloat(parts[0].trim()), y = Float.parseFloat(parts[1].trim());
            if (Float.isFinite(x) && Float.isFinite(y) && Math.abs(x) <= 1f && Math.abs(y) <= 1f) {
                offsetFx = x;
                offsetFy = y;
            }
        } catch (NumberFormatException ignored) {
        }
    }
}
