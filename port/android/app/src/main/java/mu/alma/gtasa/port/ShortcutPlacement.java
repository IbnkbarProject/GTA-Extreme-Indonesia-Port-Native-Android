package mu.alma.gtasa.port;

import java.util.List;

/**
 * v1.1.0 (55) P03: where a new floating shortcut goes. Only the new button is placed (the others never move): the
 * first spot on a grid over the visible area (the safe insets left out) that overlaps no button, nearest first to
 * v1.0.3's first spot (right of the middle, 60% / 40%); with no free spot left, the spot overlapping the least
 * (ties: nearest that same point). Never refused: there is no count limit. Pure, pixels in and out: host-tested.
 */
final class ShortcutPlacement {
    static final float START_X = 0.60f, START_Y = 0.40f;

    /**
     * existing: the buttons' rectangles {left, top, right, bottom}; bw, bh: the new button's size; w, h: the screen;
     * insetLeft, insetRight: the cutout's safe insets (px). Returns the new button's centre {x, y}.
     */
    static float[] place(List<float[]> existing, float bw, float bh, float w, float h, float insetLeft,
                         float insetRight) {
        float minX = insetLeft + bw * 0.5f, maxX = w - insetRight - bw * 0.5f;
        float minY = bh * 0.5f, maxY = h - bh * 0.5f;
        if (minX > maxX)
            minX = maxX = w * 0.5f;
        if (minY > maxY)
            minY = maxY = h * 0.5f;
        float startX = clamp(w * START_X, minX, maxX), startY = clamp(h * START_Y, minY, maxY);
        float stepX = Math.max(1f, bw * 1.08f), stepY = Math.max(1f, bh * 1.15f);
        // the grid runs through the start point, so a free start is taken as it is
        int left = (int) Math.floor((startX - minX) / stepX), right = (int) Math.floor((maxX - startX) / stepX);
        int up = (int) Math.floor((startY - minY) / stepY), down = (int) Math.floor((maxY - startY) / stepY);
        float bestX = startX, bestY = startY, bestOverlap = Float.MAX_VALUE, bestDistance = Float.MAX_VALUE;
        for (int i = -left; i <= right; i++) {
            for (int j = -up; j <= down; j++) {
                float cx = startX + i * stepX, cy = startY + j * stepY;
                float overlap = overlap(existing, cx - bw * 0.5f, cy - bh * 0.5f, cx + bw * 0.5f, cy + bh * 0.5f);
                float dx = (cx - startX) / w, dy = (cy - startY) / h;
                float distance = dx * dx + dy * dy;
                if (overlap < bestOverlap || (overlap == bestOverlap && distance < bestDistance)) {
                    bestOverlap = overlap;
                    bestDistance = distance;
                    bestX = cx;
                    bestY = cy;
                }
            }
        }
        return new float[]{bestX, bestY};
    }

    /** The area the rectangle (l, t, r, b) shares with the buttons. */
    static float overlap(List<float[]> existing, float l, float t, float r, float b) {
        float sum = 0f;
        for (int k = 0; k < existing.size(); k++) {
            float[] e = existing.get(k);
            float ow = Math.min(r, e[2]) - Math.max(l, e[0]), oh = Math.min(b, e[3]) - Math.max(t, e[1]);
            if (ow > 0f && oh > 0f)
                sum += ow * oh;
        }
        return sum;
    }

    private static float clamp(float v, float lo, float hi) {
        return v < lo ? lo : v > hi ? hi : v;
    }

    // Reserve an upper-left strip for pins, away from the right thumb and
    // the centre of the camera. Leave HUD controls and existing pins intact.
    static float[] rail(List<float[]> occupied,float bw,float bh,float w,float h,float left,float right) {
        float gap=.016f*Math.min(w,h);
        float start=Math.max(.285f*w,left+bw*.5f+gap);
        for (int row=0;row<2;row++) {
            float y=Math.max(.174f*h,bh*.5f+gap)+row*(bh+gap);
            for (float x=start;x+bw*.5f<=Math.min(.495f*w,w-right-gap);x+=Math.max(1f,gap)) {
                if (overlap(occupied,x-bw*.5f,y-bh*.5f,x+bw*.5f,y+bh*.5f)==0)
                    return new float[]{x,y};
            }
        }
        return place(occupied,bw,bh,w,h,left,right);
    }

    private ShortcutPlacement() {
    }
}
