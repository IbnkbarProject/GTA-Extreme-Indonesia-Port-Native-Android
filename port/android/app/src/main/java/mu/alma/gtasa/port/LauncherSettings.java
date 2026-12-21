package mu.alma.gtasa.port;

/** Keys and defaults shared by the launcher and the game activity. */
final class LauncherSettings {
    static final String ASPECT = "game_aspect";
    static final String[] RATIOS = {"Layar penuh","4:3","5:4","16:9","16:10","21:9"};
    static final String[] ASPECTS = {"full","4:3","5:4","16:9","16:10","21:9"};

    static int[] frame(String ratio, int w, int h) {
        for (int i=1; i<ASPECTS.length; ++i) {
            if (!ASPECTS[i].equals(ratio)) continue;
            String[] parts = ratio.split(":");
            int x = Integer.parseInt(parts[0]), y = Integer.parseInt(parts[1]);
            if ((long)w*y > (long)h*x) w = Math.round(h*(float)x/y);
            else h = Math.round(w*(float)y/x);
            break;
        }
        return new int[]{w,h};
    }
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
    static final String KEY_WORLD_WIDTH = "world_width";
    static final String KEY_CAR_FILL = "car_fill";
    // v1.0.0: Auto Aim (the touch camera locks onto a target, as a pad's aim does), on unless turned off
    static final String KEY_AUTO_AIM = "auto_aim";
    // v1.0.4 (v54): Toggle Scope Sniper (SniperScopeToggle): a tap on the aim button keeps the sniper's scope up; off
    // unless turned on
    static final String KEY_TOGGLE_SNIPER_SCOPE = "toggle_sniper_scope";
    // v1.0.0: the keyboard panel's layout. v1.1.0 (55): KB_QWERTY ("qwerty", the default) or KB_EXT ("ext", NUM/FN);
    // v1.0.0-v1.0.4's RINGKAS ("compact") reads as QWERTY and is written back so once (KeyboardModes)
    static final String KEY_KB_MODE = "kb_mode";
    // v1.1.0 (55) P08: the Save Manager's automatic backups (SaveManager.AUTO_*) and how many of each it keeps
    static final String KEY_SAVE_AUTO = "save_auto";
    static final String KEY_SAVE_KEEP = "save_keep";
    // v1.1.0 (55) P09: the Performance Monitor (PerfMonitor: mode 0..3, corner 0..3, size 0..2, opacity 0..2, ms)
    static final String KEY_PERF_MODE = "perf_mode";
    // v1.1.0 (55) P10: the EXPERIMENTAL Lua ImGui subset (moon_ui.lua), off unless set: launcher.conf lua_imgui
    static final String KEY_LUA_IMGUI = "lua_imgui";
    // v1.1.0 (55) P11: the EXPERIMENTAL proof-of-concept native plugin (libgtaind_poc.so), off: launcher.conf asi_poc
    static final String KEY_ASI_POC = "asi_poc";
    static final String KEY_BULLET_TIME = "asi_bullet_time";
    static final String KEY_VHUD = "asi_vhud_";
    static final String KEY_PC_ROOT = "asi_pc_root_";
    static final String KEY_SHOULDER = "asi_shoulder_";
    static final String KEY_PE_PROFILE = "asi_profile_";
    // EOL (65) P01-P03: Optional offline AI Native ASI Porter (default: none, wifi-only on, auto-analyze off)
    static final String KEY_AI_MODE = "asi_ai_mode";
    static final String KEY_AI_ACTIVE_MODEL = "asi_ai_active_model";
    static final String KEY_AI_WIFI_ONLY = "asi_ai_wifi_only";
    static final String KEY_AI_MOBILE_DATA_OK = "asi_ai_mobile_data_ok";
    static final String KEY_AI_AUTO_ANALYZE = "asi_ai_auto_analyze";
    static final String KEY_NO_ASI_PROFILES_ONCE = "asi_no_profiles_once";
    // v1.1.0 (56) P04: the opt-in input trace ([input] lines in port.log, text keys unnamed), off: launcher.conf input_trace
    static final String KEY_INPUT_TRACE = "input_trace";
    // v1.1.0 (56) P05: the opt-in [aerial] streaming trace (a helicopter over the city), off: launcher.conf aerial_trace
    static final String KEY_AERIAL_TRACE = "aerial_trace";
    static final String KEY_PERF_CORNER = "perf_corner";
    static final String KEY_PERF_SIZE = "perf_size";
    static final String KEY_PERF_OPACITY = "perf_opacity";
    static final String KEY_PERF_INTERVAL = "perf_interval_ms";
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
    // v1.1.0 (55) P02: AUTO picks one of the three for this phone before a launch (KEY_GFX_PRESET keeps the one it
    // picked, so the game's perf_tuning.cpp sees a preset it knows); KEY_GFX_AUTO says AUTO is the choice. A fresh
    // install starts on AUTO; a saved choice is never replaced by it
    static final String GFX_AUTO = "auto";
    static final String KEY_GFX_AUTO = "gfx_auto";
    // v1.1.0 (55) P02: EXPERIMENTAL adaptive quality (adaptive_quality.h), off for every preset, AUTO included
    static final String KEY_ADAPTIVE = "adaptive_quality";

    /** AUTO's pick and the reason shown under the chips. */
    static final class AutoPick {
        final String preset, reason;

        AutoPick(String preset, String reason) {
            this.preset = preset;
            this.reason = reason;
        }
    }

    static final int GPU_UNKNOWN = 0, GPU_WEAK = 1, GPU_MID = 2, GPU_STRONG = 3;

    /**
     * The GPU's class from its GL renderer string (port.log's "renderer OpenGL: ..., Qualcomm, Adreno (TM) 640").
     * Adreno 610 (KENTANG's 40-60 fps target) and Mali-G52 (the beta's 5 fps 1080p phone) are weak.
     */
    static int gpuClass(String renderer) {
        if (renderer == null)
            return GPU_UNKNOWN;
        String r = renderer.toLowerCase(java.util.Locale.US);
        int adreno = r.indexOf("adreno");
        if (adreno >= 0) {
            int n = firstNumber(r, adreno);
            if (n < 0)
                return GPU_UNKNOWN;
            if (n < 530 || (n >= 600 && n < 615) || (n >= 700 && n < 710))
                return GPU_WEAK;
            if (n < 650 || (n >= 700 && n < 725))
                return GPU_MID;
            return GPU_STRONG;
        }
        int mali = r.indexOf("mali-");
        if (mali >= 0) {
            String m = r.substring(mali + 5);
            if (m.startsWith("4") || m.startsWith("t") || m.startsWith("g31") || m.startsWith("g51")
                    || m.startsWith("g52"))
                return GPU_WEAK;
            if (m.startsWith("g77") || m.startsWith("g78") || m.startsWith("g710") || m.startsWith("g715")
                    || m.startsWith("g720") || m.startsWith("g9"))
                return GPU_STRONG;
            return GPU_MID;
        }
        if (r.contains("immortalis"))
            return GPU_STRONG;
        if (r.contains("powervr"))
            return GPU_WEAK;
        if (r.contains("xclipse"))
            return GPU_MID;
        return GPU_UNKNOWN;
    }

    private static int firstNumber(String s, int from) {
        int i = from;
        while (i < s.length() && !Character.isDigit(s.charAt(i)))
            i++;
        int n = 0, digits = 0;
        while (i < s.length() && Character.isDigit(s.charAt(i)) && digits < 6) {
            n = n * 10 + (s.charAt(i++) - '0');
            digits++;
        }
        return digits == 0 ? -1 : n;
    }

    /** The renderer of the last session in a port.log tail ("renderer OpenGL: <this>; Vulkan ..."), or null. */
    static String lastRenderer(String logTail) {
        if (logTail == null)
            return null;
        String key = "renderer OpenGL: ";
        int at = logTail.lastIndexOf(key);
        if (at < 0)
            return null;
        int start = at + key.length();
        int end = start;
        while (end < logTail.length() && logTail.charAt(end) != ';' && logTail.charAt(end) != '\n'
                && end - start < 200)
            end++;
        String r = logTail.substring(start, end).trim();
        return r.isEmpty() ? null : r;
    }

    private static final long GIB = 1024L * 1024 * 1024;

    /**
     * AUTO: RAM, Android Go, the screen's pixels and the GPU together, never RAM alone. Without a known GPU it never
     * picks TINGGI. Thresholds in MemTotal terms: a "3 GB" phone reports under 3.3 GiB, a "6 GB" one over 5.4 GiB.
     */
    static AutoPick autoPreset(long totalRamBytes, boolean lowRam, int screenW, int screenH, String renderer) {
        int gpu = gpuClass(renderer);
        long pixels = (long) Math.max(screenW, 0) * Math.max(screenH, 0);
        String ram = totalRamBytes > 0 ? String.format(java.util.Locale.US, "%.1f GB RAM", totalRamBytes / (double) GIB)
                : "RAM unknown";
        String gpuName = gpu == GPU_UNKNOWN ? "GPU not known yet (play once)" : renderer;
        if (lowRam)
            return new AutoPick(GFX_POTATO, "Android Go: KENTANG");
        if (totalRamBytes > 0 && totalRamBytes < (long) (3.3 * GIB))
            return new AutoPick(GFX_POTATO, ram + ": KENTANG");
        if (gpu == GPU_WEAK)
            return new AutoPick(GFX_POTATO, gpuName + ": KENTANG");
        if (gpu == GPU_UNKNOWN && totalRamBytes > 0 && totalRamBytes <= (long) (4.2 * GIB))
            return new AutoPick(GFX_POTATO, ram + ", " + gpuName + ": KENTANG");
        if (gpu == GPU_STRONG && totalRamBytes >= (long) (5.4 * GIB) && pixels > 0 && pixels <= 2_800_000L)
            return new AutoPick(GFX_HIGH, gpuName + ", " + ram + ": TINGGI");
        return new AutoPick(GFX_BALANCED, gpuName + ", " + ram
                + (gpu == GPU_STRONG && pixels > 2_800_000L ? ", a large screen" : "") + ": SEIMBANG");
    }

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
