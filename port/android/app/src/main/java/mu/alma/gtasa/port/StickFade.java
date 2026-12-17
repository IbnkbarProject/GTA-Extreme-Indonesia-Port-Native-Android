package mu.alma.gtasa.port;

/**
 * Phase 7I: the left stick's visibility. It is hidden while no thumb is on it, shows at once under a thumb that lands
 * in its half of the screen, and on release fades out over FADE_MS where the thumb left it. Only the left stick uses
 * it: the buttons, the dock, the camera and pause keys, the steering arrows and Classic's D-pad stay as they are.
 * Kept free of Android classes so the host tests can drive it with their own clock.
 */
final class StickFade {
    static final long FADE_MS = 220L;
    /** Below this the stick is not drawn at all. */
    static final float INVISIBLE = 0.005f;

    private float alpha;        // 0 hidden .. 1 shown
    private boolean held;
    private long releasedAt;

    /** A thumb landed on the stick: shown at once. */
    void press() {
        held = true;
        alpha = 1f;
    }

    /** The thumb left at `now`: the fade starts (from full, or from where an earlier fade was). */
    void release(long now) {
        if (!held)
            return;
        held = false;
        releasedAt = now;
    }

    /** A pause, a menu or a hidden window: gone at once, with no fade left over. */
    void reset() {
        held = false;
        alpha = 0f;
    }

    /** The alpha to draw with at `now`; also moves the fade on. */
    float update(long now) {
        if (held) {
            alpha = 1f;
            return alpha;
        }
        if (alpha <= 0f)
            return 0f;
        long t = now - releasedAt;
        if (t < 0)
            t = 0;
        float left = 1f - (float) t / (float) FADE_MS;
        // smooth: eased out as it goes
        alpha = left <= 0f ? 0f : left * left * (3f - 2f * left);
        return alpha;
    }

    /** Whether a redraw is still wanted for the fade (false once it is held or fully gone: no idle redraws). */
    boolean animating() {
        return !held && alpha > 0f;
    }

    boolean visible() {
        return alpha > INVISIBLE;
    }

    boolean held() {
        return held;
    }

    float alpha() {
        return alpha;
    }
}
