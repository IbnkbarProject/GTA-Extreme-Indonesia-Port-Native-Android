package mu.alma.gtasa.port;

/**
 * v1.0.0 (v41): GTA Mobile's DYOM_CAM set (HudLayoutManager), as DYOM's own help reads it (MPACK5/text.gxt): "Use
 * Cursor keys to rotate the camera / PED_JUMPING with Cursor keys: height of camera / PED_FIREWEAPON with Cursor keys:
 * move camera", the cursor keys being the left stick DYOM tests (00E1 0 / 1), PED_FIREWEAPON Circle (00E1 17) and
 * PED_JUMPING Square (14). What the pad holds follows from the touch here; pure Java, so the host tests run it.
 *
 * <ul>
 * <li>NAIK / TURUN held: Square and the stick full up (-) / down (+): the camera's height; nothing else.</li>
 * <li>Else the left stick under a thumb: Circle and the stick as the thumb has it: the camera moves.</li>
 * <li>Else a drag on the right: the stick alone, from the drag's speed: the camera turns. A finger that rests
 * DRAG_HOLD_MS centres it again, and so does lifting it.</li>
 * </ul>
 */
final class DyomCamControls {

    static final int FULL = 32767;
    /** A resting finger centres the drag's stick after this long without moving. */
    static final long DRAG_HOLD_MS = 60;
    /** The drag's speed, in the screen's short sides a second, that puts the stick full over. */
    static final float FULL_SPEED = 0.9f;
    /** Slower than this is no turn. */
    static final float DEAD_SPEED = 0.04f;

    /** What the pad holds: the left stick's two axes, Circle (move) and Square (height). */
    static final class Pad {
        final int x, y;
        final boolean circle, square;

        Pad(int x, int y, boolean circle, boolean square) {
            this.x = x;
            this.y = y;
            this.circle = circle;
            this.square = square;
        }
    }

    static Pad resolve(boolean stickHeld, int stickX, int stickY, boolean up, boolean down, int dragX, int dragY) {
        if (up || down)
            return new Pad(0, up == down ? 0 : up ? -FULL : FULL, false, true);
        if (stickHeld)
            return new Pad(clamp(stickX), clamp(stickY), true, false);
        return new Pad(clamp(dragX), clamp(dragY), false, false);
    }

    private static int clamp(int v) {
        return Math.max(-FULL, Math.min(FULL, v));
    }

    // ---- the drag's stick ---------------------------------------------------------------------------------------

    private int dragX, dragY;
    private long lastFrame = -1, lastMove = -1;

    /**
     * One animation frame of a drag: dx, dy the pixels it moved since the last frame (the launcher's invert switches
     * applied), now the time, unit the screen's short side, sensitivity the camera's setting (1 = 100%).
     */
    void frame(float dx, float dy, long now, float unit, float sensitivity) {
        long dt = lastFrame < 0 ? 16 : Math.max(1, Math.min(100, now - lastFrame));
        lastFrame = now;
        if (dx == 0f && dy == 0f) {
            if (lastMove < 0 || now - lastMove > DRAG_HOLD_MS) {
                dragX = 0;
                dragY = 0;
            }
            return;
        }
        lastMove = now;
        float scale = 1000f / dt / Math.max(1f, unit) * Math.max(0.1f, sensitivity);
        dragX = axis(dx * scale);
        dragY = axis(dy * scale);
    }

    /** The finger lifted. */
    void end() {
        dragX = 0;
        dragY = 0;
        lastFrame = -1;
        lastMove = -1;
    }

    int dragX() {
        return dragX;
    }

    int dragY() {
        return dragY;
    }

    /** A speed (short sides a second, signed) as an axis value. */
    static int axis(float speed) {
        float a = Math.abs(speed);
        if (a < DEAD_SPEED)
            return 0;
        float v = Math.min(1f, a / FULL_SPEED);
        return (int) Math.signum(speed) * Math.round(v * FULL);
    }
}
