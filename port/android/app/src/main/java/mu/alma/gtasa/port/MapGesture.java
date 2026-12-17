package mu.alma.gtasa.port;

/**
 * One step of a two-finger gesture on the map screen, as the game takes it (Frontend.cpp's PortMapApplyGesture): the
 * pan is how far the fingers' centre moved, as a fraction of the view; the zoom is the new span over the old (fingers
 * apart zoom in), around the new centre. Plain Java, so it is tested on the PC.
 */
final class MapGesture {
    final float dx, dy, zoom, cx, cy;

    private MapGesture(float dx, float dy, float zoom, float cx, float cy) {
        this.dx = dx;
        this.dy = dy;
        this.zoom = zoom;
        this.cx = cx;
        this.cy = cy;
    }

    /** The step from the fingers at (a0, b0) to (a1, b1) in a w x h view; null when the fingers are too close to tell. */
    static MapGesture pinch(float ax0, float ay0, float bx0, float by0, float ax1, float ay1, float bx1, float by1,
                            int w, int h) {
        if (w <= 0 || h <= 0)
            return null;
        float span0 = (float) Math.hypot(bx0 - ax0, by0 - ay0);
        float span1 = (float) Math.hypot(bx1 - ax1, by1 - ay1);
        float min = Math.min(w, h) * 0.02f;
        if (span0 < min || span1 < min)
            return null;
        float cx0 = (ax0 + bx0) * 0.5f, cy0 = (ay0 + by0) * 0.5f;
        float cx1 = (ax1 + bx1) * 0.5f, cy1 = (ay1 + by1) * 0.5f;
        float zoom = span1 / span0;
        // one event's step is small; a jump (a finger swapped or lost) is not a pinch
        if (zoom < 0.5f || zoom > 2f)
            return null;
        return new MapGesture((cx1 - cx0) / w, (cy1 - cy0) / h, zoom, cx1 / w, cy1 / h);
    }
}
