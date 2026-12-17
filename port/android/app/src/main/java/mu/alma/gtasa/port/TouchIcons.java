package mu.alma.gtasa.port;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;

/**
 * The touch overlay's icons: thin white vector line art drawn on a Canvas, in a box of half-size s around (cx, cy).
 * One stroke style for all (round caps and joins, width from s), so they read as one set at every button size. No
 * bitmaps and no text: they stay crisp at any density.
 */
final class TouchIcons {
    // the utility row and the mod toolbar
    static final int PAUSE = 1, CAMERA = 2, KEYBOARD = 3, BOLT = 4, STAR = 5, GAMEPAD = 6, EYE = 7, EYE_OFF = 8;
    // actions
    static final int CAR_ENTER = 10, CAR_EXIT = 11, FIST = 12, GUN = 13, RUN = 14, JUMP = 15, AIM = 16,
            WEAPON_PREV = 17, WEAPON_NEXT = 18, CROUCH = 19, LOOK_BEHIND = 20, GAS = 21, BRAKE = 22,
            HANDBRAKE = 23, HORN = 24, LOOK_LEFT = 25, LOOK_RIGHT = 26, RADIO = 27, SUBMISSION = 28, PHONE = 29;
    // Phase 7C: the bicycle and aircraft sets, a settings screen's keys, the PS pad's shapes (30 was 7C's skin key)
    static final int BELL = 31, THRUST_UP = 32, THRUST_DOWN = 33, YAW_LEFT = 34, YAW_RIGHT = 35,
            GEAR = 36, ENTER_KEY = 37, ARROW_UP = 38, ARROW_DOWN = 39, ARROW_LEFT = 40, ARROW_RIGHT = 41,
            BICYCLE = 42, SYM_CROSS = 43, SYM_CIRCLE = 44, SYM_SQUARE = 45, SYM_TRIANGLE = 46, SKIP = 47;

    static final int FIRST = PAUSE, LAST = SKIP;

    // ---- the glass button ------------------------------------------------------------------------------------------
    // GTA V Mobile's look: a dark smoked disc, a thin black rim and a faint white hairline inside it, a white icon
    // with a dark contrast outline; pressed, the disc shrinks to 0.90 and a bright ring marks it.
    static final int GLASS_FILL = 0x66101318, GLASS_RIM = 0xCC000000, GLASS_HAIRLINE = 0x33FFFFFF;
    static final float PRESSED_SCALE = 0.90f;

    /** How much a pressed button shrinks (1 when it is not pressed). */
    static float pressScale(boolean pressed) {
        return pressed ? PRESSED_SCALE : 1f;
    }

    /**
     * The glass disc at (x, y), radius r (already pressScale()d), dp pixels to a density-independent pixel, opacity
     * 0..1 (the launcher's setting); ring: the pressed / active ring's colour, 0 for none.
     */
    static void glass(Canvas c, Paint p, float x, float y, float r, float dp, float opacity, int ring) {
        p.setStyle(Paint.Style.FILL);
        p.setColor(scaleAlpha(GLASS_FILL, opacity));
        c.drawCircle(x, y, r, p);
        p.setStyle(Paint.Style.STROKE);
        float rim = 1.25f * dp;
        p.setStrokeWidth(rim);
        p.setColor(scaleAlpha(GLASS_RIM, opacity));
        c.drawCircle(x, y, r - rim * 0.5f, p);
        p.setStrokeWidth(Math.max(1f, 0.75f * dp));
        p.setColor(scaleAlpha(GLASS_HAIRLINE, opacity));
        c.drawCircle(x, y, r - rim - 0.5f * dp, p);
        if (ring != 0) {
            p.setStrokeWidth(2f * dp);
            p.setColor(scaleAlpha(ring, Math.min(1f, opacity + 0.35f)));
            c.drawCircle(x, y, r + 1.5f * dp, p);
        }
    }

    /** A white icon with a thin dark outline under it, so it reads on a bright sky or a white wall. */
    static boolean drawOutlined(Canvas c, Paint p, int icon, float cx, float cy, float s, float dp, float opacity,
                                int color) {
        outlineExtra = Math.max(1.5f * dp, s * 0.09f);
        p.setColor(scaleAlpha(0xB0000000, opacity));
        boolean known = draw(c, p, icon, cx, cy, s);
        outlineExtra = 0f;
        if (!known)
            return false;
        p.setColor(scaleAlpha(color, Math.min(1f, opacity * 1.6f + 0.2f)));
        draw(c, p, icon, cx, cy, s);
        return true;
    }

    /** colour's own alpha times f (0..1). */
    static int scaleAlpha(int color, float f) {
        int a = (int) (((color >>> 24) & 0xFF) * Math.max(0f, Math.min(1f, f)));
        return (a << 24) | (color & 0x00FFFFFF);
    }

    // while the outline is drawn, every stroke and dot is this much wider
    private static float outlineExtra;

    private static final float[] starPoints = new float[20];
    private static final Path path = new Path();
    private static final RectF oval = new RectF();

    private TouchIcons() {
    }

    /** The stroke for an icon of half-size s: set color and alpha on the paint first. */
    static void stroke(Paint p, float s) {
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(Math.max(1.5f, s * 0.15f) + outlineExtra);
        p.setStrokeCap(Paint.Cap.ROUND);
        p.setStrokeJoin(Paint.Join.ROUND);
    }

    /** False for an unknown icon (nothing drawn). */
    static boolean draw(Canvas c, Paint p, int icon, float cx, float cy, float s) {
        stroke(p, s);
        switch (icon) {
            case PAUSE:
                line(c, p, cx, cy, s, -0.35f, -0.6f, -0.35f, 0.6f);
                line(c, p, cx, cy, s, 0.35f, -0.6f, 0.35f, 0.6f);
                return true;
            case CAMERA:
                rect(c, p, cx, cy, s, -0.8f, -0.4f, 0.8f, 0.6f, 0.12f);
                poly(c, p, cx, cy, s, false, -0.35f, -0.4f, -0.2f, -0.62f, 0.2f, -0.62f, 0.35f, -0.4f);
                c.drawCircle(cx, cy + s * 0.1f, s * 0.28f, p);
                return true;
            case KEYBOARD:
                rect(c, p, cx, cy, s, -0.85f, -0.5f, 0.85f, 0.5f, 0.12f);
                for (int row = 0; row < 2; row++)
                    for (int k = 0; k < 4; k++)
                        dot(c, p, cx + s * (-0.48f + k * 0.32f), cy + s * (-0.2f + row * 0.26f), s * 0.06f);
                line(c, p, cx, cy, s, -0.35f, 0.3f, 0.35f, 0.3f);
                return true;
            case BOLT:
                poly(c, p, cx, cy, s, true, 0.15f, -0.85f, -0.45f, 0.1f, -0.02f, 0.1f, -0.15f, 0.85f, 0.45f, -0.1f,
                        0.02f, -0.1f);
                return true;
            case STAR: {
                float[] pts = starPoints;
                for (int i = 0; i < 10; i++) {
                    double a = -Math.PI / 2 + i * Math.PI / 5;
                    float r = (i % 2 == 0) ? 0.82f : 0.36f;
                    pts[i * 2] = (float) (Math.cos(a) * r);
                    pts[i * 2 + 1] = (float) (Math.sin(a) * r) + 0.06f;
                }
                poly(c, p, cx, cy, s, true, pts);
                return true;
            }
            case GAMEPAD:
                rect(c, p, cx, cy, s, -0.85f, -0.42f, 0.85f, 0.42f, 0.38f);
                line(c, p, cx, cy, s, -0.55f, 0f, -0.25f, 0f);
                line(c, p, cx, cy, s, -0.4f, -0.15f, -0.4f, 0.15f);
                dot(c, p, cx + s * 0.3f, cy + s * 0.08f, s * 0.07f);
                dot(c, p, cx + s * 0.5f, cy - s * 0.1f, s * 0.07f);
                return true;
            case EYE:
            case EYE_OFF:
                path.reset();
                path.moveTo(cx - s * 0.85f, cy);
                path.quadTo(cx, cy - s * 0.85f, cx + s * 0.85f, cy);
                path.quadTo(cx, cy + s * 0.85f, cx - s * 0.85f, cy);
                c.drawPath(path, p);
                c.drawCircle(cx, cy, s * 0.2f, p);
                if (icon == EYE_OFF)
                    line(c, p, cx, cy, s, -0.7f, 0.7f, 0.7f, -0.7f);
                return true;
            case CAR_ENTER:
            case CAR_EXIT:
                car(c, p, cx - s * 0.18f, cy + s * 0.1f, s * 0.72f);
                if (icon == CAR_ENTER) {
                    line(c, p, cx, cy, s, 0.95f, -0.55f, 0.45f, -0.55f);
                    poly(c, p, cx, cy, s, false, 0.62f, -0.75f, 0.42f, -0.55f, 0.62f, -0.35f);
                } else {
                    line(c, p, cx, cy, s, 0.45f, -0.55f, 0.95f, -0.55f);
                    poly(c, p, cx, cy, s, false, 0.78f, -0.75f, 0.98f, -0.55f, 0.78f, -0.35f);
                }
                return true;
            case FIST:
                rect(c, p, cx, cy, s, -0.55f, -0.35f, 0.55f, 0.55f, 0.18f);
                for (int i = 0; i < 3; i++)
                    line(c, p, cx, cy, s, -0.18f + i * 0.28f, -0.35f, -0.18f + i * 0.28f, 0.0f);
                line(c, p, cx, cy, s, -0.55f, 0.05f, -0.2f, 0.05f);
                line(c, p, cx, cy, s, -0.3f, 0.55f, -0.3f, 0.8f);
                line(c, p, cx, cy, s, 0.3f, 0.55f, 0.3f, 0.8f);
                return true;
            case GUN:
                poly(c, p, cx, cy, s, true, -0.85f, -0.35f, 0.85f, -0.35f, 0.85f, -0.05f, -0.1f, -0.05f, -0.25f,
                        0.65f, -0.6f, 0.65f, -0.5f, -0.05f, -0.85f, -0.05f);
                line(c, p, cx, cy, s, -0.1f, -0.05f, 0.05f, 0.25f);
                return true;
            case RUN:
                dot(c, p, cx + s * 0.3f, cy - s * 0.68f, s * 0.13f);
                poly(c, p, cx, cy, s, false, -0.55f, -0.15f, -0.1f, -0.38f, 0.25f, -0.3f, 0.05f, 0.1f, 0.4f, 0.4f,
                        0.3f, 0.85f);
                poly(c, p, cx, cy, s, false, 0.25f, -0.3f, 0.5f, 0.0f, 0.8f, 0.0f);
                poly(c, p, cx, cy, s, false, 0.05f, 0.1f, -0.25f, 0.45f, -0.7f, 0.45f);
                return true;
            case JUMP:
                dot(c, p, cx, cy - s * 0.72f, s * 0.13f);
                line(c, p, cx, cy, s, 0f, -0.5f, 0f, 0.1f);
                poly(c, p, cx, cy, s, false, -0.45f, -0.55f, 0f, -0.3f, 0.45f, -0.55f);
                poly(c, p, cx, cy, s, false, -0.35f, 0.5f, 0f, 0.1f, 0.35f, 0.5f);
                line(c, p, cx, cy, s, -0.65f, 0.85f, 0.65f, 0.85f);
                return true;
            case AIM:
                c.drawCircle(cx, cy, s * 0.55f, p);
                line(c, p, cx, cy, s, 0f, -0.9f, 0f, -0.3f);
                line(c, p, cx, cy, s, 0f, 0.3f, 0f, 0.9f);
                line(c, p, cx, cy, s, -0.9f, 0f, -0.3f, 0f);
                line(c, p, cx, cy, s, 0.3f, 0f, 0.9f, 0f);
                return true;
            case WEAPON_PREV:
            case WEAPON_NEXT: {
                float d = icon == WEAPON_NEXT ? 1f : -1f;
                poly(c, p, cx, cy, s, false, -0.3f * d, -0.6f, 0.3f * d, 0f, -0.3f * d, 0.6f);
                poly(c, p, cx, cy, s, false, -0.75f * d, -0.6f, -0.15f * d, 0f, -0.75f * d, 0.6f);
                return true;
            }
            case CROUCH:
                dot(c, p, cx - s * 0.1f, cy - s * 0.45f, s * 0.13f);
                poly(c, p, cx, cy, s, false, -0.1f, -0.25f, 0.15f, 0.15f, -0.35f, 0.25f, -0.25f, 0.7f);
                poly(c, p, cx, cy, s, false, 0.15f, 0.15f, 0.45f, 0.7f);
                line(c, p, cx, cy, s, -0.75f, 0.85f, 0.75f, 0.85f);
                return true;
            case LOOK_BEHIND:
                path.reset();
                oval.set(cx - s * 0.6f, cy - s * 0.6f, cx + s * 0.6f, cy + s * 0.6f);
                path.addArc(oval, -60, 300);
                c.drawPath(path, p);
                poly(c, p, cx, cy, s, false, 0.05f, -0.78f, 0.32f, -0.52f, 0.02f, -0.3f);
                return true;
            case GAS:
                rect(c, p, cx, cy, s, -0.35f, -0.8f, 0.35f, 0.8f, 0.2f);
                for (int i = 0; i < 3; i++)
                    line(c, p, cx, cy, s, -0.15f, -0.4f + i * 0.4f, 0.15f, -0.4f + i * 0.4f);
                return true;
            case BRAKE:
                rect(c, p, cx, cy, s, -0.65f, -0.45f, 0.65f, 0.45f, 0.18f);
                line(c, p, cx, cy, s, -0.35f, 0f, 0.35f, 0f);
                return true;
            case HANDBRAKE:
                c.drawCircle(cx, cy, s * 0.5f, p);
                path.reset();
                oval.set(cx - s * 0.85f, cy - s * 0.85f, cx + s * 0.85f, cy + s * 0.85f);
                path.addArc(oval, 135, 90);
                c.drawPath(path, p);
                path.reset();
                path.addArc(oval, -45, 90);
                c.drawPath(path, p);
                line(c, p, cx, cy, s, 0f, -0.25f, 0f, 0.08f);
                dot(c, p, cx, cy + s * 0.25f, s * 0.05f);
                return true;
            case HORN:
                poly(c, p, cx, cy, s, true, -0.7f, -0.2f, -0.35f, -0.2f, 0.15f, -0.6f, 0.15f, 0.6f, -0.35f, 0.2f,
                        -0.7f, 0.2f);
                path.reset();
                oval.set(cx - s * 0.1f, cy - s * 0.45f, cx + s * 0.6f, cy + s * 0.45f);
                path.addArc(oval, -50, 100);
                c.drawPath(path, p);
                return true;
            case LOOK_LEFT:
            case LOOK_RIGHT: {
                float d = icon == LOOK_RIGHT ? 1f : -1f;
                path.reset();
                path.moveTo(cx - s * 0.8f, cy);
                path.quadTo(cx, cy - s * 0.6f, cx + s * 0.8f, cy);
                path.quadTo(cx, cy + s * 0.6f, cx - s * 0.8f, cy);
                c.drawPath(path, p);
                dot(c, p, cx + d * s * 0.32f, cy, s * 0.12f);
                return true;
            }
            case RADIO:
                rect(c, p, cx, cy, s, -0.8f, -0.35f, 0.8f, 0.65f, 0.12f);
                line(c, p, cx, cy, s, -0.5f, -0.35f, 0.4f, -0.8f);
                c.drawCircle(cx + s * 0.35f, cy + s * 0.15f, s * 0.22f, p);
                line(c, p, cx, cy, s, -0.55f, 0.05f, -0.15f, 0.05f);
                line(c, p, cx, cy, s, -0.55f, 0.3f, -0.15f, 0.3f);
                return true;
            case SUBMISSION:
                poly(c, p, cx, cy, s, false, -0.55f, 0.85f, -0.55f, -0.75f);
                poly(c, p, cx, cy, s, true, -0.55f, -0.75f, 0.65f, -0.75f, 0.4f, -0.45f, 0.65f, -0.15f, -0.55f,
                        -0.15f);
                return true;
            case PHONE:
                rect(c, p, cx, cy, s, -0.4f, -0.8f, 0.4f, 0.8f, 0.14f);
                line(c, p, cx, cy, s, -0.12f, 0.55f, 0.12f, 0.55f);
                return true;
            case BELL:
                poly(c, p, cx, cy, s, false, -0.55f, 0.42f, -0.45f, -0.18f, -0.26f, -0.52f, 0f, -0.64f, 0.26f, -0.52f,
                        0.45f, -0.18f, 0.55f, 0.42f);
                line(c, p, cx, cy, s, -0.72f, 0.42f, 0.72f, 0.42f);
                dot(c, p, cx, cy + s * 0.66f, s * 0.11f);
                return true;
            case THRUST_UP:
                poly(c, p, cx, cy, s, false, -0.6f, 0.1f, 0f, -0.5f, 0.6f, 0.1f);
                poly(c, p, cx, cy, s, false, -0.6f, 0.6f, 0f, 0f, 0.6f, 0.6f);
                return true;
            case THRUST_DOWN:
                poly(c, p, cx, cy, s, false, -0.6f, -0.1f, 0f, 0.5f, 0.6f, -0.1f);
                poly(c, p, cx, cy, s, false, -0.6f, -0.6f, 0f, 0f, 0.6f, -0.6f);
                return true;
            case YAW_LEFT:
            case YAW_RIGHT: {
                boolean left = icon == YAW_LEFT;
                oval.set(cx - s * 0.62f, cy - s * 0.62f, cx + s * 0.62f, cy + s * 0.62f);
                c.drawArc(oval, left ? -20f : 200f, left ? -220f : 220f, false, p);
                double end = Math.toRadians(left ? 120 : 60);
                float ex = (float) Math.cos(end) * 0.62f, ey = (float) Math.sin(end) * 0.62f;
                arrowHead(c, p, cx, cy, s, ex, ey, left ? 0.866f : -0.866f, 0.5f, 0.34f);
                return true;
            }
            case GEAR:
                line(c, p, cx, cy, s, -0.45f, -0.72f, 0.45f, -0.72f);
                line(c, p, cx, cy, s, 0f, -0.72f, 0f, 0.12f);
                line(c, p, cx, cy, s, 0f, -0.35f, 0.4f, -0.05f);
                c.drawCircle(cx, cy + s * 0.44f, s * 0.3f, p);
                return true;
            case ENTER_KEY:
                poly(c, p, cx, cy, s, false, 0.62f, -0.62f, 0.62f, 0.18f, -0.58f, 0.18f);
                arrowHead(c, p, cx, cy, s, -0.58f, 0.18f, -1f, 0f, 0.36f);
                return true;
            case ARROW_UP:
                poly(c, p, cx, cy, s, false, -0.55f, 0.28f, 0f, -0.3f, 0.55f, 0.28f);
                return true;
            case ARROW_DOWN:
                poly(c, p, cx, cy, s, false, -0.55f, -0.28f, 0f, 0.3f, 0.55f, -0.28f);
                return true;
            case ARROW_LEFT:
                poly(c, p, cx, cy, s, false, 0.28f, -0.55f, -0.3f, 0f, 0.28f, 0.55f);
                return true;
            case ARROW_RIGHT:
                poly(c, p, cx, cy, s, false, -0.28f, -0.55f, 0.3f, 0f, -0.28f, 0.55f);
                return true;
            case BICYCLE:
                c.drawCircle(cx - s * 0.52f, cy + s * 0.3f, s * 0.3f, p);
                c.drawCircle(cx + s * 0.52f, cy + s * 0.3f, s * 0.3f, p);
                poly(c, p, cx, cy, s, false, -0.52f, 0.3f, -0.12f, -0.28f, 0.34f, -0.28f, 0.52f, 0.3f);
                poly(c, p, cx, cy, s, false, -0.12f, -0.28f, 0.02f, 0.3f, -0.52f, 0.3f);
                line(c, p, cx, cy, s, 0.34f, -0.28f, 0.28f, -0.52f);
                line(c, p, cx, cy, s, -0.2f, -0.46f, -0.02f, -0.46f);
                return true;
            case SKIP:
                poly(c, p, cx, cy, s, true, -0.7f, -0.55f, -0.05f, 0f, -0.7f, 0.55f);
                poly(c, p, cx, cy, s, true, -0.05f, -0.55f, 0.6f, 0f, -0.05f, 0.55f);
                line(c, p, cx, cy, s, 0.72f, -0.55f, 0.72f, 0.55f);
                return true;
            case SYM_CROSS:
                line(c, p, cx, cy, s, -0.6f, -0.6f, 0.6f, 0.6f);
                line(c, p, cx, cy, s, 0.6f, -0.6f, -0.6f, 0.6f);
                return true;
            case SYM_CIRCLE:
                c.drawCircle(cx, cy, s * 0.62f, p);
                return true;
            case SYM_SQUARE:
                rect(c, p, cx, cy, s, -0.56f, -0.56f, 0.56f, 0.56f, 0.04f);
                return true;
            case SYM_TRIANGLE:
                poly(c, p, cx, cy, s, true, 0f, -0.68f, 0.68f, 0.5f, -0.68f, 0.5f);
                return true;
            default:
                return false;
        }
    }

    /** Two short strokes back from (x, y) (icon units) against the direction (dx, dy): an arrow's head. */
    private static void arrowHead(Canvas c, Paint p, float cx, float cy, float s, float x, float y, float dx,
                                  float dy, float len) {
        double a = Math.atan2(dy, dx);
        for (int side = -1; side <= 1; side += 2) {
            double b = a + Math.PI + side * Math.toRadians(38);
            line(c, p, cx, cy, s, x, y, x + (float) Math.cos(b) * len, y + (float) Math.sin(b) * len);
        }
    }

    /** A small car seen from the side, centred at (cx, cy) with half-size s. */
    private static void car(Canvas c, Paint p, float cx, float cy, float s) {
        poly(c, p, cx, cy, s, true, -0.95f, 0.25f, -0.95f, -0.05f, -0.55f, -0.15f, -0.3f, -0.55f, 0.35f, -0.55f,
                0.6f, -0.15f, 0.95f, -0.05f, 0.95f, 0.25f);
        c.drawCircle(cx - s * 0.52f, cy + s * 0.3f, s * 0.2f, p);
        c.drawCircle(cx + s * 0.52f, cy + s * 0.3f, s * 0.2f, p);
    }

    private static void line(Canvas c, Paint p, float cx, float cy, float s, float x0, float y0, float x1,
                             float y1) {
        c.drawLine(cx + x0 * s, cy + y0 * s, cx + x1 * s, cy + y1 * s, p);
    }

    private static void rect(Canvas c, Paint p, float cx, float cy, float s, float l, float t, float r, float b,
                             float corner) {
        oval.set(cx + l * s, cy + t * s, cx + r * s, cy + b * s);
        c.drawRoundRect(oval, corner * s, corner * s, p);
    }

    private static void poly(Canvas c, Paint p, float cx, float cy, float s, boolean closed, float... xy) {
        path.reset();
        path.moveTo(cx + xy[0] * s, cy + xy[1] * s);
        for (int i = 2; i + 1 < xy.length; i += 2)
            path.lineTo(cx + xy[i] * s, cy + xy[i + 1] * s);
        if (closed)
            path.close();
        c.drawPath(path, p);
    }

    private static void dot(Canvas c, Paint p, float x, float y, float r) {
        Paint.Style style = p.getStyle();
        p.setStyle(Paint.Style.FILL);
        c.drawCircle(x, y, r + outlineExtra * 0.5f, p);
        p.setStyle(style);
    }

    // ---- which icon a pad button shows ---------------------------------------------------------------------

    // TouchControlsView's pad buttons (SDL's), and -1 / -2 for the left and right trigger axes
    static final int B_CROSS = 0, B_CIRCLE = 1, B_SQUARE = 2, B_TRIANGLE = 3, B_SELECT = 4, B_START = 6,
            B_L3 = 7, B_R3 = 8, B_L1 = 9, B_R1 = 10, B_DPAD_UP = 11, B_DPAD_DOWN = 13, B_L2 = -1, B_R2 = -2;

    /**
     * The icon for a button in "GTA Icons" mode, from what the game's pad configuration does with it here
     * (ControllerConfig.cpp's InitDefaultControlConfigJoyPad, the generic pad): Cross fires, Square sprints and
     * accelerates, Triangle jumps and brakes, Circle enters and exits, R1 locks on and handbrakes, L1 answers the
     * phone, L2/R2 cycle weapons and look left/right, L3 ducks and honks, R3 looks behind and starts sub-missions,
     * D-pad up/down changes the radio in a vehicle. 0 for a button that keeps its own drawing.
     */
    static int forButton(int button, boolean inVehicle) {
        switch (button) {
            case B_CROSS:
                return inVehicle ? GUN : FIST;
            case B_SQUARE:
                return inVehicle ? GAS : RUN;
            case B_TRIANGLE:
                return inVehicle ? BRAKE : JUMP;
            case B_CIRCLE:
                return inVehicle ? CAR_EXIT : CAR_ENTER;
            case B_R1:
                return inVehicle ? HANDBRAKE : AIM;
            case B_L1:
                return inVehicle ? GUN : PHONE;
            case B_L2:
                return inVehicle ? LOOK_LEFT : WEAPON_PREV;
            case B_R2:
                return inVehicle ? LOOK_RIGHT : WEAPON_NEXT;
            case B_L3:
                return inVehicle ? HORN : CROUCH;
            case B_R3:
                return inVehicle ? SUBMISSION : LOOK_BEHIND;
            case B_DPAD_UP:
            case B_DPAD_DOWN:
                return inVehicle ? RADIO : 0;
            case B_START:
                return PAUSE;
            case B_SELECT:
                return CAMERA;
            default:
                return 0;
        }
    }
}
