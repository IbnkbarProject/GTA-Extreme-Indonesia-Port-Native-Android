package mu.alma.gtasa.port;

/** Keys and defaults shared by the launcher and the game activity. */
final class LauncherSettings {
    static final String PREFS = "launcher";

    static final String KEY_DIR = "game_dir";
    static final String KEY_RESOLUTION = "resolution";
    static final String KEY_FULLSCREEN = "fullscreen";
    static final String KEY_RENDERER = "renderer";
    static final String KEY_CONTROLS = "show_controls";
    static final String KEY_MOD_TOOLBAR = "mod_toolbar";
    static final String KEY_FPS = "fps_counter";
    static final String KEY_AUDIO = "audio";
    static final String KEY_CONTROL_SCALE = "control_scale";
    static final String KEY_CONTROL_OPACITY = "control_opacity";
    static final String KEY_LOOK_SENSITIVITY = "look_sensitivity";
    static final String KEY_LOOK_INVERT_X = "look_invert_x";
    static final String KEY_LOOK_INVERT_Y = "look_invert_y";
    static final String KEY_SHADOWS = "shadows";
    /** A physical gamepad hides the touch controls until a tap (GamepadMonitor); on unless turned off. */
    static final String KEY_GAMEPAD_AUTOHIDE = "gamepad_autohide";
    // Phase 7E: the dock's keyboard (DYOM) button; off hides it alone (the eye, CLEO and cheats stay)
    static final String KEY_KEYBOARD_BUTTON = "keyboard_button";
    static final String KEY_COOP_MODE = "coop_mode";
    static final String KEY_COOP_NAME = "coop_name";
    static final String KEY_COOP_ADDR = "coop_addr";
    static final String KEY_COOP_PORT = "coop_port";
    static final String KEY_COOP_ROOM = "coop_room";
    // the GTA Extreme Indonesia v7.1 mods built into the engine (all on unless turned off)
    static final String KEY_IMFX = "imfx";
    static final String KEY_RADAR_RECT = "radarrect";
    static final String KEY_DRIVER_VIEW = "driverview";
    static final String KEY_WIDESCREEN = "widescreen";
    // v1.0.0: Auto Aim (the touch camera locks onto a target, as a pad's aim does), on unless turned off
    static final String KEY_AUTO_AIM = "auto_aim";
    // v1.0.0: the keyboard panel's layout, ModToolbar.KB_COMPACT ("compact", RINGKAS) or KB_QWERTY ("qwerty")
    // v1.0.3: ModToolbar.KB_COMPACT (RINGKAS), KB_QWERTY or KB_EXT (NUM/FN)
    static final String KEY_KB_MODE = "kb_mode";
    // v1.0.0: where the CHEAT and CLEO menus and the keyboard panel were dragged (PanelPlacement.save())
    static final String KEY_PLACE_CHEAT = "place_cheat_menu";
    static final String KEY_PLACE_CLEO = "place_cleo_menu";
    static final String KEY_PLACE_KEYBOARD = "place_keyboard";
    /** v1.0.0: when port.log was last sent to the developer (LogReporter's cooldown), uptime-free wall clock ms. */
    static final String KEY_REPORT_LAST = "report_last_ms";
    // the failed-mission "Retry the mission?" popup (mission_tools.cpp), off unless the player turns it on
    static final String KEY_MISSION_RETRY = "mission_retry";
    // a StreamingMemory the player picked in the launcher's spinner: an old budget (192) they chose is kept
    static final String KEY_STREAMING_USER = "streaming_user_mb";
    /** The StreamingMemory the launcher itself wrote last (a seed or a raise), so it can follow the device later. */
    static final String KEY_STREAMING_LAUNCHER = "streaming_launcher_mb";

    static final String DEFAULT_DIR = "/storage/emulated/0/gtaind";
    static final String DEFAULT_SHADOWS = "low";
    static final String DEFAULT_COOP_MODE = "off";
    static final String DEFAULT_COOP_NAME = "Player";
    static final int DEFAULT_COOP_PORT = 7777;
    static final String RENDERER = "gles2";

    // ---- GRAPHICS: the performance preset and its knobs (main.c passes them to perf_tuning.cpp) -------------------
    static final String KEY_GFX_PRESET = "gfx_preset";
    static final String KEY_DRAW_DIST = "draw_dist";        // percent: 55, 80, 100
    static final String KEY_TEX_CAP = "tex_cap";            // 0 (full), 512 or 256
    static final String KEY_POSTFX = "postfx";
    static final String KEY_PLANTS = "plants";
    static final String KEY_REFLECTIONS = "reflections";
    static final String KEY_TRAFFIC = "traffic";            // "low" or "normal"
    // Adreno A/B switches (GTASA_PORT_ATC, GTASA_PORT_FADE_RESYNC): on unless turned off
    static final String KEY_ATC = "atc";
    static final String KEY_FADE_RESYNC = "fade_resync";
    // Phase 7E: the HUD's layout, "pc" (the radar bottom left, as PC) or "android" (the radar top left, as the mobile
    // edition, with the touch controls laid out around it)
    static final String KEY_HUD_STYLE = "hud_style";
    static final String HUD_PC = "pc", HUD_ANDROID = "android";

    static final String GFX_POTATO = "potato", GFX_BALANCED = "balanced", GFX_HIGH = "high", GFX_CUSTOM = "custom";

    /** One preset's knobs; the resolution is a percent of the screen. */
    static final class Graphics {
        final int resolutionPercent, drawDist, texCap;
        final String shadows, traffic;
        final boolean postFx, plants, reflections, imfx;

        Graphics(int resolutionPercent, String shadows, int drawDist, int texCap, boolean postFx, boolean plants,
                 boolean reflections, String traffic, boolean imfx) {
            this.resolutionPercent = resolutionPercent;
            this.shadows = shadows;
            this.drawDist = drawDist;
            this.texCap = texCap;
            this.postFx = postFx;
            this.plants = plants;
            this.reflections = reflections;
            this.traffic = traffic;
            this.imfx = imfx;
        }

        @Override
        public boolean equals(Object o) {
            if (!(o instanceof Graphics))
                return false;
            Graphics g = (Graphics) o;
            return resolutionPercent == g.resolutionPercent && drawDist == g.drawDist && texCap == g.texCap
                    && shadows.equals(g.shadows) && traffic.equals(g.traffic) && postFx == g.postFx
                    && plants == g.plants && reflections == g.reflections && imfx == g.imfx;
        }

        @Override
        public int hashCode() {
            return resolutionPercent * 31 + drawDist * 7 + texCap + shadows.hashCode() + traffic.hashCode();
        }
    }

    /** The resolution chips' shares of the screen. */
    static final int[] RESOLUTION_SCALES = {40, 50, 60, 75, 85, 100};

    /**
     * Phase 7E: the tallest frame a preset renders, in lines. A share of the screen made 1080p phones render 2.25x a
     * 720p phone's pixels on the same GPU class (the beta's 5 fps Mali-G52 was a 2400x1080 one): KENTANG keeps to
     * 480 lines, SEIMBANG to 648, TINGGI is the full screen. 0: no cap.
     */
    static int presetMaxHeight(String name) {
        if (GFX_POTATO.equals(name))
            return 480;
        if (GFX_HIGH.equals(name))
            return 0;
        return 648;
    }

    /** The largest scale chip whose height on a screen screenHeight tall keeps to the preset's cap. */
    static int presetPercent(String name, int screenHeight) {
        int cap = presetMaxHeight(name);
        if (cap <= 0 || screenHeight <= 0)
            return 100;
        int best = RESOLUTION_SCALES[0];
        for (int p : RESOLUTION_SCALES) {
            if ((long) screenHeight * p / 100 <= cap && p > best)
                best = p;
        }
        return best;
    }

    /** 7D's shares, which a saved KENTANG or SEIMBANG still has until the preset is seen again. */
    static int legacyPercent(String name) {
        return GFX_POTATO.equals(name) ? 50 : GFX_HIGH.equals(name) ? 100 : 75;
    }

    /** KENTANG (FPS): an Adreno 610 at 40-60 fps; SEIMBANG: the middle; TINGGI: everything, the PC look. */
    static Graphics preset(String name, int screenHeight) {
        int percent = presetPercent(name, screenHeight);
        switch (name == null ? "" : name) {
            case GFX_POTATO:
                return new Graphics(percent, "off", NATIVE_DRAW_DIST, 512, false, false, false, "low", false);
            case GFX_HIGH:
                return new Graphics(100, "high", NATIVE_DRAW_DIST, 0, true, true, true, "normal", true);
            default:
                return new Graphics(percent, "low", NATIVE_DRAW_DIST, 0, false, true, true, "normal", true);
        }
    }

    /** The preset these knobs are on a screen screenHeight tall, or GFX_CUSTOM. */
    static String presetOf(Graphics g, int screenHeight) {
        for (String name : new String[]{GFX_POTATO, GFX_BALANCED, GFX_HIGH}) {
            if (preset(name, screenHeight).equals(g))
                return name;
        }
        return GFX_CUSTOM;
    }

    static final int[] TEX_CAPS = {256, 512, 0};

    /** A saved texture cap as one of the chips' (an unknown one is FULL). */
    static int texCapValue(int saved) {
        for (int c : TEX_CAPS) {
            if (c == saved)
                return c;
        }
        return 0;
    }

    static final int[] DRAW_DISTANCES = {55, 80, 100, 125};
    /** Phase 7H: every preset's draw distance (perf_tuning.h's NATIVE_DRAW_DIST_PERCENT), the launcher's only one. */
    static final int NATIVE_DRAW_DIST = 55;
    static final String DRAW_DIST_NOTE = "Draw Distance: Native Optimal (55%)";
    static final String STYLE = "control_style", STEER = "steer_mode", MIGRATED = "distance_v36";
    static final String MOBILE = "gta_mobile", CLASSIC = "classic_ps", ANALOG = "analog", BUTTONS = "buttons";

    static int migrateDistance(String preset, int value, boolean migrated) {
        return !migrated && GFX_BALANCED.equals(preset) && value == 80 ? 100 : value;
    }

    private LauncherSettings() {
    }
}
