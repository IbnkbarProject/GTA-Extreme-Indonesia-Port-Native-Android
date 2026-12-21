package mu.alma.gtasa.port;

import java.util.ArrayList;
import java.util.List;

/**
 * Normalized GTA Mobile actions and the Classic PS pad, shared by the game and editor.
 * Layouts and saved overrides can be tested without an Android runtime.
 *
 * Positions are fractions of the screen's width and height; a radius is a fraction of the screen's short side.
 *
 * Phase 7E: the launcher's HUD Android puts the game's radar in the top left corner (Radar.h's PortRadarLeft and
 * PortRadarTopFromBottom: 28 and 22 of 640 x 448), so that style has its own zones (zones(true, w, h)) and the left
 * side moves: the FPS badge right of the radar, the dock and L1 / L2 below it, the D-pad into the freed bottom left.
 *
 * Phase 7G: the radar is 1.35x on Android (gtaind_mods.h PORT_RADAR_SCALE), so its zone, and the FPS badge beside it,
 * are worked out from the screen's size (radarRect), not fixed fractions.
 */
final class HudLayoutManager {

    // contexts
    static final int FOOT = 0, VEHICLE = 1, BIKE = 2, AIR = 3, CUTSCENE = 4, DPAD = 5, SETTINGS = 6;
    /**
     * v1.0.0 (v41): DYOM's camera / placing screen in GTA Mobile (the game's state bit 8192): the left stick moves the
     * camera (Circle held with it), a drag on the right turns it (the left stick alone), and four labelled keys: NAIK and
     * TURUN (Square with the stick up / down: its height), PILIH (Cross) and BATAL (F, Triangle). Not in the HUD editor.
     */
    static final int DYOM_CAM = 7;
    /**
     * v1.0.1: a rhythm or button minigame (the game's state bit 32768, osw_linux.cpp / play_policy.h): the Lowrider
     * challenge and Cesar Vialpando (LOWGAME, the right stick), the dance floor and Life's a Beach (DANCE), the casino
     * games, basketball. The PS controller in both styles: a big D-pad on the left, the diamond and R1 on the right, L1
     * by the D-pad, the camera and pause at the top, and the bottom middle and right clear for LD_BEAT's ring and the
     * arrows sliding to it (BEAT_ZONE). Not in the HUD editor.
     */
    static final int PS_MINIGAME = 8;
    static final int[] ALL_CONTEXTS = {FOOT, VEHICLE, BIKE, AIR, CUTSCENE, DPAD, SETTINGS, DYOM_CAM, PS_MINIGAME};

    /*
     * v1.0.1: what main.scm's BDISPLY (0x1CDEA, read-only v7.1) draws on a 640 x 448 screen: the target ring (sprite
     * 17, 64 x 64) at x 265 + 53.6 (G4152 + 800 / 5300 of G4160's 355), y 390 (G4156), and the 32 x 32 arrows from x 265
     * to 620. With their halves and a margin: x 0.36 to the right edge, y 0.77 to the bottom. Nothing of PS_MINIGAME's
     * may touch it.
     */
    static final Zone BEAT_ZONE = new Zone("LD_BEAT RING / ARROWS", 0.36f, 0.77f, 1f, 1f);

    // ---- the controls ---------------------------------------------------------------------------------------------
    // top centre
    static final String CAMERA = "camera", PAUSE = "pause";
    // the GTA Extreme Indonesia dock, down the left edge (no skin key: L1+L2 / L1+R2 open skin_o's wardrobe)
    static final String EYE = "eye", CLEO = "cleo", CHEAT = "cheat", KEYBOARD = "keyboard";
    static final String[] DOCK = {EYE, CLEO, CHEAT, KEYBOARD};
    static final String STICK = "stick";
    // a cutscene
    static final String SKIP = "skip";
    // v1.0.0 (v41): DYOM's camera screen (DYOM_CAM)
    static final String DYOM_UP = "dyom_up", DYOM_DOWN = "dyom_down", DYOM_SELECT = "dyom_select",
            DYOM_CANCEL = "dyom_cancel";
    static final String[] DYOM_KEYS = {DYOM_UP, DYOM_DOWN, DYOM_SELECT, DYOM_CANCEL};
    static final String[] DYOM_LABELS = {"NAIK", "TURUN", "PILIH", "BATAL"};
    // the D-pad
    static final String DPAD_UP = "dup", DPAD_DOWN = "ddown", DPAD_LEFT = "dleft", DPAD_RIGHT = "dright";
    // a settings screen
    static final String NAV_LEFT = "nav_left", NAV_UP = "nav_up", NAV_DOWN = "nav_down", NAV_RIGHT = "nav_right",
            NAV_ENTER = "nav_enter";
    // the PS pad
    static final String CROSS = "cross", CIRCLE = "circle", SQUARE = "square", TRIANGLE = "triangle",
            L1 = "l1", L2 = "l2", R1 = "r1", R2 = "r2", L3 = "l3", R3 = "r3";

    /** One control, placed: centre and radius in pixels. */
    static final class Slot {
        final String id;
        float x, y, r, factor = 1f;

        Slot(String id, float x, float y, float r) {
            this.id = id;
            this.x = x;
            this.y = y;
            this.r = r;
        }

        boolean overlaps(Slot o) {
            float dx = x - o.x, dy = y - o.y, rr = r + o.r;
            return dx * dx + dy * dy < rr * rr;
        }
    }

    /** A rectangle of the screen the game draws its own HUD in, as fractions; nothing of ours may cover it. */
    static final class Zone {
        final String label;
        final float left, top, right, bottom;

        Zone(String label, float left, float top, float right, float bottom) {
            this.label = label;
            this.left = left;
            this.top = top;
            this.right = right;
            this.bottom = bottom;
        }

        boolean touches(float x, float y, float r, float w, float h) {
            float cx = Math.max(left * w, Math.min(x, right * w));
            float cy = Math.max(top * h, Math.min(y, bottom * h));
            float dx = x - cx, dy = y - cy;
            return dx * dx + dy * dy < r * r;
        }
    }

    /*
     * Phase 7G: the radar is 1.35 times PC's (gtaind_mods.h's PORT_RADAR_SCALE: 102.6 of 448 HUD units tall), so its
     * zone is worked out the way the game draws it, with the widescreen fix on (the launcher's default): HUD x units are
     * h / 480 pixels, y units h / 448, the width is the height's pixels * 0.80354 / 0.831 (gtaind_formats.h's
     * WsRadarWidthUnits) and the disc's border 4 units round it. PC's sits 40 from the left with its top 124 up from
     * the bottom, HUD Android's 28 from the left and 22 from the top. A fraction of the width then depends on the
     * screen's aspect: about 0.14 at 20:9, 0.17 at 16:9, 0.23 at 4:3.
     */
    static final float RADAR_SCALE = 1.35f;
    static final float RADAR_HEIGHT_UNITS = 76f * RADAR_SCALE;
    /**
     * v1.0.3: Ukuran Peta (RadarScale): the factor the game draws the radar at now. The launcher, the HUD editor and
     * the game set it from the prefs (setRadarScale); the zones below follow it, so no button lands on a bigger disc.
     */
    private static volatile float radarScale = RADAR_SCALE;

    static void setRadarScale(float scale) {
        radarScale = RadarScale.clampFactor(scale);
    }

    static float radarScale() {
        return radarScale;
    }
    static final float RADAR_BORDER_UNITS = 4f;
    // v1.1.0 (56) P08: the port draws the radar circular (gtaind_formats.h PortRadarWidthScale: 0.831 / 0.831) unless
    // the ini sets RadarWidthScale: a round radar is a circle, a square one a square (was 0.80354591724f / 0.831f)
    static final float RADAR_WIDTH_PER_HEIGHT = 1f;
    /** Room kept round the radar, as fractions of the screen's width and height. */
    static final float RADAR_MARGIN = 0.012f;

    /** The radar with its border and margin: left, top, right, bottom as fractions of a w x h screen. */
    static float[] radarRect(boolean android, float w, float h) {
        return radarRect(android, w, h, radarScale);
    }

    /** The same for a radar scale (v1.0.3: 0.70 to 1.85; PC's top grows upwards, radar_scale.h). */
    static float[] radarRect(boolean android, float w, float h, float scale) {
        if (w <= 0 || h <= 0) { w = 1920; h = 1080; }
        float multX = h / 480f, multY = h / 448f;
        float heightPx = RadarScale.heightUnits(scale) * multY, widthPx = heightPx * RADAR_WIDTH_PER_HEIGHT;
        float bx = RADAR_BORDER_UNITS * multX, by = RADAR_BORDER_UNITS * multY;
        float left = (android ? 28f : 40f) * multX;
        float top = android ? 22f * multY : h - RadarScale.pcTopFromBottom(scale) * multY;
        float right = (left + widthPx + bx) / w + RADAR_MARGIN;
        if (android)
            return new float[]{0f, 0f, right, Math.min(1f, (top + heightPx + by) / h + RADAR_MARGIN)};
        return new float[]{0f, Math.max(0f, (top - by) / h - RADAR_MARGIN), right, 1f};
    }

    /**
     * v1.1.0 (56) P08: the radar itself in pixels, {left, top, right, bottom}, without its border or margin: the box
     * its circle or square fills (the HUD editor's preview of BENTUK MINIMAP). radarRect is this plus the room kept.
     */
    static float[] radarBox(boolean android, float w, float h) {
        if (w <= 0 || h <= 0) { w = 1920; h = 1080; }
        float multX = h / 480f, multY = h / 448f;
        float heightPx = RadarScale.heightUnits(radarScale) * multY, widthPx = heightPx * RADAR_WIDTH_PER_HEIGHT;
        float left = (android ? 28f : 40f) * multX;
        float top = android ? 22f * multY : h - RadarScale.pcTopFromBottom(radarScale) * multY;
        return new float[]{left, top, left + widthPx, top + heightPx};
    }

    /** The FPS badge's top-left corner, as fractions (GameActivity places the badge there). */
    static float[] fpsBadgeAt(boolean android, float w, float h) {
        return android ? new float[]{radarRect(true, w, h)[2] + 0.004f, 0.012f} : new float[]{0.006f, 0.012f};
    }

    /** The weapon icon, clock, health, armour and money; the FPS badge; the square minimap, on a w x h screen. */
    static Zone[] zones(boolean android, float w, float h) {
        float[] radar = radarRect(android, w, h);
        Zone hud = new Zone("WEAPON / HEALTH / MONEY HUD", 0.72f, 0f, 1f, 0.30f);
        Zone map = new Zone("MINIMAP", radar[0], radar[1], radar[2], radar[3]);
        if (android) {
            float[] badge = fpsBadgeAt(true, w, h);
            return new Zone[]{hud, new Zone("FPS", badge[0] - 0.004f, 0f, badge[0] + 0.106f, 0.10f), map};
        }
        return new Zone[]{hud, new Zone("FPS", 0f, 0f, 0.12f, 0.12f), map};
    }

    /** The layout's own limits on the player's size setting: past them the pad's keys could not stay apart. */
    static final float MIN_SCALE = 0.7f, MAX_SCALE = 1.3f;

    private static final class Def {
        final String id;
        final float fx, fy, fr;  // fractions: x of the width, y of the height, r of the short side
        final boolean scaled;    // follows the player's size setting
        float ox, oy;            // an offset from (fx, fy) in short sides, scaled with the size (the diamond)

        Def(String id, float fx, float fy, float fr, boolean scaled) {
            this.id = id;
            this.fx = fx;
            this.fy = fy;
            this.fr = fr;
            this.scaled = scaled;
        }

        Def withOffset(float x, float y) {
            ox = x;
            oy = y;
            return this;
        }
    }

    private static Def d(String id, float x, float y, float r) {
        return new Def(id, x, y, r, true);
    }

    // the dock's column and rows, below the FPS badge
    static final float DOCK_X = 0.045f;
    static final float[] DOCK_Y = {0.215f, 0.305f, 0.395f, 0.485f};
    static final float DOCK_R = 0.034f;

    // HUD Android's dock: the same column, below the radar (Phase 7G: below the 1.35x radar's zone, about 0.30 tall)
    static final float[] ANDROID_DOCK_Y = {0.350f, 0.440f, 0.530f, 0.620f};

    // Phase 7I: the eye during a cutscene, clear of the help box (top left), the subtitles (bottom centre), SKIP and
    // each style's radar zone (HUD Android's top left, PC's bottom left)
    static final float[] CUTSCENE_EYE_ANDROID = {0.055f, 0.855f};
    static final float[] CUTSCENE_EYE_PC = {DOCK_X, 0.620f};

    private static void dock(List<Def> out, boolean android) {
        float[] ys = android ? ANDROID_DOCK_Y : DOCK_Y;
        for (int i = 0; i < DOCK.length; i++)
            out.add(new Def(DOCK[i], DOCK_X, ys[i], DOCK_R, false));
    }

    private static void dpad(List<Def> out, float x, float y) {
        out.add(new Def(DPAD_UP, x, y, 0.046f, true));
        out.add(new Def(DPAD_DOWN, x, y, 0.046f, true));
        out.add(new Def(DPAD_LEFT, x, y, 0.046f, true));
        out.add(new Def(DPAD_RIGHT, x, y, 0.046f, true));
    }

    /** The pad in play: the same buttons in every context (the game reads them by what CJ is doing). */
    private static void psPad(List<Def> out, boolean android) {
        out.add(d(CAMERA, 0.455f, 0.080f, 0.034f));
        out.add(d(PAUSE, 0.545f, 0.080f, 0.034f));
        dock(out, android);
        if (android) {
            // left, HUD Android: the shoulders below the FPS badge right of the radar, the D-pad where PC's radar
            // was (bottom left), the stick and L3 beside it
            out.add(d(L1, 0.270f, 0.205f, 0.040f));
            out.add(d(L2, 0.370f, 0.205f, 0.040f));
            dpad(out, ANDROID_DPAD_X, ANDROID_DPAD_Y);
            out.add(d(STICK, 0.375f, 0.640f, 0.140f));
            out.add(d(L3, 0.470f, 0.900f, 0.038f));
        } else {
            // left: shoulders under the FPS badge, the D-pad above the minimap, the stick and L3 beside it
            out.add(d(L1, 0.170f, 0.200f, 0.040f));
            out.add(d(L2, 0.270f, 0.200f, 0.040f));
            dpad(out, 0.165f, 0.500f);
            out.add(d(STICK, 0.339f, 0.710f, 0.140f));
            out.add(d(L3, 0.430f, 0.900f, 0.038f));
        }
        // right: the diamond, R1 and R2 under the HUD band (y >= 0.31), R3 beside the diamond
        float cx = 0.850f, cy = 0.640f, off = 0.124f;
        out.add(new Def(TRIANGLE, cx, cy, 0.060f, true).withOffset(0f, -off));
        out.add(new Def(CIRCLE, cx, cy, 0.060f, true).withOffset(off, 0f));
        out.add(new Def(CROSS, cx, cy, 0.066f, true).withOffset(0f, off));
        out.add(new Def(SQUARE, cx, cy, 0.060f, true).withOffset(-off, 0f));
        out.add(d(R1, 0.745f, 0.365f, 0.040f));
        out.add(d(R2, 0.655f, 0.365f, 0.040f));
        out.add(d(R3, 0.700f, 0.890f, 0.036f));
    }

    /**
     * v1.0.0 (v41): DYOM's camera screen: pause, the dock and the stick where GTA Mobile has them on foot, and on the
     * right NAIK over TURUN at the edge, BATAL and PILIH beside them; under the HUD band, the camera's drag between.
     */
    private static void dyomCam(List<Def> out, boolean android) {
        out.add(d(PAUSE, .545f, .08f, .036f));
        dock(out, android);
        out.add(d(STICK, android ? .216f : .296f, .713f, .133f));
        out.add(d(DYOM_UP, .915f, .500f, .052f));
        out.add(d(DYOM_DOWN, .915f, .730f, .052f));
        out.add(d(DYOM_SELECT, .795f, .800f, .060f));
        out.add(d(DYOM_CANCEL, .795f, .570f, .050f));
    }

    /** The label a DYOM_CAM key shows, or null. */
    static String dyomLabel(String id) {
        for (int i = 0; i < DYOM_KEYS.length; i++)
            if (DYOM_KEYS[i].equals(id)) return DYOM_LABELS[i];
        return null;
    }

    /** A settings screen: ◀ ▲ ▼ ▶ in a compact row at the bottom left, ENTER at the bottom right. */
    private static void settings(List<Def> out) {
        String[] ids = {NAV_LEFT, NAV_UP, NAV_DOWN, NAV_RIGHT};
        for (int i = 0; i < ids.length; i++)
            out.add(new Def(ids[i], 0.050f + i * 0.042f, 0.905f, 0.031f, false));
        // right of KEMBALI (FEDS_TB at 490, 380 of 640 x 448 on Options and Language), clear of the value column
        out.add(new Def(NAV_ENTER, 0.950f, 0.905f, 0.036f, false));
    }

    static final float ANDROID_DPAD_X = 0.155f, ANDROID_DPAD_Y = 0.790f;

    static final String LEFT = "steer_left", RIGHT = "steer_right", BEHIND = "behind";
    /*
     * Phase 7G: which pad button each GTA Mobile action presses. The touch pad is an SDL virtual controller with no
     * vendor id, so the game binds it with InitDefaultControlConfigJoyPad's generic table (ControllerConfig.cpp), the
     * PS2 layout: window_sdl2.cpp's controllerButtons put SDL B (Circle) at DirectInput button 1 = PED_FIREWEAPON /
     * VEHICLE_FIREWEAPON, A (Cross) at 2 = PED_SPRINT / VEHICLE_ACCELERATE, X (Square) at 3 = PED_JUMPING /
     * VEHICLE_BRAKE, Y (Triangle) at 4 = VEHICLE_ENTER_EXIT; L1 7 = PED_ANSWER_PHONE, R1 8 = PED_LOCK_TARGET /
     * VEHICLE_HANDBRAKE, L3 10 = PED_DUCK / VEHICLE_HORN, R3 11 = TOGGLE_SUBMISSIONS, L2/R2 5/6 = the weapon cycle.
     * 7F's table had the four face buttons as an Xbox pad's (fire on Cross, enter on Circle): Enter fired the gun and
     * Fire sprinted. The icons (ICONS) and their places (ARC) are unchanged; only the buttons under them are put right.
     */
    private static final String[][] ACTIONS = {
            {CIRCLE, CROSS, SQUARE, R1, TRIANGLE, L3, L2, R2, L1},
            {CROSS, SQUARE, R1, CIRCLE, TRIANGLE, L3, "radio", BEHIND, R3},
            {CROSS, SQUARE, R1, L3, TRIANGLE, CIRCLE},
            {CROSS, SQUARE, CIRCLE, R3, TRIANGLE, L2, R2}
    };
    /** The action each context's enter / exit and phone buttons are (shown only when they can be used, Phase 7G). */
    static final String MOBILE_ENTER = TRIANGLE, MOBILE_PHONE = L1;
    private static final String[][] ICONS = {
            {"melee", "sprint", "jump", "aim", "enter", "crouch", "weapon_prev", "weapon_next", "phone"},
            {"gas", "brake", "handbrake", "fire", "enter", "horn", "radio", "behind", "submission"},
            // v1.0.0 (v41): the bicycle's pedal (Cross, VEHICLE_ACCELERATE) has its own icon, not the running feet
            {"pedal", "brake", "jump", "bell", "enter", "fire"},
            {"throttle_up", "throttle_down", "fire", "gear", "enter", "yaw_left", "yaw_right"}
    };
    // Right thumb. The large primary buttons form an arc, with a straight row
    // for the two weapon arrows and stats. All replacements inherit these homes.
    private static final float[][] ARC = {
            {.920f,.702f,.071f}, {.805f,.844f,.062f}, {.687f,.790f,.052f},
            {.920f,.514f,.055f}, {.805f,.580f,.053f}, {.582f,.852f,.043f},
            {.805f,.370f,.036f}, {.900f,.370f,.036f}, {.710f,.370f,.041f}
    };

    static final Zone SPEEDOMETER = new Zone("SPEEDOMETER", .70f,.64f,1f,1f);
    static Zone[] withGauge(Zone[] zones) {
        int n=zones==null ? 0 : zones.length;
        Zone[] out=new Zone[n+1];
        if (n>0) System.arraycopy(zones,0,out,0,n);
        out[n]=SPEEDOMETER;
        return out;
    }
    static boolean driving(int context) { return context==VEHICLE || context==BIKE || context==AIR; }

    // Rows above the CLEO dial, aligned across car, bicycle and aircraft.
    // Indices are the stable ACTIONS order, independent of which buttons exist.
    private static final float[][] DRIVE_ARC = {
            {.924f,.540f,.067f}, {.799f,.540f,.058f}, {.686f,.540f,.051f},
            {.924f,.376f,.052f}, {.799f,.376f,.050f}, {.626f,.716f,.045f},
            {.586f,.376f,.041f}, {.586f,.540f,.041f}, {.686f,.376f,.041f}
    };
    private static final int[] BIKE_HOMES = {0,1,2,5,4,3};
    private static final int[] AIR_HOMES = {0,1,3,8,4,7,2};

    private static float[] arc(int context, int i) {
        if (context==FOOT) return ARC[i];
        return DRIVE_ARC[context==BIKE ? BIKE_HOMES[i] : context==AIR ? AIR_HOMES[i] : i];
    }

    static String sprite(int context, String id, boolean armed) {
        if (CAMERA.equals(id)) return "view";
        String contextual = NativeControls.iconOfSlot(id);  // v1.1.0 (56) P07
        if (contextual != null) return contextual;
        if (context < ACTIONS.length)
            for (int i = 0; i < ACTIONS[context].length; i++)
                if (ACTIONS[context][i].equals(id))
                    return context == FOOT && armed && CIRCLE.equals(id) ? "fire" : ICONS[context][i];
        return id;
    }

    /** The action icon's name a GTA Mobile slot shows in a context, or null when the slot is not one of them. */
    static String actionOf(int context, String id) {
        if (context < 0 || context >= ACTIONS.length) return null;
        for (int i = 0; i < ACTIONS[context].length; i++)
            if (ACTIONS[context][i].equals(id)) return ICONS[context][i];
        return null;
    }

    /*
     * v1.1.0 (55) FIX 5: the bicycle's jump (the shoe, BIKE's slot R1) presses L1. CBmx::ProcessBunnyHop (Bmx.cpp)
     * reads LeftShoulder1: the touch pad's L1 is SDL's left shoulder, DirectInput button 7, VEHICLE_FIREWEAPON_ALT
     * (ControllerConfig.cpp's joypad table) and so LeftShoulder1; R1 is button 8, VEHICLE_HANDBRAKE, RightShoulder1,
     * which a bicycle does not jump with. Only GTA Mobile's BIKE slot: the slot keeps its id (R1), so a saved layout
     * keeps the button where the player put it; Classic PS Pad, cars, motorbikes (VEHICLE) and on foot are as before.
     */
    static boolean bikeJumpOnL1(boolean mobile, int context, String id) {
        return mobile && context == BIKE && R1.equals(id) && "jump".equals(actionOf(context, id));
    }

    /** The pad slot a control presses: its own, but GTA Mobile's bicycle jump presses L1 (bikeJumpOnL1). */
    static String pressedSlot(boolean mobile, int context, String id) {
        return bikeJumpOnL1(mobile, context, id) ? L1 : id;
    }

    /** The pad slot a GTA Mobile action icon is on in a context, or null. */
    static String slotOf(int context, String icon) {
        if (context < 0 || context >= ACTIONS.length) return null;
        for (int i = 0; i < ICONS[context].length; i++)
            if (ICONS[context][i].equals(icon)) return ACTIONS[context][i];
        return null;
    }

    /**
     * Phase 7G: whether GTA Mobile shows a control now. On foot, Enter only with a vehicle in reach (the game's state
     * bit 2048) and the phone only while it rings or a call is on (4096); in a vehicle Exit always shows. The editor
     * (editing) shows both, so they can be placed. Classic PS Pad shows everything as before.
     */
    static boolean shown(boolean mobile, int context, String id, boolean nearVehicle, boolean phoneActive,
                         boolean editing) {
        if (!mobile || editing) return true;
        if (context == FOOT && MOBILE_ENTER.equals(id)) return nearVehicle;
        // Phase 7H: L1 always shows on foot: held it shows the stats (CPad::GetDisplayVitalStats) and it is half of
        // skin_o.cs's L1+L2 / L1+R2; its face is the phone only while the phone is on (face below)
        return true;
    }

    /** Phase 7H: what GTA Mobile's L1 on foot shows: "stats", or "phone" while it rings or a call is on; else null. */
    static String l1Face(boolean mobile, int context, String id, boolean phoneActive) {
        if (!mobile || context != FOOT || !MOBILE_PHONE.equals(id)) return null;
        return phoneActive ? "phone" : "stats";
    }

    static final String DPAD_UP_LEFT="dulp", DPAD_UP_RIGHT="durp", DPAD_DOWN_LEFT="ddlp", DPAD_DOWN_RIGHT="ddrp";

    static int dpadBits(String id) {
        switch (id) {
            case DPAD_UP: return 1;
            case DPAD_RIGHT: return 2;
            case DPAD_DOWN: return 4;
            case DPAD_LEFT: return 8;
            case DPAD_UP_LEFT: return 9;
            case DPAD_UP_RIGHT: return 3;
            case DPAD_DOWN_LEFT: return 12;
            case DPAD_DOWN_RIGHT: return 6;
            default: return 0;
        }
    }

    static int diagonalDegrees(String id) {
        switch (dpadBits(id)) {
            case 9: return -45;
            case 3: return 45;
            case 12: return -135;
            case 6: return 135;
            default: return 0;
        }
    }

    // A cardinal may be held by more than one pad slot. Release only the last owner.
    static final class DpadOwners {
        private int held;
        int active;
        int update(int bits, boolean down) {
            int before = active;
            if (down) held |= 1 << bits;
            else held &= ~(1 << bits);
            active = 0;
            for (int i=1; i<=12; i++) if ((held & (1 << i)) != 0) active |= i;
            return before ^ active;
        }
    }

    static String key(boolean mobile, int context) {
        if (context == PS_MINIGAME) return "layout.lowrider.v1";
        if (!mobile && driving(context)) return "layout.classic_ps.v2."+context;
        return mobile ? "layout.gta_mobile.v2." + context : "layout.classic_ps";
    }

    static boolean arrows(boolean mobile, int context, boolean buttons) {
        return mobile && buttons && (context == VEHICLE || context == BIKE);
    }

    private static List<Def> defs(int context, boolean android, boolean mobile, boolean buttons) {
        List<Def> out = new ArrayList<Def>();
        switch (context) {
            case FOOT:
            case VEHICLE:
            case BIKE:
            case AIR:
                if (!mobile) {
                    psPad(out, android);
                    break;
                }
                out.add(d(CAMERA, .455f, .08f, .036f));
                out.add(d(PAUSE, .545f, .08f, .036f));
                dock(out, android);
                if (arrows(true, context, buttons)) {
                    // Phase 7G: right of the 1.35x PC radar (0.188 of a 16:9 screen's width with its margin)
                    out.add(d(LEFT, .245f, .787f, .064f));
                    out.add(d(RIGHT, .351f, .787f, .064f));
                } else out.add(d(STICK, android ? .216f : .296f, .713f, .133f));
                for (int i = 0; i < ACTIONS[context].length; i++) {
                    float[] at = arc(context, i);
                    out.add(d(ACTIONS[context][i], at[0], at[1], at[2]));
                }
                break;
            case DPAD:
                psPad(out, android);
                break;
            case DYOM_CAM:
                dyomCam(out, android);
                break;
            case CUTSCENE:
                // the eye (hide even these) and SKIP (Cross, which CCutsceneMgr reads), where Cross sits
                // Phase 7I: not the dock's top row, where it covered the help box's second and third lines (Busted /
                // Wasted): HUD Android's bottom left (its radar is top left), PC HUD's left edge above its radar
                out.add(new Def(EYE, android ? CUTSCENE_EYE_ANDROID[0] : CUTSCENE_EYE_PC[0],
                        android ? CUTSCENE_EYE_ANDROID[1] : CUTSCENE_EYE_PC[1], DOCK_R, false));
                // Phase 7H: SKIP in both styles; GTA Mobile's tap-anywhere skip is gone (a tap to look skipped the
                // cutscene)
                out.add(d(SKIP, 0.850f, 0.764f, 0.066f));
                break;
            case SETTINGS:
                settings(out);
                break;
                // the pad's own D-pad is always there: no second one pops in
            default:
                break;
        }
        return out;
    }

    // v1.0.1: PS_MINIGAME's sizes and room, as fractions of the short side (the radius before the size setting)
    static final float MINI_DPAD_R = 0.062f, MINI_FACE_R = 0.060f, MINI_SHOULDER_R = 0.045f, MINI_GAP = 0.025f;
    /** The diamond's buttons sit this many radii from its centre (diagonal neighbours 2.47 radii apart). */
    static final float MINI_FACE_OFFSET = 1.75f;

    /**
     * v1.0.1: PS_MINIGAME placed. The D-pad's centre is right of the dock column, at the height that keeps it clear of
     * the radar (HUD Android's top left, PC's bottom left) and above BEAT_ZONE; the diamond's right edge a gap from the
     * screen's, centred between the weapon / money band (y 0.30) and BEAT_ZONE; R1 up left of the diamond and L1 up
     * right of the D-pad, so the shoulders touch neither.
     */
    private static List<Slot> psMinigame(float w, float h, float s, boolean android, boolean eightWay) {
        float unit = Math.min(w, h);
        List<Slot> out = new ArrayList<Slot>();
        out.add(new Slot(CAMERA, w * .455f, h * .080f, unit * .034f * s));
        out.add(new Slot(PAUSE, w * .545f, h * .080f, unit * .034f * s));
        float[] dockY = android ? ANDROID_DOCK_Y : DOCK_Y;
        for (int i = 0; i < DOCK.length; i++)
            out.add(new Slot(DOCK[i], w * DOCK_X, h * dockY[i], unit * DOCK_R));
        // Keep the two shoulder discs separate even at the maximum 10% inset on
        // each side. Fixed gaps occupy .084 units, the two clusters incl. L1/R1
        // consume (.046 * 7.36 + .060 * 6.25 + 2 * .045) * s units.
        if (eightWay && unit > 0)
            s = Math.min(s, Math.max(MIN_SCALE, ((.80f-DOCK_X)*w/unit - .092f)/.805f));
        float dr = unit * (eightWay ? .046f : MINI_DPAD_R) * s, dOff = dr * (eightWay ? 2.12f : 1.55f);
        float dx = w * DOCK_X + unit * DOCK_R + unit * MINI_GAP + dOff + dr;
        float dy = h * (android ? .555f : .480f);
        if (eightWay) {
            float[] map = radarRect(android, w, h);
            float extent = dr + dOff + .005f * h;
            dy = Math.max((android ? map[3] : .12f)*h + extent,
                    Math.min(dy, Math.min(BEAT_ZONE.top, android ? 1f : map[1])*h - extent));
            out.add(new Slot(DPAD_UP_LEFT, dx - dOff, dy - dOff, dr));
            out.add(new Slot(DPAD_UP_RIGHT, dx + dOff, dy - dOff, dr));
            out.add(new Slot(DPAD_DOWN_LEFT, dx - dOff, dy + dOff, dr));
            out.add(new Slot(DPAD_DOWN_RIGHT, dx + dOff, dy + dOff, dr));
        }
        out.add(new Slot(DPAD_UP, dx, dy - dOff, dr));
        out.add(new Slot(DPAD_DOWN, dx, dy + dOff, dr));
        out.add(new Slot(DPAD_LEFT, dx - dOff, dy, dr));
        out.add(new Slot(DPAD_RIGHT, dx + dOff, dy, dr));
        float sr = unit * MINI_SHOULDER_R * s;
        out.add(new Slot(L1, dx + 2f * dOff, dy - dOff, sr));
        float fr = unit * MINI_FACE_R * s, fOff = fr * MINI_FACE_OFFSET;
        float fx = w - unit * MINI_GAP - fOff - fr;
        float fy = h * (.30f + BEAT_ZONE.top) * .5f;
        out.add(new Slot(TRIANGLE, fx, fy - fOff, fr));
        out.add(new Slot(CIRCLE, fx + fOff, fy, fr));
        out.add(new Slot(CROSS, fx, fy + fOff, fr));
        out.add(new Slot(SQUARE, fx - fOff, fy, fr));
        out.add(new Slot(R1, fx - 2f * fOff, fy - fOff, sr));
        if (eightWay) avoidRadar(out,w,h,android);
        return out;
    }

    /** v1.0.1: whether a placed slot of PS_MINIGAME would cover BEAT_ZONE on a w x h screen. */
    static boolean coversBeat(Slot slot, float w, float h) {
        return BEAT_ZONE.touches(slot.x, slot.y, slot.r, w, h);
    }

    // ---- placing ----------------------------------------------------------------------------------------------------

    /** The controls of one context, placed on a w x h screen; scale is the player's size setting (clamped). */
    private static void applyCsv(List<Slot> out, String csv, float w, float h) {
        for (String row : csv.split(";")) {
            String[] fields = row.split(",");
            if (fields.length != 4) continue;
            Slot slot = find(out, fields[0]);
            if (slot == null) continue;
            try {
                float x = Float.parseFloat(fields[1]) * w, y = Float.parseFloat(fields[2]) * h;
                float factor = Float.parseFloat(fields[3]);
                if (!Float.isFinite(x) || !Float.isFinite(y) || !Float.isFinite(factor)) continue;
                resize(slot, factor);
                // v1.0.0 (v44): the stick floats under the thumb in the left half, so its slot (where it rests)
                // stays where it is placed: a position an older version saved (even on the right) is ignored
                if (movable(slot.id))
                    move(slot, x, y, w, h);
            } catch (NumberFormatException ignored) { }
        }
    }

    static List<Slot> lowrider(float w, float h, float scale, boolean android, String csv) {
        float s=Math.max(MIN_SCALE,Math.min(MAX_SCALE,scale));
        List<Slot> out=psMinigame(w,h,s,android,true);
        if (csv != null && !csv.isEmpty()) {
            applyCsv(out,csv,w,h);
            for (Slot slot:out)
                if (coversBeat(slot,w,h) || !valid(slot,out,w,h,android))
                    return psMinigame(w,h,s,android,true);
        }
        return out;
    }

    static List<Slot> layout(int context, float w, float h, float scale) {
        return layout(context, w, h, scale, false);
    }

    /** The same, for the HUD style: android is the launcher's HUD Android (the radar top left). */
    static List<Slot> layout(int context, float w, float h, float scale, boolean android) {
        return layout(context, w, h, scale, android, false, false, "");
    }

    static List<Slot> layout(int context, float w, float h, float scale, boolean android,
                             boolean mobile, boolean buttons, String csv) {
        float s = Math.max(MIN_SCALE, Math.min(MAX_SCALE, scale));
        if (context == PS_MINIGAME)
            return psMinigame(w, h, s, android, false);
        float unit = Math.min(w, h);
        List<Slot> out = new ArrayList<Slot>();
        for (Def def : defs(context, android, mobile, buttons)) {
            float k = def.scaled ? s : 1f;
            out.add(new Slot(def.id, w * def.fx + def.ox * unit * k, h * def.fy + def.oy * unit * k,
                    unit * def.fr * k));
        }
        if (!mobile && driving(context) && (csv==null || csv.isEmpty())) {
            // Keep the PS diamond intact, above the gauge. Shoulder buttons
            // stay in a vertical column alongside it on a narrow display.
            float pitch=Math.min(.108f*s,.110f)*unit;
            float cx=w*.848f, cy=.47f*h;
            for (Slot b:out) {
                if (b.id.equals(R1) || b.id.equals(R2) || b.id.equals(R3)) {
                    b.x=.625f*w;
                    b.y=h*(b.id.equals(R2) ? .374f : b.id.equals(R1) ? .520f : .708f);
                } else if (b.id.equals(TRIANGLE) || b.id.equals(CROSS) ||
                        b.id.equals(SQUARE) || b.id.equals(CIRCLE)) {
                    b.x=cx+(b.id.equals(SQUARE)?-pitch:b.id.equals(CIRCLE)?pitch:0);
                    b.y=cy+(b.id.equals(TRIANGLE)?-pitch:b.id.equals(CROSS)?pitch:0);
                    b.r=Math.min(b.r,.053f*unit);
                }
            }
        }
        // the D-pad's four keys around their centre, as far apart as their size needs
        Slot up = find(out, DPAD_UP);
        if (up != null) {
            float offset = up.r * 1.55f;
            for (Slot slot : out) {
                if (slot.id.equals(DPAD_UP)) slot.y -= offset;
                else if (slot.id.equals(DPAD_DOWN)) slot.y += offset;
                else if (slot.id.equals(DPAD_LEFT)) slot.x -= offset;
                else if (slot.id.equals(DPAD_RIGHT)) slot.x += offset;
            }
        }
        // Compact settings navigation sits over the front end, where the radar is absent.
        // Shift its cluster just clear of the reserved PC radar rectangle.
        if (context == SETTINGS && !android)
            for (Slot slot : out) if (!NAV_ENTER.equals(slot.id)) slot.x += .16f * w;
        if (csv != null && !csv.isEmpty() && context <= AIR) {
            applyCsv(out, csv, w, h);
            if (w>0 && h>0 && mobile && context == BIKE && !(";"+csv).contains(";"+CIRCLE+",")) {
                Slot fire = find(out, CIRCLE);
                if (fire != null && !valid(fire, out, w, h, android)) {
                    // A pre-v76 layout may already occupy the new slot. Move only fire.
                    relocate(fire,out,w,h,android,false);
                }
            }
            // v1.0.3: a layout saved with a smaller radar is moved clear of a bigger one before it is checked
            if (context != CUTSCENE && context != SETTINGS)
                avoidRadar(out, w, h, android);
            for (Slot slot : out)
                if (!valid(slot, out, w, h, android))
                    return layout(context, w, h, scale, android, mobile, buttons, "");
        }
        // v1.0.3: Ukuran Peta: whatever a bigger radar would cover moves clear of it (no radar in a cutscene or the
        // menus)
        if (context != CUTSCENE && context != SETTINGS)
            avoidRadar(out, w, h, android);
        if (context <= AIR && w > 0 && h > 0 && (csv == null || csv.isEmpty())) {
            // Narrow displays: radar avoidance can push both steering buttons into
            // one place. Resolve only actual default collisions, never a user's CSV.
            for (int i=out.size()-1; i>=0; --i) {
                Slot b=out.get(i);
                if (STICK.equals(b.id)) continue;
                for (int k=0; k<i; ++k) if (b.overlaps(out.get(k))) {
                    relocate(b,out,w,h,android,b.x<w*.5f);
                    break;
                }
            }
        }
        return out;
    }

    private static void relocate(Slot b,List<Slot> out,float w,float h,boolean android,boolean left) {
        float ox=b.x, oy=b.y, best=Float.MAX_VALUE, bestX=ox, bestY=oy;
        Zone[] reserved=zones(android,w,h);
        for (float x=left ? b.r : w*.51f; x<=(left ? w*.49f : w-b.r); x+=h*.018f)
            for (float y=.32f*h; y<=h-b.r; y+=h*.018f) {
                float cost=(x-ox)*(x-ox)+(y-oy)*(y-oy);
                if (cost>=best) continue;
                boolean free=true;
                for (Zone z:reserved) if (z.touches(x,y,b.r,w,h)) { free=false; break; }
                if (!free) continue;
                b.x=x; b.y=y;
                for (Slot other:out) if (other!=b && b.overlaps(other)) { free=false; break; }
                if (free) { best=cost; bestX=x; bestY=y; }
            }
        b.x=bestX; b.y=bestY;
    }

    private static boolean inDock(String id) {
        for (String d : DOCK)
            if (d.equals(id))
                return true;
        return false;
    }

    private static boolean overlaps(Slot s, float left, float top, float right, float bottom) {
        float cx = Math.max(left, Math.min(s.x, right)), cy = Math.max(top, Math.min(s.y, bottom));
        float dx = s.x - cx, dy = s.y - cy;
        return dx * dx + dy * dy < s.r * s.r;
    }

    /**
     * v1.0.3: the slots the radar's zone (radarRect at the current Ukuran Peta) covers, moved the shortest way out:
     * right of it, or below it (HUD Android, the radar top left) / above it (PC, bottom left). HUD Android's dock
     * moves down as one column, its spacing kept. The stick floats under the thumb and is left alone.
     */
    static void avoidRadar(List<Slot> out, float w, float h, boolean android) {
        if (w <= 0f || h <= 0f)
            return;
        float[] r = radarRect(android, w, h);
        float left = r[0] * w, top = r[1] * h, right = r[2] * w, bottom = r[3] * h;
        float gap = Math.min(w, h) * 0.006f;
        if (android) {
            float shift = 0f;
            for (Slot s : out)
                if (inDock(s.id) && overlaps(s, left, top, right, bottom))
                    shift = Math.max(shift, bottom + s.r + gap - s.y);
            if (shift > 0f)
                for (Slot s : out)
                    if (inDock(s.id))
                        s.y += shift;
        }
        for (Slot s : out) {
            if (STICK.equals(s.id) || (android && inDock(s.id)) || !overlaps(s, left, top, right, bottom))
                continue;
            float dx = right + s.r + gap - s.x;
            float dy = android ? bottom + s.r + gap - s.y : top - s.r - gap - s.y;
            boolean verticalFits = android ? s.y + dy + s.r <= h : s.y + dy - s.r >= 0f;
            if (verticalFits && Math.abs(dy) < Math.abs(dx))
                s.y += dy;
            else
                s.x += dx;
        }
    }

    /**
     * v1.0.0: the slots of a w wide screen moved clear of a display cutout. Each side's cluster moves as a whole, so
     * its own spacing stays: the slots left of the middle (the stick, the dock, the D-pad, L3) right by the left
     * inset, the slots right of it left by the right inset, and the top centre pair (the camera and pause) by half
     * the difference. No inset (both 0) changes nothing. The insets are capped at 10% of the width.
     */
    static void insetSlots(List<Slot> slots, float w, float leftPx, float rightPx) {
        if (w <= 0f)
            return;
        float l = Math.max(0f, Math.min(leftPx, w * 0.10f));
        float r = Math.max(0f, Math.min(rightPx, w * 0.10f));
        if (l == 0f && r == 0f)
            return;
        // Stop both clusters just before they meet on 4:3 with two large safe
        // insets. Translation stays rigid so the relative positions are preserved.
        float gap=l+r;
        for (Slot a:slots) {
            if (a.x>=w*.5f || CAMERA.equals(a.id)) continue;
            for (Slot b:slots) {
                if (b.x<w*.5f || PAUSE.equals(b.id)) continue;
                float dy=b.y-a.y, radius=a.r+b.r;
                if (Math.abs(dy)>=radius || b.x-a.x>=gap+radius) continue;
                gap=Math.min(gap,Math.max(0f,b.x-a.x-(float)Math.sqrt(radius*radius-dy*dy)-.5f));
            }
        }
        float ratio=gap/(l+r);
        l*=ratio;
        r*=ratio;
        for (Slot slot : slots) {
            if (slot.id.equals(CAMERA) || slot.id.equals(PAUSE))
                slot.x += (l - r) * 0.5f;
            else if (slot.x < w * 0.5f)
                slot.x += l;
            else
                slot.x -= r;
        }
    }

    /** v1.0.0 (v44): whether the HUD editor may move a slot (the stick's isn't: only its size). */
    static boolean movable(String id) {
        return !STICK.equals(id);
    }

    static void resize(Slot slot, float factor) {
        float base = slot.r / slot.factor;
        slot.factor = Math.max(.75f, Math.min(1.5f, factor));
        slot.r = base * slot.factor;
    }

    static void move(Slot slot, float x, float y, float w, float h) {
        slot.x = Math.max(slot.r, Math.min(w - slot.r, x));
        slot.y = Math.max(slot.r, Math.min(h - slot.r, y));
    }

    static boolean valid(Slot slot, List<Slot> slots, float w, float h, boolean android) {
        if (slot.x < slot.r || slot.y < slot.r || slot.x > w - slot.r || slot.y > h - slot.r ||
                zoneHit(slot.x, slot.y, slot.r, w, h, android) != null) return false;
        for (Slot other : slots) if (other != slot && slot.overlaps(other)) return false;
        return true;
    }

    static String csv(List<Slot> slots, float w, float h) {
        StringBuilder data = new StringBuilder();
        for (Slot slot : slots)
            data.append(slot.id).append(',').append(slot.x/w).append(',').append(slot.y/h)
                    .append(',').append(slot.factor).append(';');
        return data.toString();
    }

    static float surface(float value, int overlayOrigin, int surfaceOrigin, int size) {
        return (value + overlayOrigin - surfaceOrigin) / Math.max(1, size);
    }

    /**
     * Phase 7E: whether a dock control is shown: CLEO needs the mod toolbar's host, the keyboard needs the toolbar and
     * the launcher's "Tombol Keyboard / DYOM" switch. Every other control is always shown.
     */
    static boolean dockShown(String id, boolean toolbarHost, boolean toolbar, boolean keyboardButton) {
        if (id.equals(CLEO))
            return toolbarHost;
        if (id.equals(KEYBOARD))
            return toolbar && keyboardButton;
        return true;
    }

    static Slot find(List<Slot> slots, String id) {
        for (Slot slot : slots) {
            if (slot.id.equals(id))
                return slot;
        }
        return null;
    }

    /** The safe zone a control at this place would cover, or null. */
    static Zone zoneHit(float x, float y, float r, float w, float h) {
        return zoneHit(x, y, r, w, h, false);
    }

    static Zone zoneHit(float x, float y, float r, float w, float h, boolean android) {
        for (Zone zone : zones(android, w, h)) {
            if (zone.touches(x, y, r, w, h))
                return zone;
        }
        return null;
    }

    private HudLayoutManager() {
    }
}
