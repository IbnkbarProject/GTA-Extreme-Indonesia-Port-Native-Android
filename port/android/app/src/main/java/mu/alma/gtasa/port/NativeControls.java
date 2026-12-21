package mu.alma.gtasa.port;

import java.util.ArrayList;
import java.util.List;

/**
 * v1.1.0 (56) P07: GTA Mobile's contextual buttons (jetpack, parachute, zoom, turret, look, nitro, gang, dive, kick,
 * conversation, wheelie / lean, look behind on foot). Each is an ACTION (native_actions.h), sent with
 * TouchControlsView.nativeAction while held; native decides each frame what it presses for the pad's mode and drops
 * it when its capability is gone.
 *
 * Here: which are shown (the same rule as native_actions.h Allowed, from the same snapshot: v56 correction 4), their
 * slot ids and icons (assets/touch, launcher_art/touch_icons_v3), and where they go when the layout has no place saved
 * for them: in the right half (the left half is the stick's: inStickHalf), clear of every other control, the game's HUD
 * zones (the radar, the weapon / health band, the FPS badge) and a notch. tests/java NativeControlsTest checks the rule
 * against native_actions.h and the places on a matrix of screens.
 *
 * Plain Java (no Android imports) for host unit tests.
 */
final class NativeControls {

    private NativeControls() {
    }

    /** The slot ids, by InputContract.ACT_*: stable, a saved layout keys on them. */
    static final String[] SLOTS = {
            "jetpack_drop", "jetpack_up", "jetpack_down", "parachute_open", "parachute_brake",
            "sniper_zoom_in", "sniper_zoom_out", "camera_zoom_in", "camera_zoom_out", "special_up",
            "special_down", "turret_left", "turret_right", "look_left", "look_right",
            "alt_fire", "nitro", "gang_follow", "gang_stay", "dive",
            "kick", "conv_yes", "conv_no", "wheelie_up", "lean_down",
            "foot_behind", "hydraulics_jump", "interact", "crane_magnet", "gang_recruit", "gang_disband"
    };

    /** The contextual icons (assets/touch); look behind on foot uses the existing behind.png. */
    static final String[] NEW_ICONS = {
            "alt_fire", "camera_zoom_in", "camera_zoom_out", "conv_no", "conv_yes", "dive", "gang_follow",
            "gang_stay", "jetpack_down", "jetpack_drop", "jetpack_up", "kick", "lean_down", "look_left",
            "look_right", "nitro", "parachute_brake", "parachute_open", "sniper_zoom_in", "sniper_zoom_out",
            "special_down", "special_up", "turret_left", "turret_right", "wheelie_up",
            "hydraulics_jump", "interact", "crane_magnet", "gang_recruit", "gang_disband"
    };

    // osw_linux.cpp's legacy word (native_state.h kLegacy*)
    static final int LEGACY_CONVERSATION = 1 << 3, LEGACY_CUTSCENE = 1 << 5, LEGACY_NOT_PLAYING = 1 << 6;

    /** The action a slot id is, or -1. */
    static int actionOf(String slot) {
        if (slot == null)
            return -1;
        for (int i = 0; i < SLOTS.length; i++)
            if (SLOTS[i].equals(slot))
                return i;
        return -1;
    }

    /** The icon (assets/touch/<name>.png) an action shows. */
    static String icon(int action) {
        if (action < 0 || action >= SLOTS.length)
            return null;
        return action == InputContract.ACT_FOOT_BEHIND ? "behind" : SLOTS[action];
    }

    /** The icon a slot id shows, or null when it is not a contextual slot. */
    static String iconOfSlot(String slot) {
        return icon(actionOf(slot));
    }

    /** native_actions.h NeededCaps: what an action needs this frame. */
    static int neededCaps(int action) {
        switch (action) {
            case InputContract.ACT_JETPACK_DROP:
            case InputContract.ACT_JETPACK_UP:
            case InputContract.ACT_JETPACK_DOWN:
                return InputContract.CAP_JETPACK;
            case InputContract.ACT_PARACHUTE_OPEN:
                return InputContract.CAP_PARACHUTE_OPEN_ALLOWED;
            case InputContract.ACT_PARACHUTE_BRAKE:
                return InputContract.CAP_PARACHUTE_CANOPY;
            case InputContract.ACT_SNIPER_ZOOM_IN:
            case InputContract.ACT_SNIPER_ZOOM_OUT:
                return InputContract.CAP_SNIPER_ZOOM;
            case InputContract.ACT_CAMERA_ZOOM_IN:
            case InputContract.ACT_CAMERA_ZOOM_OUT:
                return InputContract.CAP_CAMERA_ZOOM;
            case InputContract.ACT_SPECIAL_UP:
            case InputContract.ACT_SPECIAL_DOWN:
                return InputContract.CAP_SPECIAL_VERTICAL;
            case InputContract.ACT_TURRET_LEFT:
            case InputContract.ACT_TURRET_RIGHT:
                return InputContract.CAP_TURRET_HORIZONTAL;
            case InputContract.ACT_LOOK_LEFT:
            case InputContract.ACT_LOOK_RIGHT:
                return InputContract.CAP_LOOK_SIDEWAYS;
            case InputContract.ACT_ALT_FIRE:
                return InputContract.CAP_VEHICLE_SECONDARY;
            case InputContract.ACT_NITRO:
                return InputContract.CAP_NOS;
            case InputContract.ACT_GANG_FOLLOW:
            case InputContract.ACT_GANG_STAY:
                return InputContract.CAP_GANG_COMMAND;
            case InputContract.ACT_DIVE:
                return InputContract.CAP_CAN_DIVE;
            case InputContract.ACT_KICK:
                return InputContract.CAP_MELEE | InputContract.CAP_LOCK_ON;
            case InputContract.ACT_CONV_YES:
            case InputContract.ACT_CONV_NO:
                return 0;
            case InputContract.ACT_WHEELIE_UP:
            case InputContract.ACT_LEAN_DOWN:
                return InputContract.CAP_DRIVER;
            case InputContract.ACT_HYDRAULICS_JUMP: return InputContract.CAP_HYDRAULICS;
            case InputContract.ACT_INTERACT: return InputContract.CAP_INTERACT;
            case InputContract.ACT_CRANE_MAGNET: return InputContract.CAP_CRANE;
            case InputContract.ACT_GANG_RECRUIT: return InputContract.CAP_GANG_RECRUIT;
            case InputContract.ACT_GANG_DISBAND: return InputContract.CAP_GANG_DISBAND;
            case InputContract.ACT_FOOT_BEHIND:
                return InputContract.CAP_ON_FOOT;
            default:
                return -1;
        }
    }

    /** native_actions.h Allowed: the action does something in this frame. */
    static boolean allowed(int action, InputContract.Snapshot s) {
        if (s == null || action < 0 || action >= InputContract.ACT_COUNT)
            return false;
        if ((s.legacy & (LEGACY_NOT_PLAYING | LEGACY_CUTSCENE)) != 0)
            return false;
        if (s.has(InputContract.CAP_CRANE))
            return action == InputContract.ACT_CRANE_MAGNET || action == InputContract.ACT_INTERACT
                    || action == InputContract.ACT_SPECIAL_UP || action == InputContract.ACT_SPECIAL_DOWN;
        boolean conversation = action == InputContract.ACT_CONV_YES || action == InputContract.ACT_CONV_NO;
        if ((s.caps & InputContract.CAP_CONTROLS_DISABLED) != 0 && !conversation)
            return false;
        int need = neededCaps(action);
        if ((s.caps & need) != need)
            return false;
        if (conversation)
            return (s.legacy & LEGACY_CONVERSATION) != 0;
        if (action == InputContract.ACT_WHEELIE_UP || action == InputContract.ACT_LEAN_DOWN)
            return s.category == InputContract.CAT_MOTORBIKE || s.category == InputContract.CAT_BICYCLE;
        return true;
    }

    /**
     * The actions shown now, bit = action: GTA Mobile's style in play (Classic PS Pad has every pad button already),
     * the four play contexts (not a cutscene, a script's menu, DYOM's camera or a minigame), the controls not hidden.
     */
    static int shown(InputContract.Snapshot s, boolean mobile, int context, boolean hidden) {
        if (!mobile || hidden || s == null)
            return 0;
        if (context != HudLayoutManager.FOOT && context != HudLayoutManager.VEHICLE
                && context != HudLayoutManager.BIKE && context != HudLayoutManager.AIR)
            return 0;
        int mask = 0;
        for (int a = 0; a < InputContract.ACT_COUNT; a++)
            if (allowed(a, s))
                mask |= 1 << a;
        return mask;
    }

    /** The other half of a pair (up / down, left / right, in / out, yes / no), or -1. Pairs sit side by side. */
    static int partner(int action) {
        switch (action) {
            case InputContract.ACT_JETPACK_UP: return InputContract.ACT_JETPACK_DOWN;
            case InputContract.ACT_JETPACK_DOWN: return InputContract.ACT_JETPACK_UP;
            case InputContract.ACT_SNIPER_ZOOM_IN: return InputContract.ACT_SNIPER_ZOOM_OUT;
            case InputContract.ACT_SNIPER_ZOOM_OUT: return InputContract.ACT_SNIPER_ZOOM_IN;
            case InputContract.ACT_CAMERA_ZOOM_IN: return InputContract.ACT_CAMERA_ZOOM_OUT;
            case InputContract.ACT_CAMERA_ZOOM_OUT: return InputContract.ACT_CAMERA_ZOOM_IN;
            case InputContract.ACT_SPECIAL_UP: return InputContract.ACT_SPECIAL_DOWN;
            case InputContract.ACT_SPECIAL_DOWN: return InputContract.ACT_SPECIAL_UP;
            case InputContract.ACT_TURRET_LEFT: return InputContract.ACT_TURRET_RIGHT;
            case InputContract.ACT_TURRET_RIGHT: return InputContract.ACT_TURRET_LEFT;
            case InputContract.ACT_LOOK_LEFT: return InputContract.ACT_LOOK_RIGHT;
            case InputContract.ACT_LOOK_RIGHT: return InputContract.ACT_LOOK_LEFT;
            case InputContract.ACT_GANG_FOLLOW: return InputContract.ACT_GANG_STAY;
            case InputContract.ACT_GANG_STAY: return InputContract.ACT_GANG_FOLLOW;
            case InputContract.ACT_CONV_YES: return InputContract.ACT_CONV_NO;
            case InputContract.ACT_CONV_NO: return InputContract.ACT_CONV_YES;
            case InputContract.ACT_WHEELIE_UP: return InputContract.ACT_LEAN_DOWN;
            case InputContract.ACT_LEAN_DOWN: return InputContract.ACT_WHEELIE_UP;
            default: return -1;
        }
    }

    /** The order buttons are placed in: what a moment needs most first (it gets the nearest place to the thumb). */
    static final int[] ORDER = {
            InputContract.ACT_CONV_YES, InputContract.ACT_CONV_NO,
            InputContract.ACT_PARACHUTE_OPEN, InputContract.ACT_PARACHUTE_BRAKE,
            InputContract.ACT_JETPACK_UP, InputContract.ACT_JETPACK_DOWN, InputContract.ACT_JETPACK_DROP,
            InputContract.ACT_SNIPER_ZOOM_IN, InputContract.ACT_SNIPER_ZOOM_OUT,
            InputContract.ACT_CAMERA_ZOOM_IN, InputContract.ACT_CAMERA_ZOOM_OUT,
            InputContract.ACT_NITRO, InputContract.ACT_ALT_FIRE,
            InputContract.ACT_SPECIAL_UP, InputContract.ACT_SPECIAL_DOWN,
            InputContract.ACT_TURRET_LEFT, InputContract.ACT_TURRET_RIGHT,
            InputContract.ACT_WHEELIE_UP, InputContract.ACT_LEAN_DOWN,
            InputContract.ACT_DIVE, InputContract.ACT_KICK,
            InputContract.ACT_GANG_FOLLOW, InputContract.ACT_GANG_STAY,
            InputContract.ACT_LOOK_LEFT, InputContract.ACT_LOOK_RIGHT,
            InputContract.ACT_FOOT_BEHIND, InputContract.ACT_HYDRAULICS_JUMP,
            InputContract.ACT_INTERACT, InputContract.ACT_CRANE_MAGNET,
            InputContract.ACT_GANG_RECRUIT, InputContract.ACT_GANG_DISBAND
    };

    // The additional actions still use the normal search over the original pad.
    // A replacement owns the physical button itself, including its custom radius.
    static List<HudLayoutManager.Slot> compose(InputContract.Snapshot state, boolean mobile, int context,
            boolean nearVehicle, List<HudLayoutManager.Slot> slots, HudLayoutManager.Zone[] zones,
            float w, float h, float scale, float left, float right, String saved) {
        int mask = shown(state,mobile,context,false);
        if (mobile && HudLayoutManager.driving(context) && mask!=0)
            return place(mask,slots,zones,w,h,scale,left,right,null,saved,true);
        if (!mobile || context != HudLayoutManager.FOOT || state == null || w <= 0 || h <= 0)
            return place(mask,slots,zones,w,h,scale,left,right,null,saved);
        int replacements = (1 << InputContract.ACT_SPECIAL_UP) - 1;
        replacements |= (1 << InputContract.ACT_DIVE) | (1 << InputContract.ACT_KICK);
        replacements |= (1 << InputContract.ACT_INTERACT) | (1 << InputContract.ACT_CRANE_MAGNET);
        boolean crane = state.has(InputContract.CAP_CRANE);
        int actions = mask & replacements;
        boolean jet = (actions & (1 << InputContract.ACT_JETPACK_UP)) != 0;
        boolean canopy = (actions & (1 << InputContract.ACT_PARACHUTE_BRAKE)) != 0;
        boolean para = canopy || (actions & (1 << InputContract.ACT_PARACHUTE_OPEN)) != 0;
        boolean swim = (state.caps & (InputContract.CAP_SWIMMING | InputContract.CAP_CAN_DIVE)) != 0;
        boolean sniper = (actions & (1 << InputContract.ACT_SNIPER_ZOOM_IN)) != 0;
        boolean zoom = sniper || (actions & (1 << InputContract.ACT_CAMERA_ZOOM_IN)) != 0;
        // Keep the v60 packing order for additive buttons. Discard *only*
        // the provisional entries belonging to replacements. The real
        // replacements below never use a searched location or a GAP test.
        List<HudLayoutManager.Slot> occupied = slots;
        String packing = saved;
        if (jet) {
            occupied = new ArrayList<>(slots);
            for (int i=occupied.size()-1; i>=0; --i) {
                HudLayoutManager.Slot b = occupied.get(i);
                int a = HudLayoutManager.CROSS.equals(b.id) ? InputContract.ACT_JETPACK_UP
                        : HudLayoutManager.SQUARE.equals(b.id) ? InputContract.ACT_JETPACK_DOWN
                        : HudLayoutManager.TRIANGLE.equals(b.id) ? InputContract.ACT_JETPACK_DROP : -1;
                if (a < 0) continue;
                occupied.remove(i);
                if (savedPlace(packing,SLOTS[a]) == null)
                    packing = withPlace(packing,SLOTS[a],b.x/w,b.y/h,1.35f);
            }
        }
        List<HudLayoutManager.Slot> result = place(mask,occupied,zones,w,h,scale,left,right,null,packing);
        for (int i=result.size()-1;i>=0;--i)
            if ((replacements & (1 << actionOf(result.get(i).id))) != 0) result.remove(i);
        int first = result.size();
        for (int i=slots.size()-1; i>=0; --i) {
            HudLayoutManager.Slot base = slots.get(i);
            int action = -1;
            boolean hide = false;
            switch (base.id) {
                case HudLayoutManager.CIRCLE:
                    if (crane) action = InputContract.ACT_CRANE_MAGNET;
                    else if (para) action = canopy ? InputContract.ACT_PARACHUTE_BRAKE : InputContract.ACT_PARACHUTE_OPEN;
                    else if ((actions & (1 << InputContract.ACT_DIVE)) != 0) action = InputContract.ACT_DIVE;
                    break;
                case HudLayoutManager.CROSS:
                    if (jet) action = InputContract.ACT_JETPACK_UP;
                    else if (para || crane) hide = true;
                    else if (zoom) action = sniper ? InputContract.ACT_SNIPER_ZOOM_OUT : InputContract.ACT_CAMERA_ZOOM_OUT;
                    break;
                case HudLayoutManager.SQUARE:
                    if (jet) action = InputContract.ACT_JETPACK_DOWN;
                    else if (para || crane) hide = true;
                    else if (zoom) action = sniper ? InputContract.ACT_SNIPER_ZOOM_IN : InputContract.ACT_CAMERA_ZOOM_IN;
                    break;
                case HudLayoutManager.TRIANGLE:
                    if (jet) action = InputContract.ACT_JETPACK_DROP;
                    else if (!nearVehicle && !swim && !para && !zoom && (actions & (1 << InputContract.ACT_KICK)) != 0)
                        action = InputContract.ACT_KICK;
                    else if (crane || (!nearVehicle && (actions & (1 << InputContract.ACT_INTERACT)) != 0))
                        action = InputContract.ACT_INTERACT;
                    else if (!nearVehicle && (swim || para || zoom)) hide = true;
                    break;
                case HudLayoutManager.L3: hide = crane || jet || swim || para || zoom; break;
                case HudLayoutManager.R1: hide = crane || swim || para; break;
                case HudLayoutManager.L2: case HudLayoutManager.R2: hide = crane || swim || para || zoom; break;
            }
            if (hide || action >= 0) slots.remove(i);
            if (action < 0) continue;
            HudLayoutManager.Slot button = new HudLayoutManager.Slot(SLOTS[action],base.x,base.y,base.r);
            button.factor = base.factor;
            result.add(button);
        }
        // Only an explicit edit is subject to validation. Reserve all other
        // replacements first so that a rejected edit always has a safe home.
        for (int i=first; i<result.size(); ++i) {
            HudLayoutManager.Slot home = result.get(i);
            float[] pos = savedPlace(saved,home.id);
            if (pos == null) continue;
            HudLayoutManager.Slot edit = new HudLayoutManager.Slot(home.id,pos[0]*w,pos[1]*h,home.r/home.factor*pos[2]);
            edit.factor = pos[2];
            result.set(i,edit);
            if (!fits(edit,slots,result,zones,w,h,left,right)) result.set(i,home);
        }
        return result;
    }

    static final float RADIUS = 0.040f;
    /** The room kept between two buttons, in radii. */
    static final float GAP = 0.18f;
    /** The first row tried, as a fraction of the height; then down in half radii to the bottom. */
    static final float FIRST_ROW = 0.184f;

    /**
     * Places the shown actions (mask) on a w x h screen, clear of taken (the context's other controls, already placed
     * and inset), the zones (HudLayoutManager.zones), the left half and the safe insets (pixels). An action that finds
     * no room is left out (counted in dropped[0] when given): never on top of anything.
     */
    static List<HudLayoutManager.Slot> place(int mask, List<HudLayoutManager.Slot> taken, HudLayoutManager.Zone[] zones,
                                             float w, float h, float scale, float insetLeft, float insetRight,
                                             int[] dropped) {
        return place(mask, taken, zones, w, h, scale, insetLeft, insetRight, dropped, null);
    }

    /**
     * v1.1.0 (56) P08: the same, a place the player saved in the HUD editor first (overrides: overrideKey's value).
     * A saved place is kept only where it is still free (in the right half, inside the insets, clear of everything,
     * the other saved places included); else that button is placed as if never moved. Nothing else ever moves.
     */
    static List<HudLayoutManager.Slot> place(int mask, List<HudLayoutManager.Slot> taken, HudLayoutManager.Zone[] zones,
                                             float w, float h, float scale, float insetLeft, float insetRight,
                                             int[] dropped, String overrides) {
        return place(mask,taken,zones,w,h,scale,insetLeft,insetRight,dropped,overrides,false);
    }

    private static List<HudLayoutManager.Slot> place(int mask, List<HudLayoutManager.Slot> taken,
            HudLayoutManager.Zone[] zones,float w,float h,float scale,float insetLeft,float insetRight,
            int[] dropped,String overrides,boolean driving) {
        List<HudLayoutManager.Slot> out = new ArrayList<HudLayoutManager.Slot>();
        if (mask == 0 || w <= 0 || h <= 0)
            return out;
        float s = Math.max(HudLayoutManager.MIN_SCALE, Math.min(HudLayoutManager.MAX_SCALE, scale));
        float r = RADIUS * Math.min(w, h) * s;
        float step = r * (2f + GAP);
        int done = 0, lost = 0;
        if (overrides != null && !overrides.isEmpty())
            for (int a : ORDER) {
                if ((mask & (1 << a)) == 0)
                    continue;
                float[] saved = savedPlace(overrides, SLOTS[a]);
                if (saved == null)
                    continue;
                HudLayoutManager.Slot slot = new HudLayoutManager.Slot(SLOTS[a], saved[0] * w, saved[1] * h,
                        r * saved[2]);
                slot.factor = saved[2];
                if (fits(slot, taken, out, zones, w, h, insetLeft, insetRight)) {
                    out.add(slot);
                    done |= 1 << a;
                }
            }
        // Keep explicit edits, but never auto-place an extra button over the dial.
        if (driving) zones=HudLayoutManager.withGauge(zones);
        for (int a : ORDER) {
            if ((mask & (1 << a)) == 0 || (done & (1 << a)) != 0)
                continue;
            int p = partner(a);
            boolean pair = p >= 0 && (mask & (1 << p)) != 0 && (done & (1 << p)) == 0;
            float[] at = find(pair ? 2 : 1, r, step, taken, out, zones, w, h, insetLeft, insetRight, false);
            boolean stacked = false;
            if (at == null && pair) {
                // no room side by side: one over the other
                at = find(2, r, step, taken, out, zones, w, h, insetLeft, insetRight, true);
                stacked = at != null;
            }
            if (at == null && pair) {
                // no room for the two side by side: each where it fits
                pair = false;
                at = find(1, r, step, taken, out, zones, w, h, insetLeft, insetRight, false);
            }
            if (at == null && driving) {
                // Tablet at maximum size and large dual cutouts: spare space
                // left of the camera is preferable to dropping an action.
                float end=w*.50f-r*(1f+GAP);
                for (float y=r*1.2f; y<h*.56f && at==null; y+=r*.5f)
                    for (float x=end; x>=insetLeft+r*(1f+GAP); x-=r*.5f)
                        if (free(x,y,r,taken,out,zones,w,h)) { at=new float[]{x,y}; break; }
            }
            if (at == null) {
                lost++;
                done |= 1 << a;
                continue;
            }
            out.add(new HudLayoutManager.Slot(SLOTS[a], at[0], at[1], r));
            done |= 1 << a;
            if (pair) {
                out.add(new HudLayoutManager.Slot(SLOTS[p], stacked ? at[0] : at[0] + step,
                        stacked ? at[1] + step : at[1], r));
                done |= 1 << p;
            }
        }
        if (dropped != null && dropped.length > 0)
            dropped[0] = lost;
        return out;
    }

    /** The first place for n buttons in a row (left to right, step apart; down when stacked), or null. */
    private static float[] find(int n, float r, float step, List<HudLayoutManager.Slot> taken,
                                List<HudLayoutManager.Slot> placed, HudLayoutManager.Zone[] zones, float w, float h,
                                float insetLeft, float insetRight, boolean stacked) {
        float dx = stacked ? 0f : step, dy = stacked ? step : 0f;
        float minX = Math.max(w * 0.5f, insetLeft) + r * (1f + GAP);
        float maxX = w - insetRight - r * (1f + GAP);
        // Fill a regular bank under the pause controls, right to left, so
        // paired actions share their baseline. Keep the view and gauge clear.
        float edge = Math.min(maxX, w*.716f-r);
        for (int row=0; row<2; ++row) {
            float y=FIRST_ROW*h+row*(step+r*.10f);
            for (int col=0; col<6; ++col) {
                float x=edge-col*(step+r*.06f)-(n-1)*dx;
                if (x<minX) break;
                boolean ok=true;
                for(int i=0;i<n && ok;i++)
                    ok=free(x+i*dx,y+i*dy,r,taken,placed,zones,w,h);
                if(ok) return new float[]{x,y};
            }
        }
        for (float y = Math.max(.055f * h, r); y + (n - 1) * dy + r <= h; y += r * 0.5f) {
            for (float x = minX; x + (n - 1) * dx <= maxX; x += r * 0.5f) {
                boolean ok = true;
                for (int i = 0; i < n && ok; i++)
                    ok = free(x + i * dx, y + i * dy, r, taken, placed, zones, w, h);
                if (ok)
                    return new float[]{x, y};
            }
        }
        return null;
    }

    static boolean free(float x, float y, float r, List<HudLayoutManager.Slot> taken,
                        List<HudLayoutManager.Slot> placed, HudLayoutManager.Zone[] zones, float w, float h) {
        float room = r * (1f + GAP);
        if (taken != null)
            for (HudLayoutManager.Slot o : taken)
                if (near(x, y, room, o))
                    return false;
        for (HudLayoutManager.Slot o : placed)
            if (near(x, y, room, o))
                return false;
        if (zones != null)
            for (HudLayoutManager.Zone z : zones)
                if (z.touches(x, y, r, w, h))
                    return false;
        return true;
    }

    // ---- v1.1.0 (56) P08: the HUD editor's places for contextual buttons, and its sub-contexts ----------------------

    /** The prefs key of a play context's saved contextual places (kept by hud_layout.ini: HudBackupStore.kept). */
    static final String KEY_PREFIX = "layout.native.v1.";

    static String overrideKey(int context) {
        return KEY_PREFIX + context;
    }

    /** A saved place {fx, fy, factor} of a slot in an overrides value ("slot,fx,fy,factor;..."), or null. */
    static float[] savedPlace(String overrides, String slot) {
        if (overrides == null || slot == null)
            return null;
        for (String row : overrides.split(";")) {
            String[] f = row.split(",");
            if (f.length != 4 || !f[0].equals(slot))
                continue;
            try {
                float fx = Float.parseFloat(f[1]), fy = Float.parseFloat(f[2]), k = Float.parseFloat(f[3]);
                if (!(fx >= 0f && fx <= 1f && fy >= 0f && fy <= 1f && k >= 0.75f && k <= 1.5f))
                    return null;  // NaN, outside the screen, a size the editor never gives: as if never moved
                return new float[]{fx, fy, k};
            } catch (NumberFormatException e) {
                return null;
            }
        }
        return null;
    }

    /** overrides with slot's place set (fx, fy as fractions) or, with factor <= 0, taken away. */
    static String withPlace(String overrides, String slot, float fx, float fy, float factor) {
        StringBuilder out = new StringBuilder();
        if (overrides != null)
            for (String row : overrides.split(";")) {
                if (row.isEmpty() || row.split(",").length != 4 || row.startsWith(slot + ","))
                    continue;
                out.append(row).append(';');
            }
        if (factor > 0f && actionOf(slot) >= 0)
            out.append(slot).append(',').append(fx).append(',').append(fy).append(',').append(factor).append(';');
        return out.toString();
    }

    /** Whether a contextual button may be here: the right half, inside the screen and the insets, clear of all. */
    static boolean fits(HudLayoutManager.Slot slot, List<HudLayoutManager.Slot> taken,
                        List<HudLayoutManager.Slot> placed, HudLayoutManager.Zone[] zones, float w, float h,
                        float insetLeft, float insetRight) {
        float room = slot.r * GAP;
        if (slot.x - slot.r < Math.max(w * 0.5f, insetLeft) + room || slot.x + slot.r > w - insetRight - room
                || slot.y - slot.r < 0f || slot.y + slot.r > h)
            return false;
        List<HudLayoutManager.Slot> others = new ArrayList<HudLayoutManager.Slot>();
        for (HudLayoutManager.Slot o : placed)
            if (o != slot)
                others.add(o);
        return free(slot.x, slot.y, slot.r, taken, others, zones, w, h);
    }

    /**
     * The HUD editor's sub-contexts: a moment of play shown over its play context (the context's own layout stays as
     * it is), with the contextual buttons that moment really shows (allowed() on a snapshot of it). Ids are stable.
     */
    static final class SubContext {
        final String id, label;
        final int context, legacy, caps, category;

        SubContext(String id, String label, int context, int legacy, int caps, int category) {
            this.id = id;
            this.label = label;
            this.context = context;
            this.legacy = legacy;
            this.caps = caps;
            this.category = category;
        }

        InputContract.Snapshot snapshot() {
            return new InputContract.Snapshot(0, legacy, caps, category, 0);
        }

        /** The buttons this moment shows. */
        int mask() {
            return shown(snapshot(), true, context, false);
        }
    }

    static final SubContext[] SUB_CONTEXTS;

    static {
        int foot = InputContract.CAP_ON_FOOT, drive = InputContract.CAP_DRIVER;
        int armed = InputContract.CAP_VEHICLE_ARMED, second = InputContract.CAP_VEHICLE_SECONDARY;
        SUB_CONTEXTS = new SubContext[]{
                new SubContext("COMBAT", "TEMPUR", HudLayoutManager.FOOT, 0,
                        foot | InputContract.CAP_MELEE | InputContract.CAP_LOCK_ON | InputContract.CAP_GANG_COMMAND, 0),
                new SubContext("JETPACK", "JETPACK", HudLayoutManager.FOOT, 0,
                        foot | InputContract.CAP_JETPACK | InputContract.CAP_JETPACK_CAN_DROP, 0),
                new SubContext("PARACHUTE", "PARASUT", HudLayoutManager.FOOT, 0,
                        foot | InputContract.CAP_PARACHUTE_EQUIPPED | InputContract.CAP_PARACHUTE_OPEN_ALLOWED, 0),
                new SubContext("SNIPER", "SNIPER", HudLayoutManager.FOOT, 0, foot | InputContract.CAP_SNIPER_ZOOM, 0),
                new SubContext("PHOTO", "KAMERA", HudLayoutManager.FOOT, 0, foot | InputContract.CAP_CAMERA_ZOOM, 0),
                new SubContext("SWIM", "RENANG", HudLayoutManager.FOOT, 0,
                        foot | InputContract.CAP_SWIMMING | InputContract.CAP_CAN_DIVE, 0),
                new SubContext("CONVERSATION", "PERCAKAPAN", HudLayoutManager.FOOT, LEGACY_CONVERSATION, foot, 0),
                new SubContext("CAR", "MOBIL", HudLayoutManager.VEHICLE, 0,
                        drive | InputContract.CAP_LOOK_SIDEWAYS | InputContract.CAP_NOS | armed, InputContract.CAT_CAR),
                new SubContext("MOTOR", "MOTOR", HudLayoutManager.BIKE, 0, drive | InputContract.CAP_LOOK_SIDEWAYS,
                        InputContract.CAT_MOTORBIKE),
                new SubContext("CYCLE", "SEPEDA", HudLayoutManager.BIKE, 0, drive | InputContract.CAP_LOOK_SIDEWAYS, InputContract.CAT_BICYCLE),
                new SubContext("SPECIAL", "KHUSUS", HudLayoutManager.VEHICLE, 0,
                        drive | InputContract.CAP_SPECIAL_VERTICAL | InputContract.CAP_LOOK_SIDEWAYS,
                        InputContract.CAT_CAR),
                new SubContext("TANK", "TANK", HudLayoutManager.VEHICLE, 0,
                        drive | InputContract.CAP_TURRET_HORIZONTAL | armed | second, InputContract.CAT_CAR),
                new SubContext("HELI", "HELI", HudLayoutManager.AIR, 0,
                        drive | armed | second | InputContract.CAP_TURRET_HORIZONTAL, InputContract.CAT_HELI),
                new SubContext("PLANE", "PESAWAT", HudLayoutManager.AIR, 0,
                        drive | armed | second | InputContract.CAP_SPECIAL_VERTICAL, InputContract.CAT_PLANE),
                new SubContext("CANOPY", "KANOPI", HudLayoutManager.FOOT, 0, foot | InputContract.CAP_PARACHUTE_CANOPY, 0),
                new SubContext("HYDRAULICS", "HIDROLIK", HudLayoutManager.VEHICLE, 1,
                        drive | InputContract.CAP_HYDRAULICS | InputContract.CAP_SPECIAL_VERTICAL
                        | InputContract.CAP_TURRET_HORIZONTAL | InputContract.CAP_LOOK_SIDEWAYS, InputContract.CAT_CAR),
                new SubContext("INTERACT", "INTERAKSI", HudLayoutManager.FOOT, 0, foot | InputContract.CAP_INTERACT, 0),
                new SubContext("CRANE", "CRANE", HudLayoutManager.FOOT, 0,
                        foot | InputContract.CAP_CRANE | InputContract.CAP_SPECIAL_VERTICAL | InputContract.CAP_INTERACT, 0),
                new SubContext("RECRUIT", "REKRUT", HudLayoutManager.FOOT, 0,
                        foot | InputContract.CAP_LOCK_ON | InputContract.CAP_GANG_RECRUIT, 0),
                new SubContext("DISBAND", "KELUARKAN", HudLayoutManager.FOOT, 0,
                        foot | InputContract.CAP_LOCK_ON | InputContract.CAP_GANG_DISBAND, 0)
        };
    }

    private static boolean near(float x, float y, float room, HudLayoutManager.Slot o) {
        float dx = x - o.x, dy = y - o.y, rr = room + o.r;
        return dx * dx + dy * dy < rr * rr;
    }
}
