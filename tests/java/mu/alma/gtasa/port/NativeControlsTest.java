// PRODUCTION: NativeControls.java HudLayoutManager.java RadarScale.java InputContract.java
package mu.alma.gtasa.port;

import java.io.IOException;
import java.lang.reflect.Field;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * v1.1.0 (56) P07: GTA Mobile's contextual buttons (NativeControls).
 * REG-250: Java's rule (allowed / neededCaps) is native_actions.h's, read from the header.
 * REG-251: the 30 icons are in assets/touch, byte-identical to launcher_art/touch_icons_v3, 256 x 256 PNGs, loaded by
 *          TouchIconAtlas; every slot has its icon (look behind on foot: behind.png).
 * REG-252: placement: in the right half, clear of every other control, the HUD zones, the notch, each other; pairs side
 *          by side; nothing dropped in a real moment, on 11 screens x 3 sizes x 2 HUD styles x 2 insets x 4 radar sizes.
 * REG-253: TouchControlsView sends the action while held (press / release, brief tap held, a later press kept), the
 *          binding includes the action (a rebuild lets go of a changed one), the sprite is the slot's icon.
 */
public final class NativeControlsTest {

    private static String javaSrc() {
        return System.getProperty("gtaind.javasrc", "port/android/app/src/main/java");
    }

    private static String read(String path) {
        try {
            return new String(Files.readAllBytes(Paths.get(path)), StandardCharsets.UTF_8).replace("\r", "");
        } catch (IOException e) {
            return "";
        }
    }

    private static String between(String text, String from, String to) {
        int a = text.indexOf(from);
        if (a < 0)
            return "";
        int b = text.indexOf(to, a + from.length());
        return b < 0 ? "" : text.substring(a, b);
    }

    private static int constant(String name) {
        try {
            Field f = InputContract.class.getDeclaredField(name);
            f.setAccessible(true);
            return f.getInt(null);
        } catch (ReflectiveOperationException e) {
            throw new IllegalStateException("InputContract has no " + name);
        }
    }

    private static InputContract.Snapshot snap(int legacy, int caps, int category) {
        return new InputContract.Snapshot(1, legacy, caps, category, 0);
    }

    // ---- REG-250 -------------------------------------------------------------------------------------------------

    /** native_actions.h NeededCaps: action name -> its caps (-1 when the header's answer is not read). */
    private static Map<String, Integer> nativeNeeded(String header) {
        Map<String, Integer> out = new LinkedHashMap<String, Integer>();
        String body = between(header, "inline unsigned NeededCaps(int action)", "inline bool Allowed(");
        List<String> pending = new ArrayList<String>();
        for (String raw : body.split("\n")) {
            String line = raw.replaceAll("//.*", "").trim();
            if (line.startsWith("case ACT_") && line.endsWith(":")) {
                pending.add(line.substring(5, line.length() - 1));
            } else if (line.startsWith("return ") && !pending.isEmpty()) {
                String expr = line.substring(7, line.length() - 1).trim();
                int value = 0;
                if (!expr.equals("0"))
                    for (String part : expr.split("\\|"))
                        value |= constant(part.trim());
                for (String a : pending)
                    out.put(a, value);
                pending.clear();
            }
        }
        return out;
    }

    private static void ruleIsNatives() {
        Check.begin("Java's rule is native_actions.h's", "REG-250");
        String header = read("port/linux/platform/native_actions.h");
        Check.that(!header.isEmpty(), "native_actions.h read");
        Map<String, Integer> needed = nativeNeeded(header);
        Check.eq(needed.size(), InputContract.ACT_COUNT, "every action's needs read from the header");
        for (Map.Entry<String, Integer> e : needed.entrySet())
            Check.eq(NativeControls.neededCaps(constant(e.getKey())), e.getValue(), "neededCaps(" + e.getKey() + ")");
        Check.eq(NativeControls.neededCaps(InputContract.ACT_COUNT), -1, "past the last action");
        // Allowed's extra rules, each as the header states it
        String allowed = between(header, "inline bool Allowed(", "\n}\n");
        Check.that(allowed.contains("(s.legacy & (kLegacyNotPlaying | kLegacyCutscene)) != 0"), "header: not playing");
        Check.that(allowed.contains("action != ACT_CONV_YES && action != ACT_CONV_NO"), "header: disabled but talk");
        Check.that(allowed.contains("return (s.legacy & kLegacyConversation) != 0;"), "header: the talk bit");
        Check.that(allowed.contains("s.category == CAT_MOTORBIKE || s.category == CAT_BICYCLE"), "header: two wheels");
        String state = read("port/linux/platform/native_state.h");
        Check.that(state.contains("const unsigned kLegacyConversation = 1u << 3;"), "bit 3: conversation");
        Check.that(state.contains("const unsigned kLegacyCutscene = 1u << 5;"), "bit 5: cutscene");
        Check.that(state.contains("const unsigned kLegacyNotPlaying = 1u << 6;"), "bit 6: not playing");

        int foot = InputContract.CAP_ON_FOOT;
        Check.that(NativeControls.allowed(InputContract.ACT_FOOT_BEHIND, snap(0, foot, 0)), "on foot: behind");
        Check.that(!NativeControls.allowed(InputContract.ACT_FOOT_BEHIND, snap(NativeControls.LEGACY_CUTSCENE, foot, 0)),
                "a cutscene: nothing");
        Check.that(!NativeControls.allowed(InputContract.ACT_FOOT_BEHIND, snap(NativeControls.LEGACY_NOT_PLAYING, foot, 0)),
                "not playing: nothing");
        Check.that(!NativeControls.allowed(InputContract.ACT_FOOT_BEHIND,
                snap(0, foot | InputContract.CAP_CONTROLS_DISABLED, 0)), "controls off: nothing");
        Check.that(NativeControls.allowed(InputContract.ACT_CONV_YES,
                snap(NativeControls.LEGACY_CONVERSATION, foot | InputContract.CAP_CONTROLS_DISABLED, 0)),
                "controls off: the conversation answers stay");
        Check.that(!NativeControls.allowed(InputContract.ACT_CONV_NO, snap(0, foot, 0)), "no conversation: no answer");
        Check.that(!NativeControls.allowed(InputContract.ACT_KICK,
                snap(0, foot | InputContract.CAP_MELEE, 0)), "kick: melee alone is not enough");
        Check.that(NativeControls.allowed(InputContract.ACT_KICK,
                snap(0, foot | InputContract.CAP_MELEE | InputContract.CAP_LOCK_ON, 0)), "kick: melee and lock-on");
        int drive = InputContract.CAP_DRIVER;
        Check.that(NativeControls.allowed(InputContract.ACT_WHEELIE_UP, snap(0, drive, InputContract.CAT_MOTORBIKE)),
                "wheelie: a motorbike");
        Check.that(NativeControls.allowed(InputContract.ACT_LEAN_DOWN, snap(0, drive, InputContract.CAT_BICYCLE)),
                "lean: a bicycle");
        Check.that(!NativeControls.allowed(InputContract.ACT_WHEELIE_UP, snap(0, drive, InputContract.CAT_CAR)),
                "wheelie: not a car");
        Check.that(!NativeControls.allowed(InputContract.ACT_WHEELIE_UP,
                snap(0, InputContract.CAP_PASSENGER, InputContract.CAT_MOTORBIKE)), "wheelie: not a passenger");
        Check.that(!NativeControls.allowed(-1, snap(0, -1, 0)) && !NativeControls.allowed(InputContract.ACT_COUNT,
                snap(0, -1, 0)), "out of range");
        Check.that(!NativeControls.allowed(0, null), "no snapshot");

        // shown: GTA Mobile only, the four play contexts, not hidden
        InputContract.Snapshot jet = snap(0, foot | InputContract.CAP_JETPACK, 0);
        int jetMask = (1 << InputContract.ACT_JETPACK_DROP) | (1 << InputContract.ACT_JETPACK_UP)
                | (1 << InputContract.ACT_JETPACK_DOWN) | (1 << InputContract.ACT_FOOT_BEHIND);
        Check.eq(NativeControls.shown(jet, true, HudLayoutManager.FOOT, false), jetMask, "jetpack on foot");
        Check.eq(NativeControls.shown(jet, false, HudLayoutManager.FOOT, false), 0, "Classic PS Pad: none");
        Check.eq(NativeControls.shown(jet, true, HudLayoutManager.FOOT, true), 0, "hidden: none");
        for (int ctx : new int[]{HudLayoutManager.CUTSCENE, HudLayoutManager.DPAD, HudLayoutManager.SETTINGS,
                HudLayoutManager.DYOM_CAM, HudLayoutManager.PS_MINIGAME})
            Check.eq(NativeControls.shown(jet, true, ctx, false), 0, "context " + ctx + ": none");
        for (int ctx : new int[]{HudLayoutManager.VEHICLE, HudLayoutManager.BIKE, HudLayoutManager.AIR})
            Check.that(NativeControls.shown(snap(0, drive | InputContract.CAP_NOS, InputContract.CAT_CAR), true, ctx,
                    false) == 1 << InputContract.ACT_NITRO, "context " + ctx + ": nitro");
        // slots and icons
        Check.eq(NativeControls.SLOTS.length, InputContract.ACT_COUNT, "a slot per action");
        for (int a = 0; a < InputContract.ACT_COUNT; a++) {
            Check.eq(NativeControls.actionOf(NativeControls.SLOTS[a]), a, "slot round trip " + a);
            Check.that(NativeControls.partner(a) == -1 || NativeControls.partner(NativeControls.partner(a)) == a,
                    "pair is mutual " + a);
        }
        Check.eq(NativeControls.actionOf("cross"), -1, "a pad slot is not contextual");
        Check.eq(NativeControls.actionOf(null), -1, "null");
        Check.eq(NativeControls.icon(InputContract.ACT_FOOT_BEHIND), "behind", "look behind on foot: behind.png");
        Check.eq(NativeControls.iconOfSlot("jetpack_up"), "jetpack_up", "icon = slot");
        Check.eq(NativeControls.iconOfSlot("cross"), null, "no icon for a pad slot");
        Check.eq(NativeControls.ORDER.length, InputContract.ACT_COUNT, "every action in the placing order");
        int seen = 0;
        for (int a : NativeControls.ORDER)
            seen |= 1 << a;
        Check.eq(seen, (1 << InputContract.ACT_COUNT) - 1, "each once");
    }

    // ---- REG-251 -------------------------------------------------------------------------------------------------

    private static String sha(Path p) {
        try {
            MessageDigest md = MessageDigest.getInstance("SHA-256");
            byte[] d = md.digest(Files.readAllBytes(p));
            StringBuilder sb = new StringBuilder();
            for (byte b : d)
                sb.append(String.format("%02x", b));
            return sb.toString();
        } catch (Exception e) {
            return "";
        }
    }

    private static void icons() {
        Check.begin("the 30 icons", "REG-251");
        Path assets = Paths.get("port/android/app/src/main/assets/touch");
        Path art = Paths.get("..", "launcher_art", "touch_icons_v3");  // read-only, beside the repository
        boolean haveArt = Files.isDirectory(art);
        if (!haveArt)
            System.out.println("SKIP the art folder comparison: " + art.toAbsolutePath() + " not here");
        String atlas = read(javaSrc() + "/mu/alma/gtasa/port/TouchIconAtlas.java");
        String names = between(atlas, "static final String[] NAMES = {", "};");
        Check.eq(NativeControls.NEW_ICONS.length, 30, "30 contextual icons");
        for (String icon : NativeControls.NEW_ICONS) {
            Path p = assets.resolve(icon + ".png");
            byte[] b;
            try {
                b = Files.readAllBytes(p);
            } catch (IOException e) {
                b = new byte[0];
            }
            Check.that(b.length > 24 && (b[0] & 0xFF) == 0x89 && b[1] == 'P' && b[2] == 'N' && b[3] == 'G',
                    icon + ".png is a PNG in assets/touch");
            if (b.length > 24) {
                int w = ((b[16] & 0xFF) << 24) | ((b[17] & 0xFF) << 16) | ((b[18] & 0xFF) << 8) | (b[19] & 0xFF);
                int h = ((b[20] & 0xFF) << 24) | ((b[21] & 0xFF) << 16) | ((b[22] & 0xFF) << 8) | (b[23] & 0xFF);
                Check.that(w == 256 && h == 256, icon + ": 256 x 256");
                Check.eq(b[25] & 0xFF, 6, icon + ": RGBA (colour type 6)");
            }
            Path v4 = art.resolveSibling("touch_icons_v4").resolve(icon + ".png");
            if (haveArt)
                Check.eq(sha(p), sha(Files.exists(v4) ? v4 : art.resolve(icon + ".png")), icon + ": byte-identical to the art");
            Check.that(names.contains("\"" + icon + "\""), icon + " in TouchIconAtlas.NAMES");
            Check.that(NativeControls.actionOf(icon) >= 0, icon + " is a slot's icon");
        }
        Check.that(Files.isRegularFile(assets.resolve("behind.png")), "behind.png there (look behind on foot)");
        for (int a = 0; a < InputContract.ACT_COUNT; a++)
            Check.that(names.contains("\"" + NativeControls.icon(a) + "\""), "atlas loads " + NativeControls.icon(a));
    }

    // ---- REG-252 -------------------------------------------------------------------------------------------------

    private static final int[][] SCREENS = {
            {1280, 720}, {1366, 768}, {1600, 720}, {1920, 1080}, {2160, 1080}, {2340, 1080}, {2400, 1080},
            {2560, 1080}, {2560, 1440}, {2048, 1536}, {1920, 1200}
    };

    /** {legacy, caps, category, context} of a real moment. */
    private static final int[][] MOMENTS;

    static {
        int foot = InputContract.CAP_ON_FOOT, drive = InputContract.CAP_DRIVER;
        MOMENTS = new int[][]{
                {0, foot | InputContract.CAP_MELEE, 0, HudLayoutManager.FOOT},
                {0, foot | InputContract.CAP_MELEE | InputContract.CAP_LOCK_ON | InputContract.CAP_GANG_COMMAND, 0,
                        HudLayoutManager.FOOT},
                {NativeControls.LEGACY_CONVERSATION, foot, 0, HudLayoutManager.FOOT},
                {0, foot | InputContract.CAP_JETPACK | InputContract.CAP_JETPACK_CAN_DROP, 0, HudLayoutManager.FOOT},
                {0, foot | InputContract.CAP_PARACHUTE_EQUIPPED | InputContract.CAP_FREEFALL
                        | InputContract.CAP_PARACHUTE_OPEN_ALLOWED, 0, HudLayoutManager.FOOT},
                {0, foot | InputContract.CAP_PARACHUTE_CANOPY, 0, HudLayoutManager.FOOT},
                {0, foot | InputContract.CAP_SNIPER_ZOOM | InputContract.CAP_GANG_COMMAND, 0, HudLayoutManager.FOOT},
                {0, foot | InputContract.CAP_CAMERA_ZOOM, 0, HudLayoutManager.FOOT},
                {0, foot | InputContract.CAP_SWIMMING | InputContract.CAP_CAN_DIVE, 0, HudLayoutManager.FOOT},
                {0, drive | InputContract.CAP_LOOK_SIDEWAYS | InputContract.CAP_NOS | InputContract.CAP_VEHICLE_ARMED,
                        InputContract.CAT_CAR, HudLayoutManager.VEHICLE},
                {0, drive | InputContract.CAP_LOOK_SIDEWAYS | InputContract.CAP_NOS | InputContract.CAP_VEHICLE_SECONDARY
                        | InputContract.CAP_SPECIAL_VERTICAL | InputContract.CAP_TURRET_HORIZONTAL,
                        InputContract.CAT_CAR, HudLayoutManager.VEHICLE},
                {0, drive | InputContract.CAP_LOOK_SIDEWAYS, InputContract.CAT_MOTORBIKE, HudLayoutManager.BIKE},
                {0, drive, InputContract.CAT_BICYCLE, HudLayoutManager.BIKE},
                {0, drive | InputContract.CAP_VEHICLE_ARMED | InputContract.CAP_VEHICLE_SECONDARY
                        | InputContract.CAP_SPECIAL_VERTICAL, InputContract.CAT_PLANE, HudLayoutManager.AIR},
                {0, drive | InputContract.CAP_VEHICLE_ARMED | InputContract.CAP_VEHICLE_SECONDARY
                        | InputContract.CAP_TURRET_HORIZONTAL, InputContract.CAT_HELI, HudLayoutManager.AIR},
                {0, InputContract.CAP_PASSENGER | InputContract.CAP_LOOK_SIDEWAYS, InputContract.CAT_CAR,
                        HudLayoutManager.VEHICLE},
        };
    }

    private static int placements, worstDropped, stacked, split;

    private static void placeOne(int[] m, int[] screen, float scale, boolean android, boolean notch, float radar,
                                 boolean buttons, boolean stress) {
        float w = screen[0], h = screen[1];
        HudLayoutManager.setRadarScale(radar);
        float inL = notch ? w * 0.04f : 0f, inR = notch ? w * 0.03f : 0f;
        List<HudLayoutManager.Slot> slots = HudLayoutManager.layout(m[3], w, h, scale, android, true, buttons, "");
        HudLayoutManager.insetSlots(slots, w, inL, inR);
        HudLayoutManager.Zone[] zones = HudLayoutManager.zones(android, w, h);
        int mask = stress ? (1 << InputContract.ACT_COUNT) - 1
                : NativeControls.shown(snap(m[0], m[1], m[2]), true, m[3], false);
        int[] dropped = new int[1];
        List<HudLayoutManager.Slot> placed = NativeControls.place(mask, slots, zones, w, h, scale, inL, inR, dropped);
        placements++;
        String where = (stress ? "all 31" : "moment") + " ctx " + m[3] + " caps " + Integer.toHexString(m[1]) + " on "
                + (int) w + "x" + (int) h + " size " + scale + (android ? " android" : " pc") + (notch ? " notch" : "")
                + " radar " + radar + (buttons ? " arrows" : "");
        if (!stress && dropped[0] != 0)
            Check.that(false, "nothing dropped: " + where + " (" + dropped[0] + ")");
        worstDropped = Math.max(worstDropped, stress ? 0 : dropped[0]);
        Check.that(placed.size() + dropped[0] == Integer.bitCount(mask), "placed + dropped = shown: " + where);
        float expectR = NativeControls.RADIUS * Math.min(w, h) * Math.max(HudLayoutManager.MIN_SCALE,
                Math.min(HudLayoutManager.MAX_SCALE, scale));
        for (int i = 0; i < placed.size(); i++) {
            HudLayoutManager.Slot s = placed.get(i);
            boolean ok = s.x - s.r >= w * 0.5f && s.x + s.r <= w - inR && s.y - s.r >= 0 && s.y + s.r <= h
                    && Math.abs(s.r - expectR) < 0.01f;
            for (HudLayoutManager.Slot o : slots)
                ok &= !s.overlaps(o);
            for (HudLayoutManager.Zone z : zones)
                ok &= !z.touches(s.x, s.y, s.r, w, h);
            for (int j = 0; j < placed.size(); j++)
                if (j != i)
                    ok &= !s.overlaps(placed.get(j));
            if (!ok)
                Check.that(false, s.id + " clear, in the right half, in the screen: " + where);
            int p = NativeControls.partner(NativeControls.actionOf(s.id));
            if (!stress && p >= 0 && (mask & (1 << p)) != 0 && NativeControls.partner(p) >= 0) {
                HudLayoutManager.Slot q = null;
                for (HudLayoutManager.Slot o : placed)
                    if (o.id.equals(NativeControls.SLOTS[p]))
                        q = o;
                float step = s.r * (2f + NativeControls.GAP);
                boolean side = q != null && Math.abs(q.y - s.y) < 0.5f && Math.abs(Math.abs(q.x - s.x) - step) < 0.5f;
                boolean over = q != null && Math.abs(q.x - s.x) < 0.5f && Math.abs(Math.abs(q.y - s.y) - step) < 0.5f;
                if (over)
                    stacked++;
                // the busiest moment (8 buttons, a vehicle with everything) at the biggest size on a 4:3 screen may
                // split its last pair: both still placed and clear; anything less keeps every pair together
                if (!side && !over && Integer.bitCount(mask) >= 8)
                    split++;
                else if (!side && !over)
                    Check.that(false, s.id + " beside " + NativeControls.SLOTS[p] + ": " + where);
            }
        }
    }

    private static void placement() {
        Check.begin("placement on the screen matrix", "REG-252");
        float[] sizes = {0.7f, 1.0f, 1.3f};
        float[] radars = {0.70f, 1.00f, 1.35f, 1.85f};
        for (int[] screen : SCREENS)
            for (float size : sizes)
                for (boolean android : new boolean[]{false, true})
                    for (boolean notch : new boolean[]{false, true})
                        for (float radar : radars) {
                            for (int[] m : MOMENTS) {
                                boolean arrows = m[3] == HudLayoutManager.VEHICLE || m[3] == HudLayoutManager.BIKE;
                                placeOne(m, screen, size, android, notch, radar, false, false);
                                if (arrows)
                                    placeOne(m, screen, size, android, notch, radar, true, false);
                            }
                            for (int ctx : new int[]{HudLayoutManager.FOOT, HudLayoutManager.VEHICLE})
                                placeOne(new int[]{0, 0, 0, ctx}, screen, size, android, notch, radar, false, true);
                        }
        HudLayoutManager.setRadarScale(HudLayoutManager.RADAR_SCALE);
        Check.that(placements > 5000, "the matrix ran (" + placements + ")");
        Check.eq(worstDropped, 0, "no real moment drops a button");
        System.out.println("placements " + placements + ", pair halves stacked " + stacked + ", split " + split);
        Check.that(split <= placements / 100, "a split pair stays rare (" + split + ")");
        // nothing to place, or no screen: nothing
        Check.eq(NativeControls.place(0, new ArrayList<HudLayoutManager.Slot>(), null, 1920, 1080, 1f, 0, 0, null)
                .size(), 0, "empty mask");
        Check.eq(NativeControls.place(1, null, null, 0, 0, 1f, 0, 0, null).size(), 0, "no screen");
        // a crowded screen: what does not fit is dropped, never stacked
        List<HudLayoutManager.Slot> crowd = new ArrayList<HudLayoutManager.Slot>();
        crowd.add(new HudLayoutManager.Slot("wall", 1440, 540, 1000));
        int[] dropped = new int[1];
        Check.eq(NativeControls.place(1 << InputContract.ACT_NITRO, crowd, null, 1920, 1080, 1f, 0, 0, dropped).size(),
                0, "no room: not placed");
        Check.eq(dropped[0], 1, "and counted");
        // a pair blocked at its first place: both still placed, apart
        List<HudLayoutManager.Slot> tight = new ArrayList<HudLayoutManager.Slot>();
        float r = NativeControls.RADIUS * 1080;
        float lone = 960 + r * (1f + NativeControls.GAP);
        tight.add(new HudLayoutManager.Slot("left", lone + r * 3.3f, NativeControls.FIRST_ROW * 1080, r));
        List<HudLayoutManager.Slot> split = NativeControls.place((1 << InputContract.ACT_JETPACK_UP)
                | (1 << InputContract.ACT_JETPACK_DOWN), tight, null, 1920, 1080, 1f, 0, 0, null);
        Check.eq(split.size(), 2, "both placed");
        if (split.size() == 2)
            Check.that(!split.get(0).overlaps(split.get(1)) && !split.get(0).overlaps(tight.get(0))
                    && !split.get(1).overlaps(tight.get(0)), "apart");
    }

    // ---- REG-253 -------------------------------------------------------------------------------------------------

    private static void wiring() {
        Check.begin("TouchControlsView sends the actions", "REG-253");
        String view = read(javaSrc() + "/mu/alma/gtasa/port/TouchControlsView.java");
        Check.that(!view.isEmpty(), "TouchControlsView read");
        Check.that(view.contains("&& menuKey == o.menuKey && action == o.action && nativeAct == o.nativeAct;"),
                "a binding includes its action: a rebuild lets a changed one go");
        String press = between(view, "    private boolean press(Control c) {", "        switch (c.action) {");
        Check.that(press.contains("nativeActTokens[c.nativeAct]++;\n            nativeAction(c.nativeAct, true);\n"
                + "            return true;"), "press: counted, sent down");
        String release = between(view, "    private void release(Control c) {", "        if (c.action == ACT_DYOM_HEIGHT)");
        Check.that(release.contains("if (nativeActTokens[act] == token)\n                    nativeAction(act, false);"),
                "release: up only if not pressed again since");
        Check.that(release.contains("long left = MIN_PRESS_MS - (SystemClock.uptimeMillis() - c.downTime);\n"
                + "            if (left > 0)\n                postDelayed(up, left);"), "a brief tap held MIN_PRESS_MS");
        String add = between(view, "    private void addSlots(", "    static Control nativeControl(");
        Check.that(add.contains("NativeControls.compose(nativeState, mobile, context, nearVehicle, slots,"),
                "shown from the frame's snapshot");
        Check.that(add.contains("HudLayoutManager.zones(hudAndroid, w, h), w, h, scale, safeInsets[0] * w, safeInsets[1] * w,"),
                "placed clear of the context's slots, the zones and the notch");
        Check.that(between(view, "    public void releaseAll() {", "\n    }\n").contains("nativeAction(-1, false);"),
                "releaseAll lets every action go");
        String hud = read(javaSrc() + "/mu/alma/gtasa/port/HudLayoutManager.java");
        Check.that(between(hud, "static String sprite(", "\n    }\n")
                .contains("String contextual = NativeControls.iconOfSlot(id);"), "the sprite is the slot's icon");
        Check.eq(HudLayoutManager.sprite(HudLayoutManager.FOOT, "foot_behind", false), "behind", "sprite: behind");
        Check.eq(HudLayoutManager.sprite(HudLayoutManager.AIR, "jetpack_up", false), "jetpack_up", "sprite: jetpack");
        String main = read("port/android/app/src/main/cpp/main.c");
        Check.that(main.contains("Java_mu_alma_gtasa_port_TouchControlsView_nativeAction"), "JNI there");
    }

    private static void replacements() {
        Check.begin("Mobile replacements inherit the actual slot", "REG-301");
        String moved=NativeControls.withPlace("", "dive", .61f, .4f, 1.25f);
        for (NativeControls.SubContext sub:NativeControls.SUB_CONTEXTS) {
            if (!sub.id.equals("SWIM")) continue;
            List<HudLayoutManager.Slot> pad=HudLayoutManager.layout(0,1920,1080,1,false,true,false,"");
            boolean found=false;
            for (HudLayoutManager.Slot b:NativeControls.compose(sub.snapshot(),true,0,false,pad,
                    HudLayoutManager.zones(false,1920,1080),1920,1080,1,0,0,moved))
                if (b.id.equals("dive")) found=Math.abs(b.x-1920*.61f)<1 && Math.abs(b.y-432)<1 && b.factor==1.25f;
            Check.that(found,"saved dive position takes precedence");
        }
        String[][] rules = {
            {"JETPACK","cross:jetpack_up","square:jetpack_down","triangle:jetpack_drop","l3"},
            {"SWIM","circle:dive","l3","l2","r2","r1"},
            {"PARACHUTE","circle:parachute_open","cross","square","l3","r1","l2","r2"},
            {"CANOPY","circle:parachute_brake","cross","square","l3","r1","l2","r2"},
            {"SNIPER","square:sniper_zoom_in","cross:sniper_zoom_out","l3","l2","r2"},
            {"PHOTO","square:camera_zoom_in","cross:camera_zoom_out","l3","l2","r2"},
            {"COMBAT","triangle:kick"},
            {"INTERACT","triangle:interact"},
            {"CRANE","circle:crane_magnet","triangle:interact","cross","square","l3","l2","r2","r1"}
        };
        for (String[] rule:rules) {
            NativeControls.SubContext mode=null;
            for (NativeControls.SubContext sub:NativeControls.SUB_CONTEXTS)
                if (sub.id.equals(rule[0])) mode=sub;
            for (int[] wh:SCREENS) for(int size=70; size<=130; ++size)
                for (int flags=0; flags<4; ++flags) {
                    int w=wh[0], h=wh[1];
                    float scale=size/100f;
                    boolean near=(flags&1)!=0, android=(flags&2)!=0;
                    List<HudLayoutManager.Slot> pad=HudLayoutManager.layout(0,w,h,scale,android,true,false,"");
                    java.util.Map<String,HudLayoutManager.Slot> original=new java.util.HashMap<>();
                    for (HudLayoutManager.Slot b:pad) original.put(b.id,b);
                    List<HudLayoutManager.Slot> prior=NativeControls.place(mode.mask(),pad,
                            HudLayoutManager.zones(android,w,h),w,h,scale,0,0,null,"");
                    List<HudLayoutManager.Slot> extra=NativeControls.compose(mode.snapshot(),true,0,near,pad,
                            HudLayoutManager.zones(android,w,h),w,h,scale,0,0,"");
                    java.util.Map<String,HudLayoutManager.Slot> all=new java.util.HashMap<>();
                    for (HudLayoutManager.Slot b:pad) all.put(b.id,b);
                    for (HudLayoutManager.Slot b:extra)
                        Check.that(all.put(b.id,b)==null,"duplicate "+b.id);
                    for (HudLayoutManager.Slot b:prior) {
                        if (rule[0].equals("JETPACK")) break; // v60 vacated three homes first
                        if (!b.id.equals("foot_behind") && !b.id.startsWith("gang_")) continue;
                        HudLayoutManager.Slot now=all.get(b.id);
                        Check.that(now!=null && now.x==b.x && now.y==b.y && now.r==b.r,"additive "+b.id);
                    }
                    for(int i=1;i<rule.length;i++){
                        String[] pair=rule[i].split(":");
                        if (near && (rule[0].equals("COMBAT") || rule[0].equals("INTERACT"))) {
                            Check.that(all.containsKey("triangle") && !all.containsKey(pair[1]),"enter wins");
                            continue;
                        }
                        Check.that(!all.containsKey(pair[0]),rule[0]+" hides "+pair[0]);
                        if(pair.length==1) continue;
                        HudLayoutManager.Slot a=original.get(pair[0]), b=all.get(pair[1]);
                        Check.that(a!=null && b!=null && a.x==b.x && a.y==b.y && a.r==b.r,rule[i]);
                    }
                    if(rule[0].equals("SWIM"))
                        Check.that(all.containsKey("cross") && all.containsKey("square")
                                && all.containsKey("triangle")==near,"swimming");
                }
        }
    }

    private static void lowrider() {
        HudLayoutManager.DpadOwners pad = new HudLayoutManager.DpadOwners();
        int[] directions={9,3,12,6};
        String[] ids={HudLayoutManager.DPAD_UP_LEFT,HudLayoutManager.DPAD_UP_RIGHT,
                HudLayoutManager.DPAD_DOWN_LEFT,HudLayoutManager.DPAD_DOWN_RIGHT};
        for(int i=0;i<4;i++) {
            int bits=HudLayoutManager.dpadBits(ids[i]);
            Check.eq(bits,directions[i],"diagonal");
            Check.eq(pad.update(bits,true),bits,"press both");
            int one=Integer.lowestOneBit(bits);
            Check.eq(pad.update(one,true),0,"shared cardinal");
            Check.eq(pad.update(bits,false),bits^one,"release only unshared");
            Check.eq(pad.update(one,false),one,"release last");
            Check.eq(pad.active,0,"neutral");
        }
        for (int[] wh:SCREENS) for(int size=70;size<=130;size++)
            for (boolean android:new boolean[]{true,false}) {
                int w=wh[0],h=wh[1];
                float scale=size/100f;
                List<HudLayoutManager.Slot> slots=HudLayoutManager.lowrider(w,h,scale,android,"");
                int count=0;
                for (HudLayoutManager.Slot slot:slots) {
                    if (HudLayoutManager.dpadBits(slot.id)!=0) count++;
                    Check.that(HudLayoutManager.valid(slot,slots,w,h,android) && !HudLayoutManager.coversBeat(slot,w,h),
                            "Lowrider "+slot.id+" "+w+"x"+h+" "+size+" "+android);
                }
                Check.eq(count,8,"8-way");
                String saved=HudLayoutManager.csv(slots,w,h);
                Check.eq(HudLayoutManager.csv(HudLayoutManager.lowrider(w,h,scale,android,saved),w,h),saved,"round trip");
            }
        for (int[] wh:SCREENS) for(int size=70;size<=130;size++)
            for (boolean android:new boolean[]{true,false}) {
                int w=wh[0],h=wh[1];
                HudLayoutManager.setRadarScale(1.85f);
                List<HudLayoutManager.Slot> slots=HudLayoutManager.lowrider(w,h,size/100f,android,"");
                HudLayoutManager.insetSlots(slots,w,w*.1f,w*.1f);
                for (HudLayoutManager.Slot slot:slots)
                    Check.that(HudLayoutManager.valid(slot,slots,w,h,android) && !HudLayoutManager.coversBeat(slot,w,h),
                            "Lowrider maximum radar + insets "+slot.id+" "+w+"x"+h+" "+size);
            }
        HudLayoutManager.setRadarScale(1.35f);
        List<HudLayoutManager.Slot> bike=HudLayoutManager.layout(2,1920,1080,1,false,true,false,"cross,0.605,0.856,1;");
        boolean fire=false,kept=false;
        for(HudLayoutManager.Slot slot:bike) {
            if(slot.id.equals("circle")) fire=HudLayoutManager.valid(slot,bike,1920,1080,false);
            if(slot.id.equals("cross")) kept=Math.abs(slot.x-1920*.605)<1;
        }
        Check.that(fire && kept,"bike legacy custom slot");
    }

    private static void defaults77() {
        Check.begin("EOL 77: contextual defaults reserve the speedometer", "HUD77");
        for(int[] wh:SCREENS) for(float scale:new float[]{.7f,1f,1.3f})
            for(boolean android:new boolean[]{false,true})
                for(NativeControls.SubContext sub:NativeControls.SUB_CONTEXTS) {
                    int w=wh[0],h=wh[1];
                    List<HudLayoutManager.Slot> b=HudLayoutManager.layout(sub.context,w,h,scale,android,true,false,"");
                    HudLayoutManager.insetSlots(b,w,.10f*w,.10f*w);
                    List<HudLayoutManager.Slot> extra=NativeControls.compose(sub.snapshot(),true,sub.context,false,
                            b,HudLayoutManager.zones(android,w,h),w,h,scale,.10f*w,.10f*w,"");
                    Check.eq(extra.size(),Integer.bitCount(sub.mask()),sub.id+" missing actions");
                    b.addAll(extra);
                    for(int i=0;i<b.size();i++) {
                        HudLayoutManager.Slot button=b.get(i);
                        if(HudLayoutManager.driving(sub.context))
                            Check.that(!HudLayoutManager.SPEEDOMETER.touches(button.x,button.y,button.r,w,h),button.id);
                        for(int k=0;k<i;k++) if(button.overlaps(b.get(k)))
                            Check.that(false,sub.id+" overlaps "+button.id+" "+b.get(k).id);
                    }
                }
        Check.that(!HudLayoutManager.key(false,0).equals(HudLayoutManager.key(false,1)), "classic driving independent");
    }

    public static void main(String[] args) {
        defaults77();
        lowrider();
        replacements();
        ruleIsNatives();
        icons();
        placement();
        wiring();
        Check.finish("NativeControlsTest");
    }
}
