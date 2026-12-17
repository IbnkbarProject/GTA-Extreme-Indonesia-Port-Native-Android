package mu.alma.gtasa.port;

/**
 * v1.0.3: Ukuran Peta, the radar's size as a percent of PC's (the launcher's slider and the in-game one: 70% to 185%
 * in steps of 5%, 135% by default). The game's side is port/linux/platform/radar_scale.h: the same sums, so the touch
 * zones (HudLayoutManager.radarRect) sit where the disc is drawn. No Android classes: the host tests run it.
 */
final class RadarScale {

    static final String KEY = HudBackupStore.KEY_RADAR_SCALE;  // "radar_scale", an int percent
    static final int MIN_PERCENT = 70, MAX_PERCENT = 185, STEP_PERCENT = 5, DEFAULT_PERCENT = 135;
    static final float PC_HEIGHT = 76f, HUD_HEIGHT = 448f, BORDER = 4f, ANDROID_TOP = 22f;
    /** 21.4: the room under v1.0.2's 1.35 disc (124 - 76 * 1.35), its border included. */
    static final float PC_BOTTOM_ROOM = 124f - 76f * 1.35f;

    private RadarScale() {
    }

    /** A percent from the prefs or a slider: in range and on a 5% step. */
    static int clampPercent(int percent) {
        if (percent < MIN_PERCENT)
            percent = MIN_PERCENT;
        if (percent > MAX_PERCENT)
            percent = MAX_PERCENT;
        return MIN_PERCENT + Math.round((percent - MIN_PERCENT) / (float) STEP_PERCENT) * STEP_PERCENT;
    }

    static float factor(int percent) {
        return clampPercent(percent) / 100f;
    }

    /** launcher.conf's radar_scale= ("1.35"). */
    static String confValue(int percent) {
        int p = clampPercent(percent);
        return (p / 100) + "." + (p % 100 < 10 ? "0" : "") + (p % 100);
    }

    /** The slider's position for a percent (0 to steps()). */
    static int progressOf(int percent) {
        return (clampPercent(percent) - MIN_PERCENT) / STEP_PERCENT;
    }

    static int percentOf(int progress) {
        return clampPercent(MIN_PERCENT + progress * STEP_PERCENT);
    }

    static int steps() {
        return (MAX_PERCENT - MIN_PERCENT) / STEP_PERCENT;
    }

    /** The disc's height in HUD units. */
    static float heightUnits(float scale) {
        return PC_HEIGHT * clampFactor(scale);
    }

    static float clampFactor(float scale) {
        if (!(scale > 0f))
            return DEFAULT_PERCENT / 100f;
        return Math.max(MIN_PERCENT / 100f, Math.min(MAX_PERCENT / 100f, scale));
    }

    /** PC HUD: the disc's top up from the bottom of the 448-unit HUD (radar_scale.h PcTopFromBottom). */
    static float pcTopFromBottom(float scale) {
        float height = heightUnits(scale);
        float top = height + PC_BOTTOM_ROOM;
        top = Math.min(top, HUD_HEIGHT - ANDROID_TOP);
        return Math.max(top, height + BORDER);
    }
}
