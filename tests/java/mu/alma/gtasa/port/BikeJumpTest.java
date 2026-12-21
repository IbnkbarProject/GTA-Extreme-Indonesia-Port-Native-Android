// PRODUCTION: HudLayoutManager.java RadarScale.java
package mu.alma.gtasa.port;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.List;

/**
 * v1.1.0 (55) FIX 5 (REG-104): GTA Mobile's bicycle jump (the shoe) presses L1, which CBmx::ProcessBunnyHop reads as
 * LeftShoulder1. The mapping, what must not change around it, the saved layout, and the path from the touch pad's
 * button to CBmx as the sources have it (a change anywhere along it fails here).
 */
public final class BikeJumpTest {
    private static final String SRC = System.getProperty("gtaind.javasrc", "port/android/app/src/main/java");
    private static final String ROOT = System.getProperty("gtaind.root", ".");

    private static String read(String path) throws Exception {
        return new String(Files.readAllBytes(Paths.get(path)), StandardCharsets.UTF_8);
    }

    private static HudLayoutManager.Slot find(List<HudLayoutManager.Slot> slots, String id) {
        for (HudLayoutManager.Slot s : slots)
            if (s.id.equals(id))
                return s;
        return null;
    }

    public static void main(String[] args) throws Exception {
        final int BIKE = HudLayoutManager.BIKE;
        Check.begin("mobile BIKE: jump presses L1, the rest as before", "REG-104");
        Check.eq(HudLayoutManager.actionOf(BIKE, HudLayoutManager.R1), "jump", "HudLayoutManager.actionOf(BIKE, HudLayoutManager.R1), \"jump\"");
        Check.eq(HudLayoutManager.pressedSlot(true, BIKE, HudLayoutManager.R1), HudLayoutManager.L1, "HudLayoutManager.pressedSlot(true, BIKE, HudLayoutManager.R1), HudLayoutManager.L1");
        Check.eq(HudLayoutManager.pressedSlot(true, BIKE, HudLayoutManager.CROSS), HudLayoutManager.CROSS, "HudLayoutManager.pressedSlot(true, BIKE, HudLayoutManager.CROSS), HudLayoutManager.CROSS");  // pedal
        Check.eq(HudLayoutManager.pressedSlot(true, BIKE, HudLayoutManager.SQUARE), HudLayoutManager.SQUARE, "HudLayoutManager.pressedSlot(true, BIKE, HudLayoutManager.SQUARE), HudLayoutManager.SQUARE");  // brake
        Check.eq(HudLayoutManager.pressedSlot(true, BIKE, HudLayoutManager.L3), HudLayoutManager.L3, "HudLayoutManager.pressedSlot(true, BIKE, HudLayoutManager.L3), HudLayoutManager.L3");  // bell
        Check.eq(HudLayoutManager.pressedSlot(true, BIKE, HudLayoutManager.TRIANGLE), HudLayoutManager.TRIANGLE, "HudLayoutManager.pressedSlot(true, BIKE, HudLayoutManager.TRIANGLE), HudLayoutManager.TRIANGLE");
        Check.eq(HudLayoutManager.actionOf(BIKE, HudLayoutManager.CROSS), "pedal", "HudLayoutManager.actionOf(BIKE, HudLayoutManager.CROSS), \"pedal\"");
        Check.eq(HudLayoutManager.actionOf(BIKE, HudLayoutManager.SQUARE), "brake", "HudLayoutManager.actionOf(BIKE, HudLayoutManager.SQUARE), \"brake\"");
        Check.eq(HudLayoutManager.actionOf(BIKE, HudLayoutManager.L3), "bell", "HudLayoutManager.actionOf(BIKE, HudLayoutManager.L3), \"bell\"");
        Check.eq(HudLayoutManager.actionOf(BIKE, HudLayoutManager.TRIANGLE), "enter", "HudLayoutManager.actionOf(BIKE, HudLayoutManager.TRIANGLE), \"enter\"");

        Check.begin("not global: cars/motorbikes keep the handbrake, on foot keeps aim and L1, PS pad as before", "REG-104");
        Check.eq(HudLayoutManager.pressedSlot(true, HudLayoutManager.VEHICLE, HudLayoutManager.R1), HudLayoutManager.R1, "HudLayoutManager.pressedSlot(true, HudLayoutManager.VEHICLE, HudLayoutManager.R1), HudLayoutManager.R1");
        Check.eq(HudLayoutManager.actionOf(HudLayoutManager.VEHICLE, HudLayoutManager.R1), "handbrake", "HudLayoutManager.actionOf(HudLayoutManager.VEHICLE, HudLayoutManager.R1), \"handbrake\"");
        Check.eq(HudLayoutManager.pressedSlot(true, HudLayoutManager.FOOT, HudLayoutManager.R1), HudLayoutManager.R1, "HudLayoutManager.pressedSlot(true, HudLayoutManager.FOOT, HudLayoutManager.R1), HudLayoutManager.R1");
        Check.eq(HudLayoutManager.actionOf(HudLayoutManager.FOOT, HudLayoutManager.R1), "aim", "HudLayoutManager.actionOf(HudLayoutManager.FOOT, HudLayoutManager.R1), \"aim\"");
        Check.eq(HudLayoutManager.pressedSlot(true, HudLayoutManager.FOOT, HudLayoutManager.L1), HudLayoutManager.L1, "HudLayoutManager.pressedSlot(true, HudLayoutManager.FOOT, HudLayoutManager.L1), HudLayoutManager.L1");
        Check.eq(HudLayoutManager.pressedSlot(true, HudLayoutManager.AIR, HudLayoutManager.R1), HudLayoutManager.R1, "HudLayoutManager.pressedSlot(true, HudLayoutManager.AIR, HudLayoutManager.R1), HudLayoutManager.R1");
        Check.eq(HudLayoutManager.pressedSlot(false, BIKE, HudLayoutManager.R1), HudLayoutManager.R1, "HudLayoutManager.pressedSlot(false, BIKE, HudLayoutManager.R1), HudLayoutManager.R1");  // Classic PS
        Check.that(!(HudLayoutManager.bikeJumpOnL1(false, BIKE, HudLayoutManager.R1)), "not HudLayoutManager.bikeJumpOnL1(false, BIKE, HudLayoutManager.R1)");
        for (int ctx : HudLayoutManager.ALL_CONTEXTS)
            if (ctx != BIKE)
                Check.that(!(HudLayoutManager.bikeJumpOnL1(true, ctx, HudLayoutManager.R1)), "not HudLayoutManager.bikeJumpOnL1(true, ctx, HudLayoutManager.R1)");
        Check.that(!(HudLayoutManager.bikeJumpOnL1(true, BIKE, HudLayoutManager.L1)), "not HudLayoutManager.bikeJumpOnL1(true, BIKE, HudLayoutManager.L1)");
        Check.that(!HudLayoutManager.bikeJumpOnL1(true, BIKE, ""), "an empty id is not the jump");

        Check.eq(HudLayoutManager.sprite(BIKE, HudLayoutManager.CIRCLE, false), "fire", "bicycle fire");
        Check.eq(HudLayoutManager.pressedSlot(true, BIKE, HudLayoutManager.CIRCLE), HudLayoutManager.CIRCLE, "drive-by");
        Check.begin("the slot keeps its id, icon, size and a saved place (old custom HUD)", "REG-104");
        Check.eq(HudLayoutManager.key(true, BIKE), "layout.gta_mobile.v2." + BIKE, "HudLayoutManager.key(true, BIKE), \"layout.gta_mobile.v2.\" + BIKE");
        Check.eq(HudLayoutManager.sprite(BIKE, HudLayoutManager.R1, false), "jump", "HudLayoutManager.sprite(BIKE, HudLayoutManager.R1, false), \"jump\"");
        List<HudLayoutManager.Slot> plain = HudLayoutManager.layout(BIKE, 2400, 1080, 1f, false, true, true, "");
        HudLayoutManager.Slot jump = find(plain, HudLayoutManager.R1);
        Check.that(jump != null, "jump != null");
        Check.that(find(plain, HudLayoutManager.L1) == null, "find(plain, HudLayoutManager.L1) == null");  // no new slot appears
        // a v54 layout with the shoe moved: the same place now
        String saved = HudLayoutManager.R1 + ",0.5,0.6,1.2";
        List<HudLayoutManager.Slot> custom = HudLayoutManager.layout(BIKE, 2400, 1080, 1f, false, true, true, saved);
        HudLayoutManager.Slot moved = find(custom, HudLayoutManager.R1);
        Check.that(moved != null, "moved != null");
        Check.that(Math.abs((moved.x) - (0.5f * 2400)) <= 1f, "moved.x ~ 0.5f * 2400");
        Check.that(Math.abs((moved.y) - (0.6f * 1080)) <= 1f, "moved.y ~ 0.6f * 1080");
        Check.that(Math.abs((moved.r) - (jump.r * 1.2f)) <= 1f, "moved.r ~ jump.r * 1.2f");
        for (int[] screen : new int[][]{{1920, 1080}, {2400, 1080}, {1600, 720}, {1280, 720}}) {
            List<HudLayoutManager.Slot> s = HudLayoutManager.layout(BIKE, screen[0], screen[1], 1f, false, true, true, "");
            Check.that(find(s, HudLayoutManager.R1) != null, "find(s, HudLayoutManager.R1) != null");
            Check.that(find(s, HudLayoutManager.CROSS) != null, "find(s, HudLayoutManager.CROSS) != null");
        }

        Check.begin("TouchControlsView builds the bicycle jump on L1 with a held quick tap", "REG-104");
        String tcv = read(SRC + "/mu/alma/gtasa/port/TouchControlsView.java");
        Check.that(tcv.contains("HudLayoutManager.bikeJumpOnL1(mobile, context, slot.id) ? bikeJump(slot.id) : bind(slot.id)"), "tcv.contains(\"HudLayoutManager.bikeJumpOnL1(mobile, context, slot.id) ? bikeJump(slot.id) : bind(slot.id)\")");
        int at = tcv.indexOf("private static Control bikeJump(String id) {");
        Check.that(at > 0, "at > 0");
        String body = at > 0 ? tcv.substring(at, tcv.indexOf('}', at)) : "";
        Check.that(body.contains("padControl(id, PAD_LEFT_SHOULDER, 0)"), "body.contains(\"padControl(id, PAD_LEFT_SHOULDER, 0)\")");
        Check.that(body.contains("c.briefTap = true;"), "body.contains(\"c.briefTap = true;\")");
        Check.that(tcv.replace("\r\n", "\n").contains("if (c.briefTap)\n                c.holdBrief = true;"),
                "press holds a quick tap of a briefTap control");
        Check.that(tcv.contains("PAD_LEFT_SHOULDER = 9, PAD_RIGHT_SHOULDER = 10"), "tcv.contains(\"PAD_LEFT_SHOULDER = 9, PAD_RIGHT_SHOULDER = 10\")");
        // the aim (Toggle Scope Sniper) stays R1's: the bicycle jump is not an aim button
        Check.that(tcv.contains("return c.padButton == PAD_RIGHT_SHOULDER && HudLayoutManager.R1.equals(c.id);"), "tcv.contains(\"return c.padButton == PAD_RIGHT_SHOULDER && HudLayoutManager.R1.equals(c.id);\")");
        // a held control of another binding is let go when the screen changes (no stuck L1 off the bicycle)
        Check.that(tcv.contains("return id.equals(o.id) && padButton == o.padButton"), "tcv.contains(\"return id.equals(o.id) && padButton == o.padButton\")");
        java.util.regex.Matcher minPress = java.util.regex.Pattern.compile("MIN_PRESS_MS = (\\d+);").matcher(tcv);
        Check.that(minPress.find(), "minPress.find()");
        Check.that(minPress.find(0) && Integer.parseInt(minPress.group(1)) >= 34, "minPress.find(0) && Integer.parseInt(minPress.group(1)) >= 34");  // two 60 fps frames at least

        Check.begin("the path: SDL left shoulder -> button 7 -> VEHICLE_FIREWEAPON_ALT -> LeftShoulder1 -> CBmx", "REG-104");
        String sdl = read(ROOT + "/port/linux/platform/window_sdl2.cpp");
        int table = sdl.indexOf("const SDL_GameControllerButton controllerButtons[] = {");
        Check.that(table > 0, "table > 0");
        String rows = table > 0 ? sdl.substring(table, sdl.indexOf("};", table)) : "";
        String[] names = rows.substring(rows.indexOf('{') + 1).replaceAll("\\s+", "").split(",");
        Check.eq(names[6], "SDL_CONTROLLER_BUTTON_LEFTSHOULDER", "names[6], \"SDL_CONTROLLER_BUTTON_LEFTSHOULDER\"");  // DirectInput button 7
        Check.eq(names[7], "SDL_CONTROLLER_BUTTON_RIGHTSHOULDER", "names[7], \"SDL_CONTROLLER_BUTTON_RIGHTSHOULDER\"");  // button 8
        String cc = read(ROOT + "/src/Game/Core/ControllerConfig.cpp");
        Check.that(cc.contains("SetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON_ALT, JOYBUTTON_SEVEN, JOY_STICK);"), "cc.contains(\"SetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON_ALT, JOYBUTTON_SEVEN, JOY_STICK);\")");
        Check.that(cc.contains("SetControllerKeyAssociatedWithAction(VEHICLE_HANDBRAKE, JOYBUTTON_EIGHT, JOY_STICK);"), "cc.contains(\"SetControllerKeyAssociatedWithAction(VEHICLE_HANDBRAKE, JOYBUTTON_EIGHT, JOY_STICK);\")");
        Check.that(cc.replace("\r\n", "\n").contains("if (GetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON_ALT, ControllerType) == ButtonPress)\n        ControllerToUpdate.LeftShoulder1 = PAD_BUTTON_DOWN;"), "cc.replace(\"\\r\\n\", \"\\n\").contains(\"if (GetControllerKeyAssociatedWithAction(VEHICLE_FIREWEAPON_ALT, ControllerType) == ButtonPress)\\n        ControllerToUpdate.LeftShoulder1 = PAD_BUTTON_DOWN;\")");
        Check.that(cc.replace("\r\n", "\n").contains("if (GetControllerKeyAssociatedWithAction(VEHICLE_HANDBRAKE, ControllerType) == ButtonPress)\n        ControllerToUpdate.RightShoulder1 = PAD_BUTTON_DOWN;"), "cc.replace(\"\\r\\n\", \"\\n\").contains(\"if (GetControllerKeyAssociatedWithAction(VEHICLE_HANDBRAKE, ControllerType) == ButtonPress)\\n        ControllerToUpdate.RightShoulder1 = PAD_BUTTON_DOWN;\")");
        String bmx = read(ROOT + "/src/Game/Vehicles/Bmx.cpp");
        int hop = bmx.indexOf("void CBmx::ProcessBunnyHop()");
        Check.that(hop > 0, "hop > 0");
        String hopBody = hop > 0 ? bmx.substring(hop, bmx.indexOf("void CBmx::LaunchBunnyHopCB", hop)) : "";
        Check.that(hopBody.contains("pPad->NewState.LeftShoulder1 && !pPad->OldState.LeftShoulder1"), "hopBody.contains(\"pPad->NewState.LeftShoulder1 && !pPad->OldState.LeftShoulder1\")");
        Check.that(!(hopBody.contains("RightShoulder1")), "not hopBody.contains(\"RightShoulder1\")");
        Check.that(hopBody.contains("SetFinishCallback(LaunchBunnyHopCB, this)"), "hopBody.contains(\"SetFinishCallback(LaunchBunnyHopCB, this)\")");

        Check.finish("BikeJump");
    }
}
