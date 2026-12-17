package mu.alma.gtasa.port;

/**
 * v1.0.1: the camera cutout's safe insets, from every source Android has, in pixels of the game's surface. Plain
 * Java (no Android class), tested on the host.
 *
 * An inset array is {left, right, top, bottom}, in pixels. The sources, each already in the coordinates of the
 * rotation the display has now:
 * - the insets dispatched to the window (WindowInsets.getDisplayCutout(): null or zero on ROMs once the cutout is
 *   "hidden", and late after a 180-degree turn on some);
 * - WindowInsets.getInsetsIgnoringVisibility(Type.displayCutout()) (Android 11+);
 * - Display.getCutout() (Android 10+), and its bounding rects, mapped to the side each rect is nearest.
 * max() takes the largest per side; inView() moves a display-space inset into a view at some place on the display;
 * forSurface() into the surface inside that view (an OEM's black bar over the notch can shrink the surface: a side
 * the surface no longer reaches has no inset left); fractions() makes them the fractions native takes (0..0.25).
 */
final class SafeInsetMath {
    static final int LEFT = 0, RIGHT = 1, TOP = 2, BOTTOM = 3;
    static final float MOST = 0.25f;

    private SafeInsetMath() {
    }

    /** The largest inset per side of all sources; a null source counts as none. */
    static int[] max(int[]... sources) {
        int[] out = new int[4];
        if (sources == null)
            return out;
        for (int[] s : sources) {
            if (s == null || s.length < 4)
                continue;
            for (int i = 0; i < 4; i++)
                out[i] = Math.max(out[i], Math.max(0, s[i]));
        }
        return out;
    }

    /**
     * Cutout rects {l, t, r, b} on a w x h display: each covers the edge it is nearest (the notch of a landscape
     * phone is on a short side: left or right), as far in as the rect reaches. A rect outside the display, empty or
     * as large as half the display (no cutout is), adds nothing.
     */
    static int[] fromRects(int[][] rects, int w, int h) {
        int[] out = new int[4];
        if (rects == null || w <= 0 || h <= 0)
            return out;
        for (int[] r : rects) {
            if (r == null || r.length < 4)
                continue;
            int l = Math.max(0, r[0]), t = Math.max(0, r[1]), rr = Math.min(w, r[2]), b = Math.min(h, r[3]);
            if (rr <= l || b <= t || (rr - l) * 2 > w && (b - t) * 2 > h)
                continue;
            int toLeft = rr, toRight = w - l, toTop = b, toBottom = h - t;
            int least = Math.min(Math.min(toLeft, toRight), Math.min(toTop, toBottom));
            if (least == toLeft)
                out[LEFT] = Math.max(out[LEFT], toLeft);
            else if (least == toRight)
                out[RIGHT] = Math.max(out[RIGHT], toRight);
            else if (least == toTop)
                out[TOP] = Math.max(out[TOP], toTop);
            else
                out[BOTTOM] = Math.max(out[BOTTOM], toBottom);
        }
        return out;
    }

    /**
     * Display-space insets (a dw x dh display) in a view whose top-left corner is at (x, y) on the display and is
     * w x h: what of each inset reaches into the view.
     */
    static int[] inView(int[] display, int dw, int dh, int x, int y, int w, int h) {
        int[] out = new int[4];
        if (display == null || w <= 0 || h <= 0)
            return out;
        out[LEFT] = clamp(display[LEFT] - x, w);
        out[RIGHT] = clamp(display[RIGHT] - (dw - (x + w)), w);
        out[TOP] = clamp(display[TOP] - y, h);
        out[BOTTOM] = clamp(display[BOTTOM] - (dh - (y + h)), h);
        return out;
    }

    /**
     * A view's insets (the view w x h) in a surface at (sx, sy) inside it, sw x sh: the same as inView, the view
     * standing for the display.
     */
    static int[] forSurface(int[] view, int w, int h, int sx, int sy, int sw, int sh) {
        return inView(view, w, h, sx, sy, sw, sh);
    }

    /** The insets as fractions of the surface {left, right, top, bottom}, each 0..MOST (NaN and negatives 0). */
    static float[] fractions(int[] px, int w, int h) {
        float[] out = new float[4];
        if (px == null || w <= 0 || h <= 0)
            return out;
        out[LEFT] = fraction(px[LEFT], w);
        out[RIGHT] = fraction(px[RIGHT], w);
        out[TOP] = fraction(px[TOP], h);
        out[BOTTOM] = fraction(px[BOTTOM], h);
        return out;
    }

    private static float fraction(int px, int size) {
        float v = px / (float) size;
        return v != v || v < 0f ? 0f : Math.min(v, MOST);
    }

    private static int clamp(int v, int most) {
        return v < 0 ? 0 : Math.min(v, most);
    }

    /** "L/R/T/B" for the log; "-" for a source Android does not have. */
    static String describe(int[] px) {
        if (px == null || px.length < 4)
            return "-";
        return px[LEFT] + "/" + px[RIGHT] + "/" + px[TOP] + "/" + px[BOTTOM];
    }

    // ---- v1.0.2 (v49): the system bars, and the whole path in one place ------------------------------------------

    /**
     * The system bars that cover the window now, in window pixels. Android 11+ (api30): the visible
     * WindowInsets.getInsets(Type.systemBars()), which are 0 while immersive mode really hides the bars and, e.g.,
     * right 58 when a ROM (TECNO HiOS) or the player keeps the navigation bar on screen; the launcher's Fullscreen
     * does not matter there. Before 11: the legacy getSystemWindowInset*() only when Fullscreen is off (with the
     * immersive flags they report bars that are hidden). null when nothing is known.
     */
    static int[] visibleBars(boolean api30, int[] visible30, boolean fullscreen, int[] legacy) {
        if (api30)
            return visible30;
        return fullscreen ? null : legacy;
    }

    /**
     * Every source together, in the game's surface: the cutout's three (window insets, ignoring visibility, the
     * display's own, display already mapped into the window by inView) and the visible system bars, the largest per
     * side, moved into the surface (sx, sy, sw x sh) inside the w x h window. A bar or notch the surface does not
     * reach (a ROM that shrank or moved the surface off it) leaves no inset.
     */
    static int[] surfacePx(int[] dispatched, int[] ignoring, int[] display, int[] bars, int w, int h, int sx, int sy,
                           int sw, int sh) {
        return forSurface(max(dispatched, ignoring, display, bars), w, h, sx, sy, sw, sh);
    }

    /**
     * True when next lowers a side applied has (0.045 -> 0 while a dialog or the bars come and go), in the same
     * rotation: such a value is read again a moment later before it replaces a valid inset. Raises, a first value
     * and a new rotation apply at once.
     */
    static boolean lowersSameRotation(float[] applied, float[] next, int appliedRotation, int rotation) {
        if (applied == null || next == null || appliedRotation != rotation)
            return false;
        for (int i = 0; i < 4 && i < applied.length && i < next.length; i++)
            if (next[i] < applied[i])
                return true;
        return false;
    }

    /**
     * The one-line diagnostic port.log gets when it changes: every Android source as it was, so a ROM's own
     * behaviour shows in the log exactly.
     */
    static String diagnostic(int sw, int sh, int sx, int sy, int ww, int wh, int wx, int wy, int rw, int rh,
                             int rotation, int[] cut, int[] ignCut, int[] sysVis, int[] navIgn, int[] disp,
                             int[] px, float[] fractions, boolean fullscreen) {
        StringBuilder out = new StringBuilder("[gtaind] insets: surface ");
        out.append(sw).append('x').append(sh).append(" (at ").append(sx).append(',').append(sy).append("), window ")
                .append(ww).append('x').append(wh).append(" (at ").append(wx).append(',').append(wy).append("), real ")
                .append(rw).append('x').append(rh).append(", rot ").append(rotation)
                .append(", cut ").append(describe(cut))
                .append(", ignCut ").append(describe(ignCut))
                .append(", sysVis ").append(describe(sysVis))
                .append(", navIgn ").append(describe(navIgn))
                .append(", disp ").append(describe(disp))
                .append(" -> px ").append(describe(px));
        if (fractions != null && fractions.length >= 4)
            out.append(String.format(java.util.Locale.US, " (left %.4f right %.4f top %.4f bottom %.4f)",
                    fractions[LEFT], fractions[RIGHT], fractions[TOP], fractions[BOTTOM]));
        out.append(fullscreen ? ", fullscreen" : ", bars shown (Fullscreen off)");
        return out.toString();
    }
}
