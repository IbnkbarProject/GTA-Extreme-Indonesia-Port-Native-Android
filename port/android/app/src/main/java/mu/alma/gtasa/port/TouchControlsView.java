package mu.alma.gtasa.port;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.os.SystemClock;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.widget.EditText;

import org.libsdl.app.SDLActivity;

import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

/**
 * The on-screen controls, drawn over SDL’s surface. GTA Mobile uses cached context icons and Classic PS
 * uses the original PlayStation layout from HudLayoutManager with the stick, D-pad, L1/L2/L3
 * on the left, △ ○ × □ and R1/R2/R3 on the right, Camera and Pause at the top, the mod dock down the left edge.
 *
 * The port attaches a virtual SDL game controller at start ("Phone Controls"), independently of the camera
 * input method. Every button here presses what the game's joypad configuration binds (ControllerConfig.cpp's
 * InitDefaultControlConfigJoyPad): Cross fires and skips a cutscene, Square sprints and accelerates, Triangle jumps
 * and brakes, Circle enters and exits, R1 aims and pulls the handbrake, L1 answers the phone, L2/R2 cycle weapons and
 * look (yaw an aircraft) left and right, both together look behind in a vehicle, L3 ducks and honks (rings a bicycle's
 * bell), R3 looks behind on foot and works an aircraft's landing gear, Select changes the camera, Start pauses.
 *
 *  - The left thumb's stick floats: it appears where the thumb lands in its half of the screen, clear of the
 *    minimap. The other half is the camera: a drag turns it as a mouse would.
 *  - A dock down the left edge holds what GTA Extreme Indonesia adds: the eye (hide everything but itself), the CLEO
 *    menu, the cheat menu and the keyboard panel (with an amber dot while a DYOM mission pack runs). There is no skin
 *    key: the L1+L2 and L1+R2 shoulders open skin_o's wardrobe as on a real pad.
 *  - The D-pad is always there; a script's menu or a conversation reads it (and its keyboard arrows).
 *  - The game's menus are touched directly; a settings screen also gets a small arrow cluster and ENTER, which step
 *    an option and confirm it (Resolution's). No other menu screen shows anything.
 *  - With a physical gamepad (GamepadMonitor) the controls can hide themselves; a tap brings them back.
 *
 * A new touch, a lost pointer, the activity pausing, losing focus or being hidden, and a context change all release
 * what they no longer show, so a missed ACTION_UP can't leave CJ walking.
 */
public class TouchControlsView extends View implements Runnable {

    // SDL_GameControllerAxis: the pads a game controller has
    private static final int AXIS_LEFT_X = 0, AXIS_LEFT_Y = 1, AXIS_RIGHT_X = 2, AXIS_RIGHT_Y = 3;
    private static final int AXIS_TRIGGER_LEFT = 4, AXIS_TRIGGER_RIGHT = 5;

    // SDL_GameControllerButton: the buttons a game controller has
    private static final int PAD_A = 0, PAD_B = 1, PAD_X = 2, PAD_Y = 3;
    private static final int PAD_BACK = 4, PAD_START = 6, PAD_LEFT_STICK = 7, PAD_RIGHT_STICK = 8;
    private static final int PAD_LEFT_SHOULDER = 9, PAD_RIGHT_SHOULDER = 10;
    private static final int PAD_DPAD_UP = 11, PAD_DPAD_RIGHT = 12, PAD_DPAD_DOWN = 13, PAD_DPAD_LEFT = 14;

    // SDL's virtual pad keeps a released trigger at the bottom of its travel (-32768); 0 is
    // the middle. The game treats the middle of the travel as a press, and both triggers
    // held at once mean "look behind" in a vehicle, so a release must go all the way down.
    private static final int TRIGGER_RELEASED = -32768;
    private static final int TRIGGER_PRESSED = 32767;

    private static final float STICK_DEAD = 0.30f;   // the game's own pad dead zone
    private static final float MENU_ON = 0.34f;
    private static final float MENU_OFF = 0.22f;

    private static final int FORWARD = 0, BACK = 1, LEFT = 2, RIGHT = 3;
    private static final int[][] MENU_KEYS = {
            {KeyEvent.KEYCODE_DPAD_UP},
            {KeyEvent.KEYCODE_DPAD_DOWN},
            {KeyEvent.KEYCODE_DPAD_LEFT},
            {KeyEvent.KEYCODE_DPAD_RIGHT},
    };

    // what a dock button does instead of pressing the pad
    static final int ACT_NONE = 0, ACT_CHEATS = 1, ACT_CLEO = 2, ACT_KEYBOARD = 4, ACT_EYE = 5;
    /** v1.0.0 (v41): DYOM_CAM's NAIK / TURUN: Square and the stick up / down while held (DyomCamControls). */
    static final int ACT_DYOM_HEIGHT = 6;

    /** A settings arrow held down steps again after this, then every REPEAT_MS. */
    private static final long REPEAT_DELAY_MS = 420, REPEAT_MS = 110;

    static final class Control {
        final String id;           // HudLayoutManager's
        final int padButton;       // -1 for none
        final int triggerAxis;     // -1 for none
        int[] axes;                // both triggers at once (look behind in a vehicle), or null
        final int menuKey;         // an Android key code (the settings keys, Start's Escape), 0 for none
        boolean alwaysKey;         // sends menuKey in play too (the pause button, a settings key)
        boolean repeat;            // the key steps again while it is held (a settings arrow)
        int action = ACT_NONE;
        int nativeAct = -1;        // v1.1.0 (56) P07: a contextual action (InputContract.ACT_*), sent while held
        final int icon;            // TouchIcons's, 0 for a text label
        String label;

        float x, y, r, pressure;
        long animationTime;
        int pointerId = -1;
        boolean pressed;
        // what the press sent, so its release undoes exactly that even if the screen changed in between
        // (the map opened under a held OK, a script menu closed under a held arrow): no key is left down
        long downTime;
        int sentKey;           // an Android key code, 0 for none
        int sentPad = -1;      // a pad button, -1 for none
        int sentAxis = -1;     // a trigger axis, -1 for none
        int[] sentAxes;        // a trigger chord, null for none
        int sentVk;            // a Windows virtual key for a script menu, 0 for none
        boolean holdBrief;     // a short tap is held MIN_PRESS_MS so a script's loop sees it
        int repeatToken;
        boolean sniperToggled; // v1.0.4 (v54): SniperScopeToggle took this press (its release sends nothing)
        boolean briefTap;      // v1.1.0 (55): a quick tap is always held MIN_PRESS_MS (the bicycle's jump)

        Control(String id, int padButton, int triggerAxis, int menuKey, int icon) {
            this.id = id;
            this.padButton = padButton;
            this.triggerAxis = triggerAxis;
            this.menuKey = menuKey;
            this.icon = icon;
        }

        boolean eightWay;
        boolean sameBinding(Control o) {
            return id.equals(o.id) && padButton == o.padButton && triggerAxis == o.triggerAxis
                    && eightWay == o.eightWay
                    && menuKey == o.menuKey && action == o.action && nativeAct == o.nativeAct;
        }
    }

    // v1.0.0: the size, look and style follow the in-game settings (InGameSettingsDialog), so none is final
    private float scale;
    // Phase 7E: the launcher's HUD Android (the game's radar top left): the pad's left side moves around it
    private boolean hudAndroid;
    private boolean mobile, steeringButtons;
    private TouchIconAtlas atlas;
    // v1.0.0: the display cutout's safe insets, as fractions of the view: left, right, top, bottom
    private final float[] safeInsets = new float[4];
    private final android.content.SharedPreferences prefs;
    private View surface;
    private final int[] overlayOrigin = new int[2], surfaceOrigin = new int[2];

    void setSurface(View view) { surface = view; }
    boolean overlayOpen() { return openMenu() != null || (toolbar != null && toolbar.keyboardOpen()); }

    private float normalized(float value, int axis) {
        if (surface == null) return value / Math.max(1, axis == 0 ? getWidth() : getHeight());
        getLocationInWindow(overlayOrigin);
        surface.getLocationInWindow(surfaceOrigin);
        return HudLayoutManager.surface(value, overlayOrigin[axis], surfaceOrigin[axis],
                axis == 0 ? surface.getWidth() : surface.getHeight());
    }

    private boolean mouseDragging;
    private float mouseStartX, mouseStartY;

    void cancelMenuMouse() {
        mouseDragging = false;
        nativeMenuPointer(MENU_CANCEL,0,0);
    }

    void showMouseHud() { setGamepadHidden(false); }

    void mouseOverlayWheel(float lines) {
        GtaMenu menu = openMenu();
        if (menu == null) return;
        menu.scroll = Math.max(0f, Math.min(menu.maxScroll, menu.scroll - lines * menu.rowHeight));
        invalidate();
    }

    void mouseMenu(float x, float y, boolean wasDown, boolean down) {
        getLocationInWindow(overlayOrigin);
        x -= overlayOrigin[0];
        y -= overlayOrigin[1];
        if (down && !wasDown) {
            mouseStartX = x;
            mouseStartY = y;
            mouseDragging = false;
        }
        if (down && !mouseDragging && Math.abs(x-mouseStartX) > tapSlop()
                && Math.abs(x-mouseStartX) > Math.abs(y-mouseStartY)) {
            mouseDragging = true;
            menuPoint(MENU_DRAG_BEGIN, x, y);
        } else if (wasDown && !down) {
            // A quick press/release needs the full click sequence, even between game frames.
            if (mouseDragging) menuPoint(MENU_RELEASE, x, y);
            else if (Math.hypot(x-mouseStartX, y-mouseStartY) <= 2*tapSlop())
                menuPoint(MENU_CLICK, x, y);
            mouseDragging = false;
        } else menuPoint(MENU_HOVER, x, y);
    }

    void menuPoint(int action, float x, float y) {
        float nx = normalized(x, 0), ny = normalized(y, 1);
        if (nx < 0 || ny < 0 || nx > 1 || ny > 1) {
            nativeMenuPointer(MENU_CANCEL, 0, 0);
            return;
        }
        nativeMenuPointer(action, nx, ny);
    }

    // Phase 7E: the launcher's "Tombol Keyboard / DYOM" (on unless turned off)
    private boolean keyboardButton = true;
    private float opacity;
    private float lookSensitivity;
    private boolean invertLookX;
    private boolean invertLookY;
    private final float density;

    // the KEY panel (DYOM's keys) and the CLEO menu's source, or null when the launcher switched them off
    private ModToolbar toolbar;
    // v1.0.3: the floating keyboard shortcuts (FloatingShortcutOverlay), there with the toolbar
    private FloatingShortcutOverlay floating;
    // v1.1.0 (55) P10: the Lua scripts' gtaind.* buttons (LuaTouchButtons); native holds their state
    private final LuaTouchButtons luaButtons = new LuaTouchButtons(new LuaTouchButtons.Sink() {
        @Override
        public int event(int handle, int action, float x, float y) {
            return GameActivity.luaTouch(handle, action, x, y);
        }
    });
    private int luaSuspendSent = -1;
    private boolean scopeShown;  // the game's sniper scope bit
    private ModToolbar.Host toolbarHost;

    // the CHEAT and CLEO menus (GtaMenu): while one is open it has every finger
    private final GtaMenu cheatMenu;
    private GtaMenu cleoMenu;

    private boolean cleoMenuPlaced;
    // a script's own menu is open (CREATE_MENU: GTA IND's cheat menu, mission selector, vehicle
    // spawner, skin_o's wardrobe): the D-pad pops in, and its arrows also hold the keyboard's arrow
    // keys, which Cheat Indonesia's sub-pages read
    private boolean scriptMenu;

    // a cutscene (the game's, or a script's widescreen one such as DYOM's): only the eye and SKIP
    private boolean cutscene;
    // v1.0.0: the eye tapped during a cutscene brings the whole pad and the left dock back until the cutscene ends or
    // the eye is tapped again, so no script screen the game reports as a cutscene can leave the player without controls
    private boolean cutsceneOverride;
    // the eye hid everything but itself
    private boolean userHidden;

    // a dark notice at the bottom (a pack that is off)
    private String toastText;
    private long toastUntil;

    /** The shortest press the game is sure to see: two frames at 15 fps. */
    private static final long MIN_PRESS_MS = 140;
    /** How long a CLEO pad combo (L1+L2) is held: skin_o reads both pressed, then waits for L2 to go. */
    static final long PAD_COMBO_MS = 400;

    // what is on the screen now, built by rebuildControls() from the context
    private final List<Control> controls = new ArrayList<Control>();
    private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint border = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint labelPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint symbolPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    // the movement stick: it appears where the thumb lands, inside its half of the screen
    private float stickX, stickY, stickRadius, knobX, knobY;
    private float stickHomeX, stickHomeY;
    private float stickOriginX, stickOriginY;
    // v1.0.0 (v44): the stick is the left half's, always (its slot can't be moved: HudLayoutManager.layout)
    private static final boolean stickOnRight = false;
    private int stickPointer = -1;
    // Phase 7I: the left stick hides while no thumb is on it and fades out where the thumb left it (StickFade)
    private final StickFade stickFade = new StickFade();
    private int leftAxisX, leftAxisY;
    private final boolean[] directionHeld = new boolean[4];

    // the camera: a drag anywhere in the look half of the screen, with nothing drawn
    // over the view. The distance dragged each frame is sent to the game as relative
    // mouse motion, the way the PC's mouse turns the third-person camera.
    private float lookLastX, lookLastY, lookAccX, lookAccY;
    // the fraction of a mouse count left over from the last frame, so a slow drag
    // still adds up to whole counts instead of being rounded away
    private float mouseRemX, mouseRemY;
    private int lookPointer = -1;
    private float cueOriginX, cueOriginY;
    private boolean poolActive() { return (nativeState.caps & InputContract.CAP_POOL) != 0; }
    private int rightAxisX, rightAxisY;
    private boolean lookTicking;

    private int leftTrigger = TRIGGER_RELEASED, rightTrigger = TRIGGER_RELEASED;

    // the game's state (the 0x8001 message's bits)
    private boolean inVehicle;     // 1
    private boolean frontend;      // 2
    private boolean mapScreen;     // 4
    private boolean conversation;  // 8: a yes/no answer (the pad's D-pad right/left)
    private boolean inSettings;    // 128: a settings screen of the menus
    private boolean hasFirearm;    // 256: the attack button is a bullet, not a fist
    private boolean inAircraft;    // 512
    private boolean onBicycle;     // 1024
    private boolean nearVehicle;   // 2048: Phase 7G, on foot with a vehicle in reach (GTA Mobile's Enter)
    private boolean phoneActive;   // 4096: Phase 7G, the phone rings or a call is on (GTA Mobile's phone)
    private boolean dyomCam;       // 8192: v1.0.0 (v41), DYOM's camera / placing screen (GTA Mobile's DYOM_CAM)
    private boolean dyomTyping;    // 16384: v1.0.0 (v41), DYOM takes a text (the keyboard's Y / N only type)
    private boolean psMinigame;    // 32768: v1.0.1, a rhythm / button minigame (HudLayoutManager.PS_MINIGAME)
    // v1.0.0 (v41): DYOM_CAM's pad (DyomCamControls): whether the set is up, NAIK / TURUN held, the stick's own axes,
    // the drag's stick, and the Circle / Square it holds now
    private boolean dyomCamOn, dyomUp, dyomDown, dyomCircle, dyomSquare;
    private int stickAxisX, stickAxisY;
    private final DyomCamControls dyomDrag = new DyomCamControls();

    // a physical gamepad (GamepadMonitor): with auto-hide on the controls step aside until a tap
    private boolean autoHide = true;
    private boolean gamepadConnected;
    private boolean gamepadHidden, fadingOut;

    // a tap that may be the minimap's waypoint: where it landed and when
    private int tapPointer = -1;
    private float tapDownX, tapDownY;
    private long tapDownTime;

    // ---- the game's own menus (title, pause, map): a finger, not the pad ----
    // menu_touch.h's actions for nativeMenuPointer
    static final int MENU_HOVER = 0, MENU_DRAG_BEGIN = 1, MENU_CLICK = 2, MENU_RELEASE = 3, MENU_CANCEL = 4;
    /** The map's own row (its legend and keys) starts here: 388 of the map screen's 448 (MAP_WINDOW_BOTTOM). */
    static final float MAP_ROW_TOP = 388f / 448f;
    // the launcher's on-screen controls switch: off leaves only the menus' touch (a physical pad plays)
    private boolean padEnabled = true;
    // not in play yet (the start-up, the splash, the intro videos, a loading screen): the overlay draws nothing and a
    // tap is ENTER, which skips a video. True until the game's first state message, so nothing flashes before it
    private boolean notInPlay = true;
    private int skipPointer = -1;
    // the finger on a menu: where it landed, and whether it became a sideways drag (a slider)
    private int menuPointer = -1;
    private float menuDownX, menuDownY;
    private boolean menuDragging, menuMoved;
    // the map: one finger pans, two pinch
    private int mapPointerA = -1, mapPointerB = -1;
    private float mapLastAX, mapLastAY, mapLastBX, mapLastBY;

    /** Phase 7E: the HUD style the game draws (before the view is laid out). */
    void setHudAndroid(boolean android) {
        hudAndroid = android;
        requestLayout();
    }

    /** Phase 7E: whether the dock shows the keyboard (DYOM) button (before the view is laid out). */
    void setKeyboardButton(boolean shown) {
        keyboardButton = shown;
        requestLayout();
    }

    public TouchControlsView(Context context, float scale, float opacity, float lookSensitivity,
                             boolean invertLookX, boolean invertLookY) {
        super(context);
        prefs = context.getSharedPreferences(LauncherSettings.PREFS, Context.MODE_PRIVATE);
        mobile = !LauncherSettings.CLASSIC.equals(prefs.getString(LauncherSettings.STYLE, LauncherSettings.MOBILE));
        steeringButtons = LauncherSettings.BUTTONS.equals(prefs.getString(LauncherSettings.STEER, LauncherSettings.ANALOG));
        atlas = mobile ? new TouchIconAtlas(context) : null;
        this.scale = scale;
        this.opacity = opacity;
        this.lookSensitivity = lookSensitivity;
        this.invertLookX = invertLookX;
        this.invertLookY = invertLookY;
        this.density = Math.max(1f, context.getResources().getDisplayMetrics().density);

        setClickable(true);
        setFocusable(false);

        labelPaint.setTextAlign(Paint.Align.CENTER);
        labelPaint.setTypeface(Typeface.DEFAULT_BOLD);

        cheatMenu = new GtaMenu(menuHost(), "CHEAT MENU", " — GTA IND");
        GtaMenu.fillCheats(cheatMenu, CHEATS);
        cheatMenu.place.load(prefs.getString(LauncherSettings.KEY_PLACE_CHEAT, null));
        sniperToggle.setEnabled(prefs.getBoolean(LauncherSettings.KEY_TOGGLE_SNIPER_SCOPE, false));
    }

    // ---- v1.0.4 (v54): Toggle Scope Sniper ----------------------------------------------------------------------

    /** The aim button's R1, the pad's and the scripts' together, as press() sends it. */
    private final SniperScopeToggle sniperToggle = new SniperScopeToggle(new SniperScopeToggle.Sink() {
        @Override
        public void aim(boolean down) {
            nativePadButton(PAD_RIGHT_SHOULDER, down);
            // v1.1.0 (56) P06: its own source (pad_owner.h): the overlay's next ACTION_DOWN no longer lets it go
            nativeScriptPadOwner(InputContract.OWNER_SNIPER, ModControls.R1, down);
            invalidate();
        }

        @Override
        public void reassertScript() {
            nativeScriptPadOwner(InputContract.OWNER_SNIPER, ModControls.R1, true);
        }
    });

    /** The pointer press() is pressing for (pointerDown sets it), -1 for none. */
    private int pressPointer = -1;

    private final Runnable sniperTick = new Runnable() {
        @Override
        public void run() {
            long now = SystemClock.uptimeMillis();
            if (sniperToggle.tick(now))
                postDelayed(this, Math.max(1, sniperToggle.tickDelay(now)));
            invalidate();
        }
    };

    /** The launcher's Toggle Scope Sniper (LIVE from PENGATURAN LAUNCHER). Off while latched lets go at once. */
    public void setSniperToggleEnabled(boolean on) {
        sniperToggle.setEnabled(on);
        invalidate();
    }

    boolean sniperScopeLatched() {
        return sniperToggle.latched();
    }

    private boolean isAimButton(Control c) {
        return c.padButton == PAD_RIGHT_SHOULDER && HudLayoutManager.R1.equals(c.id);
    }

    private void sniperState(int state) {
        long now = SystemClock.uptimeMillis();
        boolean wasLatched = sniperToggle.latched();
        removeCallbacks(sniperTick);
        if (sniperToggle.onState(state, now))
            postDelayed(sniperTick, Math.max(1, sniperToggle.tickDelay(now)));
        if (wasLatched != sniperToggle.latched())
            invalidate();
        scopeShown = (state & SniperScopeToggle.SNIPER_SCOPE_BIT) != 0;
        syncLuaSuspend();
    }

    /**
     * v1.1.0 (55) P10: why the Lua buttons are not shown now (LuaTouchButtons.SUSPEND_*): hidden controls, a cutscene,
     * the game's menus or a CHEAT / CLEO menu, the sniper scope. Native releases every held button when one starts.
     */
    int luaSuspendMask() {
        int mask = 0;
        if (userHidden || gamepadHidden || !padEnabled || notInPlay)
            mask |= LuaTouchButtons.SUSPEND_HIDDEN;
        if (cutscene)
            mask |= LuaTouchButtons.SUSPEND_CUTSCENE;
        if (frontend || openMenu() != null)
            mask |= LuaTouchButtons.SUSPEND_MENU;
        if (scopeShown || sniperToggle.latched())
            mask |= LuaTouchButtons.SUSPEND_SCOPE;
        return mask;
    }

    /** sent only when it changed; a suspension lets go of this side's fingers too */
    private void syncLuaSuspend() {
        int mask = luaSuspendMask();
        if (mask == luaSuspendSent)
            return;
        luaSuspendSent = mask;
        if (mask != 0)
            luaButtons.releaseAll();
        GameActivity.luaTouchSuspend(mask);
    }

    /** GameActivity: native's buttons changed (moonloader.cpp's snapshot) */
    void loadLuaButtons(String snapshot) {
        luaButtons.load(snapshot);
        invalidate();
    }

    boolean luaButtonsShown() {
        return !luaButtons.empty() && luaSuspendMask() == 0;
    }

    private void drawLuaButtons(Canvas canvas) {
        int w = getWidth(), h = getHeight();
        final float oldSize = labelPaint.getTextSize();
        final int oldLabel = labelPaint.getColor(), oldFill = fill.getColor(), oldBorder = border.getColor();
        for (LuaTouchButtons.Button b : luaButtons.buttons()) {
            if (b.area)
                continue;  // a gtaind.ui window draws itself (moon_ui.lua); only its touch area is here
            float l = b.x * w, t = b.y * h, r = (b.x + b.w) * w, btm = (b.y + b.h) * h;
            int a = (int) (b.opacity * 255f);
            fill.setColor(((a * 0x8C / 255) << 24) | (b.toggle && b.on ? 0x2E7D32 : 0x101418));
            float radius = Math.min(r - l, btm - t) * 0.22f;
            canvas.drawRoundRect(l, t, r, btm, radius, radius, fill);
            border.setColor((a << 24) | (b.toggle && b.on ? 0x7FD68C : 0xFFFFFF));
            canvas.drawRoundRect(l, t, r, btm, radius, radius, border);
            String text = LuaTouchButtons.shownLabel(b);
            if (!text.isEmpty()) {
                labelPaint.setColor((a << 24) | 0xFFFFFF);
                labelPaint.setTextSize(Math.min((btm - t) * 0.36f, (r - l) * 0.9f / Math.max(3, text.length()) * 1.6f));
                canvas.drawText(text, (l + r) / 2f, (t + btm) / 2f - (labelPaint.descent() + labelPaint.ascent()) / 2f,
                        labelPaint);
            }
        }
        labelPaint.setTextSize(oldSize);
        labelPaint.setColor(oldLabel);
        fill.setColor(oldFill);
        border.setColor(oldBorder);
        restoreLabelPaint();
    }

    /**
     * v1.0.0: the display cutout's safe insets (fractions of the view: left, right, top, bottom). The pad's slots
     * keep clear of them and the panels' headers stay inside; all zero (no notch) leaves the layout as it was.
     */
    void setSafeInsets(float[] fractions) {
        boolean same = true;
        for (int i = 0; i < 4; i++) {
            float v = fractions != null && fractions.length > i ? Math.max(0f, Math.min(0.25f, fractions[i])) : 0f;
            same &= safeInsets[i] == v;
            safeInsets[i] = v;
        }
        if (same)
            return;
        cheatMenu.setSafeInsets(safeInsets);
        if (cleoMenu != null)
            cleoMenu.setSafeInsets(safeInsets);
        if (toolbar != null)
            toolbar.setSafeInsets(safeInsets);
        if (floating != null)
            floating.setSafeInsets(safeInsets);
        rebuildControls();
    }

    float[] safeInsets() {
        return safeInsets.clone();
    }

    /**
     * v1.0.0: the in-game settings' live part: the controls' size, opacity, the camera's sensitivity and inversion,
     * the style (GTA Mobile or classic) and the steering. The look also goes to the physical mouse (the caller).
     * v1.0.0 (v43): and the HUD style (Gaya HUD): the pad's slots and the radar's safe zone are laid out again for it
     * at once (rebuildControls below), so nothing lands on the radar's new corner.
     */
    void applyLiveSettings(float scale, float opacity, float lookSensitivity, boolean invertX, boolean invertY,
                           boolean mobileStyle, boolean buttons, boolean androidHud) {
        releaseAll();
        this.hudAndroid = androidHud;
        this.scale = scale;
        this.opacity = opacity;
        this.lookSensitivity = lookSensitivity;
        this.invertLookX = invertX;
        this.invertLookY = invertY;
        if (mobileStyle && atlas == null)
            atlas = new TouchIconAtlas(getContext());
        this.mobile = mobileStyle;
        this.steeringButtons = buttons;
        if (toolbar != null)
            toolbar.setScale(scale);
        if (floating != null)
            floating.style(prefs.getString("float_form","pill"), prefs.getInt("float_percent",100), scale);
        cheatMenu.setSize(getWidth(), getHeight(), scale);
        if (cleoMenu != null)
            cleoMenu.setSize(getWidth(), getHeight(), scale);
        rebuildControls();
    }

    /** v1.0.0: the keyboard panel's mode (v1.1.0: KB_QWERTY or KB_EXT, KeyboardModes), live. */
    void setKeyboardMode(String mode) {
        if (toolbar != null)
            toolbar.setKeyboardMode(mode);
        invalidate();
    }

    /** What a row of the CHEAT or CLEO menu does. */
    private GtaMenu.Host menuHost() {
        return new GtaMenu.Host() {
            @Override
            public void run(GtaMenu.Item item) {
                runMenuItem(item);
            }

            @Override
            public void hold(GtaMenu.Item item, boolean down) {
                for (int vk : item.keys) {
                    if (down)
                        GameActivity.nativePulseKeyCombo(new int[]{vk}, ModToolbar.PULSE_FRAMES);
                    GameActivity.nativeSetVirtualKey(vk, down);
                }
                invalidate();
            }

            @Override
            public void packOff(GtaMenu.Item item) {
                showToast(GtaMenu.packOffMessage(item.pack));
            }

            @Override
            public void closed() {
                invalidate();
            }

            @Override
            public void placementChanged(GtaMenu menu) {
                String key = menu == cheatMenu ? LauncherSettings.KEY_PLACE_CHEAT : LauncherSettings.KEY_PLACE_CLEO;
                prefs.edit().putString(key, menu.place.save()).apply();
                HudBackup.saveSoon(getContext());  // v1.0.3: hud_layout.ini
                invalidate();
            }

            @Override
            public void openSettings() {
                closeMenus();
                if (getContext() instanceof GameActivity)
                    ((GameActivity) getContext()).showInGameSettings(true);
            }
        };
    }

    private void runMenuItem(GtaMenu.Item item) {
        switch (item.kind) {
            case GtaMenu.SKIN:
            case GtaMenu.WEATHER:
            case GtaMenu.TIME:
                closeMenus();
                if (getContext() instanceof GameActivity)
                    ((GameActivity) getContext()).showWorldPicker(item.kind);
                break;
            case GtaMenu.CHEAT:
                // the menu stays: several cheats can go in a row, each row says AKTIF for a moment
                nativeCheat(item.word);
                GtaMenu open = openMenu();
                if (open != null) {
                    open.flash(item, SystemClock.uptimeMillis());
                    postDelayed(this::invalidate, 1900);
                }
                break;
            case GtaMenu.KEYS:
                // the script's own menu or action comes up: the panel goes first
                closeMenus();
                GameActivity.nativePulseKeyCombo(item.keys, pulseFrames(item.label));
                break;
            case GtaMenu.PADS:
                closeMenus();
                final int[] pads = item.pads;
                for (int pad : pads)
                    scriptPad(pad, true);
                postDelayed(() -> {
                    for (int pad : pads)
                        scriptPad(pad, false);
                }, PAD_COMBO_MS);
                break;
            case GtaMenu.TYPE_CODE:
                closeMenus();
                showCheatCodeEntry();
                break;
            case GtaMenu.ADAPTER:
                // v1.1.0 (56) P10: queued natively for the game thread; the menu stays for several taps
                try {
                    GameActivity.nativeAdapterCommand(Integer.parseInt(item.word));
                    GtaMenu shown = openMenu();
                    if (shown != null) {
                        shown.flash(item, SystemClock.uptimeMillis());
                        postDelayed(this::invalidate, 1900);
                    }
                } catch (UnsatisfiedLinkError | NumberFormatException ignored) {
                }
                break;
            case GtaMenu.ADD_SHORTCUT:
                // v1.1.0 (56) P03: the AUTO tab's [+]
                closeMenus();
                if (toolbarHost != null)
                    toolbarHost.addShortcut(item.word, "");
                break;
            case GtaMenu.TOGGLE:
                // v1.0.0: the Madara jump (salto.cs), for this session only: off again at the next start
                if (GtaMenu.MADARA_LABEL.equals(item.label)) {
                    boolean on = !item.on;
                    try {
                        GameActivity.nativeSetMadaraJump(on);
                        item.on = GameActivity.nativeGetMadaraJump();
                    } catch (UnsatisfiedLinkError e) {
                        item.on = false;
                    }
                    showToast(item.on ? "Madara Loncat Tinggi AKTIF (sampai game ditutup)"
                            : "Madara Loncat Tinggi MATI");
                }
                break;
            default:
                break;
        }
        invalidate();
    }

    /** A shortcut held for a time ("Abort mission (hold 3 s)") is pulsed that long; others 8 frames. */
    static int pulseFrames(String label) {
        java.util.regex.Matcher m = java.util.regex.Pattern.compile("hold (\\d+) ?s").matcher(label.toLowerCase());
        if (m.find())
            return Math.min(600, Integer.parseInt(m.group(1)) * 45);
        // v1.0.3: a menu row's key has no finger to hold it: the frames it always had (ModToolbar's taps are timed)
        return ModToolbar.MENU_PULSE_FRAMES;
    }

    private GtaMenu openMenu() {
        if (cheatMenu.isOpen())
            return cheatMenu;
        if (cleoMenu != null && cleoMenu.isOpen())
            return cleoMenu;
        return null;
    }

    private void openGtaMenu(GtaMenu menu) {
        closeMenus();
        // everything the pad and the toolbar hold goes before the menu takes the screen
        releaseAll();
        if (getContext() instanceof GameActivity) ((GameActivity)getContext()).releaseMouse();
        menu.setSize(getWidth(), getHeight(), scale);
        menu.open(0);
        invalidate();
    }

    private void closeMenus() {
        cheatMenu.close();
        if (cleoMenu != null)
            cleoMenu.close();
    }

    /** The CLEO pill: the menu is built again from controls_cleo.ini and the packs that are on now. */
    void openCleoMenu() {
        if (toolbarHost == null || frontend)
            return;
        if (cleoMenu == null)
            cleoMenu = new GtaMenu(menuHost(), "CLEO MENU", " \u2014 GTA IND");
        if (!cleoMenuPlaced) {
            cleoMenu.place.load(prefs.getString(LauncherSettings.KEY_PLACE_CLEO, null));
            cleoMenu.setSafeInsets(safeInsets);
            cleoMenu.setSettingsButton(getContext() instanceof GameActivity);
            cleoMenuPlaced = true;
        }
        Set<String> offPacks = new HashSet<String>();
        ModControls.Config config = toolbarHost.shortcuts(offPacks);
        GtaMenu.fillCleo(cleoMenu, config, offPacks, toolbarHost.cleoExtras(config, offPacks));
        openGtaMenu(cleoMenu);
        if (!config.errors.isEmpty())
            showToast(ModControls.FILE + ": " + config.errors.size() + " baris tidak dikenal ("
                    + config.errors.get(0) + ")");
    }

    void showToast(String text) {
        toastText = text;
        toastUntil = SystemClock.uptimeMillis() + 2500;
        invalidate();
        postDelayed(this::invalidate, 2600);
    }

    /** Adds the keyboard toolbar; host takes the keys, pad() brings pad buttons back here. */
    void setToolbar(ModToolbar.Host host) {
        toolbarHost = host;
        toolbar = new ModToolbar(host, scale);
        // v1.0.0: the last layout and place, clear of a notch (v1.1.0: QWERTY or NUM/FN; a saved RINGKAS is QWERTY)
        toolbar.setKeyboardMode(KeyboardModes.normalize(prefs.getString(LauncherSettings.KEY_KB_MODE, null)));
        toolbar.place.load(prefs.getString(LauncherSettings.KEY_PLACE_KEYBOARD, null));
        toolbar.setSafeInsets(safeInsets);
        toolbar.setDyomTyping(dyomTyping);
        toolbar.setSize(getWidth(), getHeight());
        // v1.0.3: the floating shortcuts, saved in the prefs and hud_layout.ini (HudBackup)
        floating = new FloatingShortcutOverlay(host, new FloatingShortcutOverlay.Listener() {
            @Override
            public void shortcutsChanged(List<FloatingShortcut> list) {
                prefs.edit().putString(HudBackupStore.KEY_FLOATING, FloatingShortcut.encodeList(list)).apply();
                // v1.1.0 (55) P03: a backup that cannot be written (too large, storage) says so; the old one stays whole
                HudBackup.saveSoon(getContext(), () -> showToast(
                        "Cadangan HUD/shortcut (hud_layout.ini) gagal disimpan; cadangan lama tetap utuh"));
                invalidate();
            }

            @Override
            public void toast(String text) {
                showToast(text);
            }
        });
        floating.style(prefs.getString("float_form","pill"), prefs.getInt("float_percent",100), scale);
        floating.setSafeInsets(safeInsets);
        floating.setDyomTyping(dyomTyping);
        loadFloating();
        floating.setSize(getWidth(), getHeight());
        // the dock's CLEO and keyboard buttons need it
        rebuildControls();
    }

    /**
     * Phase 7H: an SDL pad button as the scripts number it (00E1, ModControls), or -1. Every touch pad button is
     * written into the pad state too (Pad.cpp), as the shoulders were: skin_o.cs's skin screen tests Cross, Circle,
     * Square, Triangle, L3 and R3 itself, and a PC gta_sa.set binds no joypad button. SDL's A, B, X and Y are the
     * game's Cross, Circle, Square and Triangle (its JOYBUTTON 2, 1, 3 and 4).
     */
    static int scriptButtonOf(int sdlPad) {
        switch (sdlPad) {
            case PAD_A: return ModControls.CROSS;
            case PAD_B: return ModControls.CIRCLE;
            case PAD_X: return ModControls.SQUARE;
            case PAD_Y: return ModControls.TRIANGLE;
            case PAD_LEFT_STICK: return ModControls.L3;
            case PAD_RIGHT_STICK: return ModControls.R3;
            case PAD_LEFT_SHOULDER: return ModControls.L1;
            case PAD_RIGHT_SHOULDER: return ModControls.R1;
            case PAD_DPAD_UP: return ModControls.DPAD_UP;
            case PAD_DPAD_DOWN: return ModControls.DPAD_DOWN;
            case PAD_DPAD_LEFT: return ModControls.DPAD_LEFT;
            case PAD_DPAD_RIGHT: return ModControls.DPAD_RIGHT;
            default: return -1;
        }
    }

    /** A pad button by the scripts' number (ModControls), for the toolbar. */
    void scriptPad(int button, boolean down) {
        scriptPad(InputContract.OWNER_OVERLAY, button, down);
    }

    /**
     * v1.1.0 (56) P06: the same for a source of its own (InputContract.OWNER_*, pad_owner.h): the scripts' pad state
     * holds the button for that source alone, so another source letting go leaves it held.
     */
    void scriptPad(int owner, int button, boolean down) {
        if ((button >= ModControls.L1 && button <= ModControls.DPAD_RIGHT) ||
                (button >= ModControls.SQUARE && button <= ModControls.R3))
            nativeScriptPadOwner(owner, button, down);
        switch (button) {
            case ModControls.L2:
                setAxis(AXIS_TRIGGER_LEFT, down ? TRIGGER_PRESSED : TRIGGER_RELEASED);
                return;
            case ModControls.R2:
                setAxis(AXIS_TRIGGER_RIGHT, down ? TRIGGER_PRESSED : TRIGGER_RELEASED);
                return;
            case ModControls.L1: nativePadButton(PAD_LEFT_SHOULDER, down); return;
            case ModControls.R1: nativePadButton(PAD_RIGHT_SHOULDER, down); return;
            case ModControls.DPAD_UP: nativePadButton(PAD_DPAD_UP, down); return;
            case ModControls.DPAD_DOWN: nativePadButton(PAD_DPAD_DOWN, down); return;
            case ModControls.DPAD_LEFT: nativePadButton(PAD_DPAD_LEFT, down); return;
            case ModControls.DPAD_RIGHT: nativePadButton(PAD_DPAD_RIGHT, down); return;
            case ModControls.SQUARE: nativePadButton(PAD_X, down); return;
            case ModControls.TRIANGLE: nativePadButton(PAD_Y, down); return;
            case ModControls.CROSS: nativePadButton(PAD_A, down); return;
            case ModControls.CIRCLE: nativePadButton(PAD_B, down); return;
            case ModControls.L3: nativePadButton(PAD_LEFT_STICK, down); return;
            case ModControls.R3: nativePadButton(PAD_RIGHT_STICK, down); return;
            default:
                break;
        }
    }

    /** The mission pack that runs, 0 for the game itself: it marks the DYOM pill. */
    void setMissionPack(int id) {
        if (toolbar != null) {
            toolbar.setMissionPack(id);
            invalidate();
        }
    }

    void cheat(String word) {
        nativeCheat(word);
    }

    // ---- cheats ----------------------------------------------------------

    /* PC's cheat codes, grouped for the panel: the texts tools/cheat-keys.py hashes
     * (src/Game/Control/CheatKeys.h). The native side types the code into the game's own
     * cheat string, so the game shows its usual "cheat activated" message and counts the
     * stat, exactly as if the letters had come from a keyboard. */
    private static final String[] CHEAT_GROUPS = {
            "Vehicles", "Weapons & health", "Money, stats & wanted",
            "Player", "World & weather", "People & cars",
    };

    private static final String[][] CHEATS = {
            // Vehicles
            {"Rhino tank", "TIMETOKICKASS", "0"},
            {"Hotring Racer", "OLDSPEEDDEMON", "0"},
            {"Bloodring Banger", "NOTFORPUBLICROADS", "0"},
            {"Rancher", "JUSTTRYANDSTOPME", "0"},
            {"Hearse", "WHERESTHEFUNERAL", "0"},
            {"Lovefist limo", "CELEBRITYSTATUS", "0"},
            {"Trashmaster", "TRUEGRIME", "0"},
            {"Golf cart", "18HOLES", "0"},
            {"Hydra", "JUMPJET", "0"},
            {"Vortex", "IWANTTOHOVER", "0"},
            {"Hunter", "OHDUDE", "0"},
            {"Quad", "FOURWHEELFUN", "0"},
            {"Tanker", "HITTHEROADJACK", "0"},
            {"Dozer", "ITSALLBULL", "0"},
            {"Stunt plane", "FLYINGTOSTUNT", "0"},
            {"Monster truck", "MONSTERMASH", "0"},
            // Weapons & health
            {"Weapons set 1", "THUGSARMOURY", "1"},
            {"Weapons set 2", "PROFESSIONALSKIT", "1"},
            {"Weapons set 3", "NUTTERSTOYS", "1"},
            {"Suicide", "GOODBYECRUELWORLD", "1"},
            {"Bulletproof CJ", "NOONECANHURTME", "1"},
            {"Super punch", "STINGLIKEABEE", "1"},
            {"Adrenaline", "TAKEACHILLPILL", "1"},
            {"Infinite ammo", "FULLCLIP", "1"},
            // Money, stats & wanted
            {"Money, health & armour", "INEEDSOMEHELP", "2"},
            {"Raise wanted level", "TURNUPTHEHEAT", "2"},
            {"Lower wanted level", "TURNDOWNTHEHEAT", "2"},
            {"Make CJ fat", "WHOATEALLTHEPIES", "2"},
            {"Max muscle", "BUFFMEUP", "2"},
            {"Min muscle & fat", "LEANANDMEAN", "2"},
            {"No wanted level", "IDOASIPLEASE", "2"},
            {"Six-star wanted level", "BRINGITON", "2"},
            {"No hunger", "IAMNEVERHUNGRY", "2"},
            {"Max respect", "WORSHIPME", "2"},
            {"Max sex appeal", "HELLOLADIES", "2"},
            {"Max stamina", "ICANGOALLNIGHT", "2"},
            {"Max weapon skills", "PROFESSIONALKILLER", "2"},
            {"Max vehicle skills", "NATURALTALENT", "2"},
            // Player
            {"Mega jump", "CJPHONEHOME", "3"},
            {"High jump", "KANGAROO", "3"},
            {"Infinite lung capacity", "MANFROMATLANTIS", "3"},
            {"Parachute", "LETSGOBASEJUMPING", "3"},
            {"Jetpack", "ROCKETMAN", "3"},
            {"Drive-by anywhere", "IWANNADRIVEBY", "3"},
            // World & weather
            {"Sunny weather", "PLEASANTLYWARM", "4"},
            {"Extra sunny weather", "TOODAMNHOT", "4"},
            {"Cloudy weather", "DULLDULLDAY", "4"},
            {"Rainy weather", "STAYINANDWATCHTV", "4"},
            {"Foggy weather", "CANTSEEWHEREIMGOING", "4"},
            {"Fast weather cycle", "TIMEJUSTFLIESBY", "4"},
            {"Fast time", "SPEEDITUP", "4"},
            {"Slow time", "SLOWITDOWN", "4"},
            {"Chaos mode", "ROUGHNEIGHBOURHOOD", "4"},
            {"Everyone attacks you", "STOPPICKINGONME", "4"},
            {"Everyone armed", "SURROUNDEDBYNUTTERS", "4"},
            {"Green lights everywhere", "DONTTRYANDSTOPME", "4"},
            {"Always midnight", "NIGHTPROWLER", "4"},
            {"Dusk", "DONTBRINGONTHENIGHT", "4"},
            {"Storm", "SCOTTISHSUMMER", "4"},
            {"Sandstorm", "SANDINMYEARS", "4"},
            {"Riot", "STATEOFEMERGENCY", "4"},
            {"Funhouse peds", "CRAZYTOWN", "4"},
            {"Empty streets", "GHOSTTOWN", "4"},
            // People & cars
            {"Cars explode", "ALLCARSGOBOOM", "5"},
            {"Invisible cars", "WHEELSONLYPLEASE", "5"},
            {"Perfect handling", "STICKLIKEGLUE", "5"},
            {"Aggressive drivers", "ALLDRIVERSARECRIMINALS", "5"},
            {"Pink cars", "PINKISTHENEWCOOL", "5"},
            {"Black cars", "SOLONGASITSBLACK", "5"},
            {"Flying boats", "FLYINGFISH", "5"},
            {"Elvis everywhere", "BLUESUEDESHOES", "5"},
            {"Clown peds", "ATTACKOFTHEVILLAGEPEOPLE", "5"},
            {"Beach party", "LIFESABEACH", "5"},
            {"Gang members everywhere", "ONLYHOMIESALLOWED", "5"},
            {"Rival gangs everywhere", "BETTERSTAYINDOORS", "5"},
            {"Ninja peds", "NINJATOWN", "5"},
            {"Love conquers all", "LOVECONQUERSALL", "5"},
            {"Cheap cars", "EVERYONEISPOOR", "5"},
            {"Fast cars", "EVERYONEISRICH", "5"},
            {"Flying cars", "CHITTYCHITTYBANGBANG", "5"},
            {"Cars die on touch", "TOUCHMYCARYOUDIE", "5"},
            {"Nitro", "SPEEDFREAK", "5"},
            {"Bouncy cars", "BUBBLECARS", "5"},
            {"Countryside invasion", "HICKSVILLE", "5"},
            {"Recruit anyone (pistol)", "WANNABEINMYGANG", "5"},
            {"Recruit anyone (AK47)", "NOONECANSTOPUS", "5"},
            {"Recruit anyone (rockets)", "ROCKETMAYHEM", "5"},
    };

    private static int cheatCount(int group) {
        int count = 0;
        for (String[] cheat : CHEATS) {
            if (Integer.parseInt(cheat[2]) == group)
                count++;
        }
        return count;
    }

    private void showCheatCodeEntry() {
        // v1.0.0: the game's activity shows it, with the game told a dialog is typing (so the focus change is no
        // pause) and Back kept from the game for a moment after it closes
        if (getContext() instanceof GameActivity) {
            ((GameActivity) getContext()).showCheatEntry();
            return;
        }
        GtaDialog dialog = new GtaDialog(getContext(), "Ketik Kode Cheat");
        dialog.message("Kode cheat PC San Andreas, misalnya INEEDSOMEHELP. Game mengetiknya untuk kamu "
                + "dan menampilkan pesan cheat seperti biasa.");
        final EditText input = dialog.input("INEEDSOMEHELP", GtaDialog.CODE_INPUT);
        dialog.button("Batal", false, null);
        dialog.button("Masukkan", true, () -> nativeCheat(input.getText().toString()));
        dialog.show(true);
        input.requestFocus();
    }

    private static native void nativePadAxis(int axis, int value);

    private static native void nativePadButton(int button, boolean down);

    /** A cheat code, typed into the game as if it came from the keyboard. */
    private static native void nativeCheat(String code);

    /** v1.0.0: nativeCheat for GameActivity's cheat entry. */
    static void typeCheat(String code) {
        nativeCheat(code);
    }

    /**
     * A shoulder button straight into the pad state CLEO reads (4 L1, 5 L2, 6 R1, 7 R2; -1 lets all
     * go), whatever gta_sa.set binds the joypad's buttons to (src/Game/Core/Pad.cpp).
     */
    private static native void nativeScriptPad(int button, boolean down);

    /** v1.1.0 (56) P06: a source's pad button (pad_owner.h); button -1 lets the source go, owner -1 every source. */
    private static native void nativeScriptPadOwner(int owner, int button, boolean down);

    /** v1.1.0 (56) P06/P07: a contextual action held (native_actions.h); action -1 lets every one go. */
    static native void nativeAction(int action, boolean down);

    /** A tap on the minimap: 0 to 1 across the screen, placed by the game. */
    private static native void nativeRadarTap(float x, float y);

    /** A tap on the map screen: 0 to 1 across the screen; the waypoint goes there, or a tap on it clears it. */
    private static native void nativeMapTap(float x, float y);

    /** A finger on the game's menus (MENU_HOVER ... MENU_CANCEL), 0 to 1 across the screen. */
    private static native void nativeMenuPointer(int action, float x, float y);

    /**
     * The map screen's pan (dx, dy: 0 to 1 view fractions the finger moved) and pinch (zoom: the span's ratio, 1 for
     * none, around cx, cy).
     */
    private static native void nativeMapGesture(float dx, float dy, float zoom, float cx, float cy);

    @Override
    protected void onSizeChanged(int w, int h, int oldw, int oldh) {
        super.onSizeChanged(w, h, oldw, oldh);
        if (toolbar != null)
            toolbar.setSize(w, h);
        if (floating != null)
            floating.setSize(w, h);
        luaButtons.setSize(w, h);
        cheatMenu.setSize(w, h, scale);
        if (cleoMenu != null)
            cleoMenu.setSize(w, h, scale);
        rebuildControls();
    }

    /** What the right-hand arc shows now. */
    /** A cutscene the overlay steps aside for: not while the eye brought the controls back (v1.0.0). */
    boolean cutsceneShown() {
        return cutscene && !cutsceneOverride;
    }

    int playContext() {
        if (cutsceneShown())
            return HudLayoutManager.CUTSCENE;
        // v1.0.0 (v41): DYOM's camera screen (its script holds the pad too: bit 16) has its own set
        if (mobile && dyomCam) return HudLayoutManager.DYOM_CAM;
        // v1.0.1: the PS controller for the Lowrider / dance beat and the button minigames, in both styles (Classic PS
        // Pad's L3 and R3 sit where LD_BEAT's ring is)
        if (mobile && (nativeState.caps & InputContract.CAP_CRANE) != 0) return HudLayoutManager.FOOT;
        if (psMinigame) return HudLayoutManager.PS_MINIGAME;
        if (mobile && (scriptMenu || conversation)) return HudLayoutManager.DPAD;
        if (inAircraft)
            return HudLayoutManager.AIR;
        if (onBicycle)
            return HudLayoutManager.BIKE;
        if (inVehicle)
            return HudLayoutManager.VEHICLE;
        return HudLayoutManager.FOOT;
    }

    /** The settings screens' arrows and ENTER are drawn and pressed. */
    private boolean settingsNavShown() {
        return frontend && inSettings && padEnabled && !gamepadHidden;
    }

    /**
     * The controls for the screen as it is now: the PS pad (or the cutscene's eye and SKIP), a settings screen's
     * keys; none on other menu screens or before play. A button
     * held through the change keeps its finger if the new set has it too; any other is let go.
     */
    void rebuildControls() {
        if (rebuildBatch > 0) {
            rebuildPending = true;
            return;
        }
        rebuildCount++;
        int w = getWidth(), h = getHeight();
        // v1.0.0 (v41): out of DYOM_CAM, everything it held lets go (Circle, Square, the stick)
        boolean camNow = !frontend && !notInPlay && playContext() == HudLayoutManager.DYOM_CAM;
        if (dyomCamOn && !camNow) {
            dyomCamOn = false;
            releaseDyomCam();
        }
        if (stickPointer != -1 && !stickShown()) releaseStick();
        List<Control> next = new ArrayList<Control>();
        if (w > 0 && h > 0) {
            if (frontend) {
                if (inSettings)
                    addSlots(next, HudLayoutManager.SETTINGS, w, h);
            } else if (!notInPlay) {
                addSlots(next, playContext(), w, h);
            }
        }
        if (floating != null && w>0 && h>0 && !frontend && !notInPlay)
            floating.reserveHud(next,hudAndroid,playContext(),stickHomeX,stickHomeY,stickShown()?stickRadius:0f);
        for (Control old : controls) {
            if (old.pointerId == -1 && !old.pressed)
                continue;
            Control same = null;
            for (Control c : next) {
                if (c.sameBinding(old)) {
                    same = c;
                    break;
                }
            }
            if (same != null) {
                same.pointerId = old.pointerId;
                same.pressed = old.pressed;
                same.downTime = old.downTime;
                same.sentKey = old.sentKey;
                same.sentPad = old.sentPad;
                same.sentAxis = old.sentAxis;
                same.sentAxes = old.sentAxes;
                same.sentVk = old.sentVk;
                same.holdBrief = old.holdBrief;
                same.repeatToken = old.repeatToken;
                same.sniperToggled = old.sniperToggled;
            } else {
                release(old);
                old.pointerId = -1;
            }
        }
        controls.clear();
        controls.addAll(next);
        if (camNow && !dyomCamOn) {
            dyomCamOn = true;
            applyDyomCam();
        }
        invalidate();
    }

    // ---- v1.0.0 (v41): DYOM's camera screen ------------------------------------------------------------------------

    /** The pad as DYOM_CAM's touch has it now (DyomCamControls.resolve): the left stick, Circle and Square. */
    private void applyDyomCam() {
        if (!dyomCamOn)
            return;
        DyomCamControls.Pad pad = DyomCamControls.resolve(stickPointer != -1, stickAxisX, stickAxisY, dyomUp,
                dyomDown, dyomDrag.dragX(), dyomDrag.dragY());
        setAxis(AXIS_LEFT_X, pad.x);
        setAxis(AXIS_LEFT_Y, pad.y);
        setDyomPad(pad.circle, pad.square);
    }

    /** Circle (PED_FIREWEAPON, 00E1 17) and Square (PED_JUMPING, 14), to the joypad and the scripts' pad state. */
    private void setDyomPad(boolean circle, boolean square) {
        if (circle != dyomCircle) {
            dyomCircle = circle;
            nativePadButton(PAD_B, circle);
            nativeScriptPad(ModControls.CIRCLE, circle);
        }
        if (square != dyomSquare) {
            dyomSquare = square;
            nativePadButton(PAD_X, square);
            nativeScriptPad(ModControls.SQUARE, square);
        }
    }

    /** Leaving DYOM_CAM: nothing it held stays down. */
    private void releaseDyomCam() {
        dyomUp = false;
        dyomDown = false;
        dyomDrag.end();
        if (stickPointer != -1)
            releaseStick();
        stickAxisX = 0;
        stickAxisY = 0;
        setDyomPad(false, false);
        setAxis(AXIS_LEFT_X, 0);
        setAxis(AXIS_LEFT_Y, 0);
    }

    /** The stick's axes: straight to the pad, or through DYOM_CAM's resolve. */
    private void setStickAxes(int x, int y) {
        stickAxisX = x;
        stickAxisY = y;
        if (dyomCamOn) {
            applyDyomCam();
            return;
        }
        setAxis(AXIS_LEFT_X, x);
        setAxis(AXIS_LEFT_Y, y);
    }

    private void addSlots(List<Control> out, int context, int w, int h) {
        boolean lowrider = context == HudLayoutManager.PS_MINIGAME && inVehicle && !poolActive();
        List<HudLayoutManager.Slot> slots = lowrider
                ? HudLayoutManager.lowrider(w,h,scale,hudAndroid,prefs.getString(HudLayoutManager.key(mobile,context),""))
                : HudLayoutManager.layout(context, w, h, scale, hudAndroid,
                mobile, steeringButtons, prefs.getString(HudLayoutManager.key(mobile, context),
                        !mobile && HudLayoutManager.driving(context)
                                ? prefs.getString(HudLayoutManager.key(false,HudLayoutManager.FOOT),"") : ""));
        // v1.0.0: clear of a notch (no change without one)
        HudLayoutManager.insetSlots(slots, w, safeInsets[0] * w, safeInsets[1] * w);
        String overrides = context >= 0 && context < 4 ? prefs.getString(NativeControls.overrideKey(context), "") : "";
        List<HudLayoutManager.Slot> placed = NativeControls.compose(nativeState, mobile, context, nearVehicle, slots,
                HudLayoutManager.zones(hudAndroid, w, h), w, h, scale, safeInsets[0] * w, safeInsets[1] * w, overrides);
        boolean pool = context == HudLayoutManager.PS_MINIGAME && poolActive();
        if (pool) {
            stickRadius = Math.min(w,h)*0.13f*scale;
            stickHomeX = w*0.23f;
            stickHomeY = h*0.68f;
            if (stickPointer == -1) {
                knobX = stickX = stickHomeX;
                knobY = stickY = stickHomeY;
            }
        }
        for (HudLayoutManager.Slot slot : slots) {
            if (slot.id.equals(HudLayoutManager.STICK)) {
                stickRadius = slot.r;
                stickHomeX = slot.x;
                stickHomeY = slot.y;
                if (stickPointer == -1 && !stickFade.animating()) {  // Phase 7I: a fading ring stays put
                    stickX = stickHomeX;
                    stickY = stickHomeY;
                    knobX = stickX;
                    knobY = stickY;
                }
                continue;
            }
            if (pool && (slot.id.equals(HudLayoutManager.DPAD_LEFT) || slot.id.equals(HudLayoutManager.DPAD_RIGHT)
                    || slot.id.equals(HudLayoutManager.DPAD_UP) || slot.id.equals(HudLayoutManager.DPAD_DOWN)))
                continue;
            if (!HudLayoutManager.shown(mobile, context, slot.id, nearVehicle, phoneActive, false))
                continue;
            // v1.1.0 (55) FIX 5: GTA Mobile's bicycle jump presses L1 (HudLayoutManager.bikeJumpOnL1); its slot, place
            // and look stay R1's
            Control c = HudLayoutManager.bikeJumpOnL1(mobile, context, slot.id) ? bikeJump(slot.id) : bind(slot.id);
            if (c == null)
                continue;
            c.eightWay = lowrider && HudLayoutManager.dpadBits(slot.id) != 0;
            c.x = slot.x;
            c.y = slot.y;
            c.r = slot.r;
            out.add(c);
        }
        if (!placed.isEmpty()) {
            for (HudLayoutManager.Slot slot : placed) {
                Control c = nativeControl(slot.id, NativeControls.actionOf(slot.id));
                c.x = slot.x;
                c.y = slot.y;
                c.r = slot.r;
                out.add(c);
            }
        }
    }

    /** v1.1.0 (56) P07: a contextual action's button: nothing pressed here, native resolves it (native_actions.h). */
    static Control nativeControl(String id, int action) {
        Control c = new Control(id, -1, -1, 0, 0);
        c.nativeAct = action;
        return c;
    }

    // v1.1.0 (56) P07: a press count per action, so a brief tap's delayed release never lets go of a later press
    private final int[] nativeActTokens = new int[InputContract.ACT_COUNT];

    /*
     * v1.1.0 (55) FIX 5: the bicycle's jump: L1 (LeftShoulder1, which CBmx::ProcessBunnyHop reads), labelled as the
     * R1 slot it sits in. The engine's own bunny hop stays: press crouches, holding charges m_fControlJump, release
     * jumps (LaunchBunnyHopCB), with the wheels on the ground. A quick tap is held MIN_PRESS_MS so the game sees the
     * press in one frame and the release in a later one. A different binding from every other context's control
     * (sameBinding), so leaving the bicycle with it held lets L1 go (rebuildControls), as do ACTION_CANCEL, a pause and
     * focus loss (releaseAll).
     */
    private static Control bikeJump(String id) {
        Control c = labelled(padControl(id, PAD_LEFT_SHOULDER, 0), "R1");
        c.briefTap = true;
        return c;
    }

    private static Control padControl(String id, int button, int icon) {
        return new Control(id, button, -1, 0, icon);
    }

    private static Control trigger(String id, int axis, int icon) {
        return new Control(id, -1, axis, 0, icon);
    }

    private static Control keyControl(String id, int key, int icon, boolean repeat) {
        Control c = new Control(id, -1, -1, key, icon);
        c.alwaysKey = true;
        c.repeat = repeat;
        return c;
    }

    private static Control actionControl(String id, int action, int icon) {
        Control c = new Control(id, -1, -1, 0, icon);
        c.action = action;
        return c;
    }

    private static Control labelled(Control c, String label) {
        c.label = label;
        return c;
    }

    /**
     * A layout id as a control here: the dock's CLEO and keyboard buttons only with the mod toolbar on, the keyboard
     * also only with the launcher's "Tombol Keyboard / DYOM" on (HudLayoutManager.dockShown).
     */
    Control bind(String id) {
        if (!HudLayoutManager.dockShown(id, toolbarHost != null, toolbar != null, keyboardButton))
            return null;
        return binding(id);
    }

    /** A layout id as a control: what it presses (the game's joypad bindings) and its icon; null for none. */
    static Control binding(String id) {
        switch (id) {
            // top centre
            case HudLayoutManager.LEFT: return padControl(id, -1, TouchIcons.ARROW_LEFT);
            case HudLayoutManager.RIGHT: return padControl(id, -1, TouchIcons.ARROW_RIGHT);
            case "radio": return padControl(id, PAD_DPAD_UP, TouchIcons.RADIO);
            case HudLayoutManager.BEHIND: {
                Control behind = padControl(id, -1, TouchIcons.LOOK_BEHIND);
                behind.axes = new int[]{AXIS_TRIGGER_LEFT, AXIS_TRIGGER_RIGHT};
                return behind;
            }
            case HudLayoutManager.CAMERA: return padControl(id, PAD_BACK, TouchIcons.CAMERA);
            case HudLayoutManager.PAUSE: {
                Control c = new Control(id, PAD_START, -1, KeyEvent.KEYCODE_ESCAPE, TouchIcons.PAUSE);
                c.alwaysKey = true;
                return c;
            }
            // the dock
            case HudLayoutManager.EYE: return actionControl(id, ACT_EYE, TouchIcons.EYE);
            case HudLayoutManager.CLEO: return actionControl(id, ACT_CLEO, TouchIcons.BOLT);
            case HudLayoutManager.CHEAT: return actionControl(id, ACT_CHEATS, TouchIcons.STAR);
            case HudLayoutManager.KEYBOARD: return actionControl(id, ACT_KEYBOARD, TouchIcons.KEYBOARD);
            // a cutscene: Cross skips it
            case HudLayoutManager.SKIP: return padControl(id, PAD_A, TouchIcons.SKIP);
            // v1.0.0 (v41): DYOM's camera screen: NAIK / TURUN (Square with the stick), PILIH (Cross, PED_SPRINT),
            // BATAL (Triangle, PC's F: VEHICLE_ENTER_EXIT, and the key F)
            case HudLayoutManager.DYOM_UP:
            case HudLayoutManager.DYOM_DOWN:
                return labelled(actionControl(id, ACT_DYOM_HEIGHT, 0), HudLayoutManager.dyomLabel(id));
            case HudLayoutManager.DYOM_SELECT:
                return labelled(padControl(id, PAD_A, 0), HudLayoutManager.dyomLabel(id));
            case HudLayoutManager.DYOM_CANCEL:
                return labelled(padControl(id, PAD_Y, 0), HudLayoutManager.dyomLabel(id));
            // the D-pad
            case HudLayoutManager.DPAD_UP_LEFT:
            case HudLayoutManager.DPAD_UP_RIGHT:
            case HudLayoutManager.DPAD_DOWN_LEFT:
            case HudLayoutManager.DPAD_DOWN_RIGHT: return padControl(id,-1,TouchIcons.ARROW_UP);
            case HudLayoutManager.DPAD_UP: return padControl(id, PAD_DPAD_UP, TouchIcons.ARROW_UP);
            case HudLayoutManager.DPAD_DOWN: return padControl(id, PAD_DPAD_DOWN, TouchIcons.ARROW_DOWN);
            case HudLayoutManager.DPAD_LEFT: return padControl(id, PAD_DPAD_LEFT, TouchIcons.ARROW_LEFT);
            case HudLayoutManager.DPAD_RIGHT: return padControl(id, PAD_DPAD_RIGHT, TouchIcons.ARROW_RIGHT);
            // a settings screen
            case HudLayoutManager.NAV_LEFT:
                return keyControl(id, KeyEvent.KEYCODE_DPAD_LEFT, TouchIcons.ARROW_LEFT, true);
            case HudLayoutManager.NAV_UP: return keyControl(id, KeyEvent.KEYCODE_DPAD_UP, TouchIcons.ARROW_UP, true);
            case HudLayoutManager.NAV_DOWN:
                return keyControl(id, KeyEvent.KEYCODE_DPAD_DOWN, TouchIcons.ARROW_DOWN, true);
            case HudLayoutManager.NAV_RIGHT:
                return keyControl(id, KeyEvent.KEYCODE_DPAD_RIGHT, TouchIcons.ARROW_RIGHT, true);
            case HudLayoutManager.NAV_ENTER: return keyControl(id, KeyEvent.KEYCODE_ENTER, TouchIcons.ENTER_KEY, false);
            // the PS pad
            case HudLayoutManager.CROSS: return padControl(id, PAD_A, TouchIcons.SYM_CROSS);
            case HudLayoutManager.CIRCLE: return padControl(id, PAD_B, TouchIcons.SYM_CIRCLE);
            case HudLayoutManager.SQUARE: return padControl(id, PAD_X, TouchIcons.SYM_SQUARE);
            case HudLayoutManager.TRIANGLE: return padControl(id, PAD_Y, TouchIcons.SYM_TRIANGLE);
            case HudLayoutManager.L1: return labelled(padControl(id, PAD_LEFT_SHOULDER, 0), "L1");
            case HudLayoutManager.R1: return labelled(padControl(id, PAD_RIGHT_SHOULDER, 0), "R1");
            case HudLayoutManager.L2: return labelled(trigger(id, AXIS_TRIGGER_LEFT, 0), "L2");
            case HudLayoutManager.R2: return labelled(trigger(id, AXIS_TRIGGER_RIGHT, 0), "R2");
            case HudLayoutManager.L3: return labelled(padControl(id, PAD_LEFT_STICK, 0), "L3");
            case HudLayoutManager.R3: return labelled(padControl(id, PAD_RIGHT_STICK, 0), "R3");
            default:
                return null;
        }
    }

    Control controlById(String id) {
        for (int i = 0; i < controls.size(); i++) {
            Control c = controls.get(i);
            if (c.id.equals(id))
                return c;
        }
        return null;
    }

    /** The eye hid everything but itself, or a gamepad hid everything. */
    boolean controlsHidden() {
        return !frontend && (userHidden || gamepadHidden);
    }

    /** The eye: hidden controls come back, shown ones go (all but the eye). */
    void toggleControls() {
        boolean wasHidden = controlsHidden();
        userHidden = !userHidden;
        afterHiddenChange(wasHidden);
    }

    /** Whatever went out of sight lets go of every key, stick and latch it held. */
    private void afterHiddenChange(boolean wasHidden) {
        if (!wasHidden && controlsHidden()) {
            closeMenus();
            releaseAll();
        }
        invalidate();
    }

    // ---- a physical gamepad (GamepadMonitor) -------------------------------------------------------------------

    /** The launcher's "Auto-hide with gamepad". */
    void setGamepadAutoHide(boolean on) {
        autoHide = on;
        setGamepadHidden(autoHide && gamepadConnected);
    }

    /** A gamepad was connected (the controls step aside) or the last one went (they come back at once). */
    void setGamepadConnected(boolean connected) {
        gamepadConnected = connected;
        setGamepadHidden(autoHide && connected);
    }

    /** A gamepad's key or stick moved: the controls a tap brought back step aside again. */
    void onGamepadInput() {
        if (autoHide)
            setGamepadHidden(true);
    }

    boolean gamepadHidden() {
        return gamepadHidden;
    }

    private void setGamepadHidden(boolean hide) {
        if (hide == gamepadHidden)
            return;
        boolean wasHidden = controlsHidden();
        gamepadHidden = hide;
        animate().cancel();
        fadingOut = hide;
        animate().alpha(hide ? 0f : 1f).setDuration(140).withEndAction(() -> {
            fadingOut = false;
            invalidate();
        }).start();
        if (hide) {
            // a settings key a finger holds goes too
            for (Control c : controls) {
                if (c.pointerId != -1 || c.pressed) {
                    release(c);
                    c.pointerId = -1;
                }
            }
        }
        afterHiddenChange(wasHidden);
    }

    // A touch can end without an ACTION_UP: the system takes the gesture, the activity goes
    // away, or the window is hidden. Releasing here is the safety net that keeps a held stick
    // or button from moving CJ while nobody is touching.
    @Override
    protected void onDetachedFromWindow() {
        releaseAll();
        super.onDetachedFromWindow();
    }

    @Override
    protected void onWindowVisibilityChanged(int visibility) {
        if (visibility != VISIBLE)
            releaseAll();
        super.onWindowVisibilityChanged(visibility);
    }

    // ---- drawing ---------------------------------------------------------

    /**
     * What is drawn now (and takes a finger): nothing before play, on a menu screen other than a settings one, with
     * the on-screen controls off or a gamepad's auto-hide; only the eye while the eye hid the rest.
     */
    List<Control> shownControls() {
        List<Control> out = new ArrayList<Control>();
        if (frontend) {
            if (settingsNavShown())
                out.addAll(controls);
            return out;
        }
        if (notInPlay || !padEnabled || gamepadHidden)
            return out;
        if (userHidden) {
            Control eye = controlById(HudLayoutManager.EYE);
            if (eye != null)
                out.add(eye);
            return out;
        }
        out.addAll(controls);
        return out;
    }

    /** The stick is drawn (in play, shown, not in a cutscene). */
    boolean stickShown() {
        return !frontend && !notInPlay && padEnabled && !gamepadHidden && !userHidden
                && playContext() != HudLayoutManager.CUTSCENE
                && (playContext() != HudLayoutManager.PS_MINIGAME || poolActive())
                && !HudLayoutManager.arrows(mobile, playContext(), steeringButtons);
    }

    @Override
    protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        long now = SystemClock.uptimeMillis();
        if (stickShown() || (fadingOut && !frontend && !notInPlay && !userHidden && padEnabled
                && playContext() != HudLayoutManager.CUTSCENE
                && (playContext() != HudLayoutManager.PS_MINIGAME || poolActive())
                && !HudLayoutManager.arrows(mobile, playContext(), steeringButtons)))
            drawStick(canvas);
        if (padEnabled && (!gamepadHidden || fadingOut) && (frontend ? inSettings : !notInPlay)) {
            for (int i = 0; i < controls.size(); i++) {
                Control c = controls.get(i);
                if (frontend || !userHidden || c.action == ACT_EYE) drawControl(canvas, c);
            }
        }
        if (frontend || notInPlay || !padEnabled || gamepadHidden)
            return;

        // v1.0.0 (v41): no YES / NO under the D-pad any more (D-pad right / left still answer)

        int a = (int) (opacity * 255f);
        if (toolbar != null && !userHidden && !(mobile && cutsceneShown()))
            toolbar.draw(canvas, fill, border, labelPaint, a);
        if (floatingShown()) {
            floating.draw(canvas, fill, border, labelPaint);
            restoreLabelPaint();
        }
        syncLuaSuspend();  // v1.1.0 (55) P10: the reasons change with the draws (menus, cutscenes, hidden pad)
        if (luaButtonsShown())
            drawLuaButtons(canvas);
        GtaMenu menu = openMenu();
        if (menu != null) {
            menu.draw(canvas, fill, labelPaint, now);
            restoreLabelPaint();
        }
        if (toastText != null && now < toastUntil) {
            GtaMenu.drawToast(canvas, fill, labelPaint, toastText, getWidth(), getHeight());
            restoreLabelPaint();
        }
    }

    private void restoreLabelPaint() {
        labelPaint.setTypeface(Typeface.DEFAULT_BOLD);
        labelPaint.setTextAlign(Paint.Align.CENTER);
    }

    /** Off: in play the overlay draws nothing and lets every touch through; the menus still take a finger. */
    void setPadEnabled(boolean enabled) {
        if (padEnabled == enabled)
            return;
        padEnabled = enabled;
        if (!enabled && !frontend)
            releaseAll();
        invalidate();
    }

    /** The icon a control shows now: the eye strikes out while the controls are hidden. */
    int iconFor(Control c) {
        if (c.action == ACT_EYE)
            return userHidden ? TouchIcons.EYE_OFF : TouchIcons.EYE;
        return c.icon;
    }

    /** A glass button: the disc (smaller and ringed while pressed, green-ringed while its panel is open), its icon. */
    private void drawControl(Canvas canvas, Control c) {
        // v1.0.4 (v54): a latched sniper scope shows its aim button pressed
        final boolean shownPressed = c.pressed || (sniperToggle.latched() && isAimButton(c));
        float r = c.r * TouchIcons.pressScale(shownPressed);
        boolean active = c.action == ACT_KEYBOARD && toolbar != null && toolbar.keyboardOpen();
        int ring = shownPressed ? 0xFFFFFFFF : active ? 0xFF7FD68C : 0;
        boolean spriteDrawn = false;
        if (mobile && !frontend && playContext() != HudLayoutManager.DPAD
                && playContext() != HudLayoutManager.PS_MINIGAME) {
            long now = SystemClock.uptimeMillis();
            float step = Math.max(1, Math.min(32, now - c.animationTime)) / 95f;
            c.animationTime = now;
            c.pressure = shownPressed ? Math.min(1f, c.pressure+step) : Math.max(0f, c.pressure-step);
            if (c.pressure > 0 && c.pressure < 1) postInvalidateOnAnimation();
            r = c.r * (1f - .1f * c.pressure);
            // Phase 7G: the GTA Mobile icons at TouchIconAtlas.spriteAlpha (at least 0.80), crisp at any opacity.
            // Phase 7H: L1 on foot is STATS (a label on glass), or the phone with an amber pulsing ring on a call
            String face = HudLayoutManager.l1Face(true, playContext(), c.id, phoneActive);
            if ("stats".equals(face)) {
                TouchIcons.glass(canvas, fill, c.x, c.y, r, density, opacity, c.pressed ? 0xffffc65b : ring);
                drawLabel(canvas, "STATS", c.x, c.y, r);
                return;
            }
            int phoneRing = ring;
            if ("phone".equals(face) && !c.pressed) {
                long pulse = SystemClock.uptimeMillis() % 1200L;
                int alpha = (int) (110 + 145 * Math.abs(600L - pulse) / 600f);
                phoneRing = (alpha << 24) | 0x00E8A234;
                postInvalidateOnAnimation();
            }
            spriteDrawn = atlas.draw(canvas, HudLayoutManager.sprite(playContext(), c.id, hasFirearm),
                    c.x, c.y, r, TouchIconAtlas.spriteAlpha(opacity), shownPressed ? 0xffffc65b : phoneRing);
        }
        if (!spriteDrawn) {
            TouchIcons.glass(canvas, fill, c.x, c.y, r, density, opacity, ring);
            int icon = iconFor(c);
            if (icon != 0) {
                if (c.eightWay) { canvas.save(); canvas.rotate(HudLayoutManager.diagonalDegrees(c.id),c.x,c.y); }
                TouchIcons.drawOutlined(canvas, symbolPaint, icon, c.x, c.y, r * 0.5f, density, opacity, 0xFFF5F7F8);
                if (c.eightWay) canvas.restore();
            } else if (c.label != null) {
                drawLabel(canvas, c.label, c.x, c.y, r);
            }
        }
        if (c.action == ACT_KEYBOARD && toolbar != null && toolbar.missionPack() > 0) {
            // DYOM runs: an amber dot on the keyboard
            fill.setStyle(Paint.Style.FILL);
            fill.setColor(0xFFE8A234);
            canvas.drawCircle(c.x + r * 0.70f, c.y - r * 0.70f, r * 0.22f, fill);
        }
    }

    /** The floating stick: a large glass ring and a bright knob. */
    private void drawStick(Canvas canvas) {
        // Phase 7I: hidden while idle, faded after a release; a redraw is asked for only while the fade runs
        float fade = stickFade.update(SystemClock.uptimeMillis());
        if (stickFade.animating())
            postInvalidateOnAnimation();
        else if (!stickFade.held() && stickPointer == -1 && (stickX != stickHomeX || stickY != stickHomeY)) {
            // the fade is over: back home for the next time
            stickX = stickHomeX;
            stickY = stickHomeY;
            knobX = stickX;
            knobY = stickY;
        }
        if (fade <= StickFade.INVISIBLE)
            return;
        float o = opacity * fade;
        TouchIcons.glass(canvas, fill, stickX, stickY, stickRadius, density, o * 0.8f, 0);
        fill.setStyle(Paint.Style.FILL);
        fill.setColor(TouchIcons.scaleAlpha(0xCC000000, o));
        canvas.drawCircle(knobX, knobY, stickRadius * 0.42f + 1.25f * density, fill);
        fill.setColor(TouchIcons.scaleAlpha(0xFFF3F5F6, Math.min(1f, opacity + 0.15f) * fade));
        canvas.drawCircle(knobX, knobY, stickRadius * 0.42f, fill);
    }

    private void drawLabel(Canvas canvas, String label, float x, float y, float r) {
        labelPaint.setTextSize(Math.max(10f * density, r * 0.62f));
        float baseline = y - (labelPaint.ascent() + labelPaint.descent()) * 0.5f;
        labelPaint.setStyle(Paint.Style.STROKE);
        labelPaint.setStrokeWidth(Math.max(1.5f * density, r * 0.08f));
        labelPaint.setColor(TouchIcons.scaleAlpha(0xB0000000, opacity));
        canvas.drawText(label, x, baseline, labelPaint);
        labelPaint.setStyle(Paint.Style.FILL);
        labelPaint.setColor(TouchIcons.scaleAlpha(0xFFF5F7F8, Math.min(1f, opacity * 1.6f + 0.2f)));
        canvas.drawText(label, x, baseline, labelPaint);
    }

    // ---- the game's state ------------------------------------------------

    /** The 0x8001 message: GameActivity hands its bits over as the game sent them (osw_linux.cpp). */
    public void setGameStateBits(int state) {
        // v1.1.0 (56) P06: one rebuild for the whole change (up to v55 each setter below rebuilt on its own)
        rebuildBatch++;
        try {
            setGameState((state & 1) != 0, (state & 2) != 0, (state & 4) != 0, (state & 8) != 0, (state & 16) != 0,
                    (state & 32) != 0, (state & 64) != 0, (state & 128) != 0, (state & 256) != 0,
                    (state & 512) != 0, (state & 1024) != 0);
            setContextBits((state & 2048) != 0, (state & 4096) != 0);
            setDyomBits((state & 8192) != 0, (state & 16384) != 0);
            setPsMinigame((state & PS_MINIGAME_BIT) != 0);
        } finally {
            endRebuildBatch();
        }
        // v1.0.4 (v54): after the sets above, so a hard reset's UP follows any release they made
        sniperState(state);
    }

    // ---- v1.1.0 (56) P06: the frame's native state ----------------------------------------------------------

    /** The last applied snapshot: the legacy word and the capabilities of one frame (v56 correction 4). */
    private InputContract.Snapshot nativeState = InputContract.Snapshot.legacyOnly(0);
    /** Inside a state change: rebuildControls() waits for its end, once. */
    private int rebuildBatch;
    private boolean rebuildPending;
    /** Rebuilds made (tests and the perf log: one per state change). */
    private int rebuildCount;

    /** GameActivity: a snapshot it read (0x8001 / 0x8006): legacy bits and capabilities applied together. */
    public void setNativeState(InputContract.Snapshot s) {
        if (s == null)
            return;
        InputContract.Snapshot before = nativeState;
        if (((before.caps ^ s.caps) & InputContract.CAP_POOL) != 0) { releaseLook(); releaseStick(); }
        nativeState = s;
        boolean contextual = before.caps != s.caps || before.category != s.category || before.model != s.model;
        // the legacy bits first (their one rebuild comes before the sniper toggle's reset, as in v54); the
        // capabilities rebuild only when the legacy bits did not already
        int count = rebuildCount;
        setGameStateBits(s.legacy);
        if (contextual && rebuildCount == count)
            rebuildControls();
    }

    InputContract.Snapshot nativeState() {
        return nativeState;
    }

    int rebuildCount() {
        return rebuildCount;
    }

    private void endRebuildBatch() {
        if (--rebuildBatch == 0 && rebuildPending) {
            rebuildPending = false;
            rebuildControls();
        }
    }

    /** v1.0.1: osw_linux.cpp's PORT_STATE_PS_MINIGAME. */
    static final int PS_MINIGAME_BIT = 32768;

    /** v1.0.1: bit 32768, a rhythm or button minigame: the PS controller set (PS_MINIGAME), no stick. */
    public void setPsMinigame(boolean on) {
        if (on == psMinigame)
            return;
        psMinigame = on;
        rebuildControls();
    }

    /** v1.0.0 (v41): bits 8192 (DYOM's camera screen: DYOM_CAM) and 16384 (DYOM takes a text). */
    public void setDyomBits(boolean cam, boolean typing) {
        if (typing != dyomTyping) {
            dyomTyping = typing;
            if (toolbar != null)
                toolbar.setDyomTyping(typing);
            if (floating != null)
                floating.setDyomTyping(typing);
            invalidate();
        }
        if (cam != dyomCam) {
            dyomCam = cam;
            rebuildControls();
        }
    }

    boolean dyomTyping() {
        return dyomTyping;
    }

    /** Phase 7G: bits 2048 (a vehicle in reach) and 4096 (the phone): GTA Mobile's Enter and phone follow them. */
    public void setContextBits(boolean vehicleNear, boolean phone) {
        if (vehicleNear == nearVehicle && phone == phoneActive)
            return;
        nearVehicle = vehicleNear;
        phoneActive = phone;
        if (mobile)
            rebuildControls();
    }

    boolean enterShown() {
        return controlById(HudLayoutManager.MOBILE_ENTER) != null;
    }

    boolean phoneShown() {
        return controlById(HudLayoutManager.MOBILE_PHONE) != null;
    }

    public void setGameState(boolean vehicle, boolean menu, boolean map, boolean talk, boolean scriptMenuOpen,
                             boolean cutsceneNow) {
        setGameState(vehicle, menu, map, talk, scriptMenuOpen, cutsceneNow, false, false, false, false, false);
    }

    /**
     * notPlaying: bit 64 (the start-up, splash, intro videos and loading screens); settings: 128, a settings screen
     * of the menus; firearm: 256; aircraft: 512 (a plane or a helicopter); bicycle: 1024.
     */
    public void setGameState(boolean vehicle, boolean menu, boolean map, boolean talk, boolean scriptMenuOpen,
                             boolean cutsceneNow, boolean notPlaying, boolean settings, boolean firearm,
                             boolean aircraft, boolean bicycle) {
        boolean relayout = false;
        if (notPlaying != notInPlay) {
            if (notPlaying)
                releaseAll();
            endSkipTap();
            notInPlay = notPlaying;
            relayout = true;
        }
        if (scriptMenuOpen != scriptMenu) {
            // a held arrow the new set still has keeps the key it sent until its finger lifts
            scriptMenu = scriptMenuOpen;
            relayout = true;
        }
        if (cutsceneNow != cutscene) {
            if (mobile && cutsceneNow) releaseAll();
            endSkipTap();
            cutscene = cutsceneNow;
            cutsceneOverride = false;
            relayout = true;
        }
        if (vehicle != inVehicle || aircraft != inAircraft || bicycle != onBicycle) {
            inVehicle = vehicle;
            inAircraft = aircraft;
            onBicycle = bicycle;
            relayout = true;
        }
        if (menu != frontend) {
            closeMenus();
            releaseAll();
            frontend = menu;
            resetFrontendTouches(true);
            relayout = true;
        }
        if (settings != inSettings) {
            inSettings = settings;
            relayout = true;
        }
        if (map != mapScreen) {
            mapScreen = map;
            tapPointer = -1;
            resetFrontendTouches(true);
            invalidate();
        }
        if (talk != conversation) {
            conversation = talk;
            relayout = true;
        }
        if (firearm != hasFirearm) {
            hasFirearm = firearm;
            invalidate();
        }
        if (relayout)
            rebuildControls();
    }

    // ---- touch -----------------------------------------------------------

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        // before play: a tap anywhere is ENTER, which skips the splash and the intro videos; nothing else is drawn
        // or pressed
        if (notInPlay && !frontend) {
            int action = event.getActionMasked();
            if (action == MotionEvent.ACTION_DOWN && skipPointer == -1) {
                skipPointer = event.getPointerId(event.getActionIndex());
                SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_ENTER);
            } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                endSkipTap();
            }
            return true;
        }
        // a gamepad hid the controls: a tap on the screen brings them back (in play the tap does nothing else; in a
        // menu it is still the menu's)
        if (gamepadHidden && event.getActionMasked() == MotionEvent.ACTION_DOWN) {
            setGamepadHidden(false);
            if (!frontend)
                return true;
        }
        if (!padEnabled && !frontend)
            return false;
        switch (event.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
                // A down starts a gesture. Anything still marked held is a touch Android never
                // sent the end of: let it go before this one starts, or a lost up leaves CJ
                // walking on his own.
                releaseTouches();
                pointerDown(event, event.getActionIndex());
                break;
            case MotionEvent.ACTION_POINTER_DOWN:
                pointerDown(event, event.getActionIndex());
                break;
            case MotionEvent.ACTION_MOVE:
                // a camera drag draws nothing: only the stick's knob and a scrolled menu need a frame,
                // so a drag no longer redraws the whole overlay at the touch rate
                if (pointerMove(event) | releaseLostPointers(event))
                    invalidate();
                return true;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_POINTER_UP:
                pointerUp(event, event.getActionIndex());
                break;
            case MotionEvent.ACTION_CANCEL:
            case MotionEvent.ACTION_OUTSIDE:
                releaseAll();
                break;
            default:
                break;
        }
        invalidate();
        return true;
    }

    /** The shown button under a finger, nearest first, or null. */
    private Control hitControl(float x, float y) {
        Control hit = null;
        float best = Float.MAX_VALUE;
        for (Control c : shownControls()) {
            float distance = hitDistance(c, x, y);
            if (distance <= 1.15f && distance < best) {
                hit = c;
                best = distance;
            }
        }
        return hit;
    }

    /** True if x is in the movement stick's half of the screen. */
    private boolean inStickHalf(float x) {
        return inStickHalf(x, getWidth());
    }

    /** v1.0.0 (v44): the whole left half of a w wide screen is the stick's (the dock's buttons are asked first). */
    static boolean inStickHalf(float x, float w) {
        return x < w * 0.50f;
    }

    /**
     * v1.0.0 (v44): where a thumb landing at x, y in the stick's half puts the stick on a w x h screen: its directions
     * count from the thumb ({originX, originY} = {x, y}), and its ring is drawn there too, only kept on the screen
     * (never sent back home: near the radar or the edge the ring jumped away from the thumb). {originX, originY,
     * ringX, ringY}
     */
    static float[] stickPlacement(float x, float y, float w, float h, float radius) {
        float ringX = Math.max(radius * 0.35f, Math.min(x, w * 0.52f));
        float ringY = Math.max(radius * 0.35f, Math.min(y, h - radius * 0.35f));
        return new float[] {x, y, ringX, ringY};
    }

    private void pointerDown(MotionEvent event, int index) {
        int id = event.getPointerId(index);
        float x = event.getX(index);
        float y = event.getY(index);

        // an open menu has every finger, wherever it lands
        GtaMenu menu = openMenu();
        if (menu != null) {
            menu.pointerDown(id, x, y);
            return;
        }

        // the game's menus: a settings screen's keys first; otherwise a finger is the mouse, two pinch the map
        if (frontend) {
            Control key = hitControl(x, y);
            if (key != null) {
                if (key.pointerId == -1 && press(key))
                    key.pointerId = id;
                return;
            }
            frontendDown(id, x, y, event.getEventTime());
            return;
        }

        // v1.0.3: the floating shortcuts are drawn over everything: asked first
        if (floatingShown() && floating.pointerDown(id, x, y)) {
            invalidate();
            return;
        }
        // v1.1.0 (55) P10: then the Lua scripts' buttons (native says whether it took the press)
        if (luaButtonsShown() && luaButtons.pointerDown(id, x, y))
            return;
        // the toolbar's KEY panel is drawn on top, so it is asked first; a finger on it does nothing else
        if (!(mobile && cutsceneShown()) && !controlsHidden() && toolbar != null && toolbar.pointerDown(id, x, y))
            return;

        // a button under the finger (only the eye while the controls are hidden)
        Control hit = hitControl(x, y);
        if (hit != null) {
            pressPointer = id;
            if (hit.pointerId == -1 && press(hit))
                hit.pointerId = id;
            pressPointer = -1;
            return;
        }
        if (controlsHidden())
            return;
        // Phase 7H: in a cutscene a tap off the buttons does nothing (only SKIP skips): GTA Mobile's tap-anywhere
        // skip ended cutscenes by accident
        if (mobile && cutsceneShown())
            return;

        // a touch that does not move at the left is also the minimap's waypoint tap (the game takes it only on the
        // radar itself)
        if (x < getWidth() * 0.45f) {
            tapPointer = id;
            tapDownX = x;
            tapDownY = y;
            tapDownTime = event.getEventTime();
        }

        // the stick's half of the screen: it appears where the thumb lands, so it can be kept off the radar
        if (inStickHalf(x)) {
            if (stickPointer == -1 && stickShown()) {
                stickPointer = id;
                // v1.0.0 (v44): under the thumb, wherever it lands in the left half (no jump home near the radar)
                float[] at = stickPlacement(x, y, getWidth(), getHeight(), stickRadius);
                stickOriginX = at[0];
                stickOriginY = at[1];
                stickX = at[2];
                stickY = at[3];
                knobX = stickX;
                knobY = stickY;
                stickFade.press();  // Phase 7I: shown at once under the thumb
                applyDyomCam();     // v1.0.0 (v41): DYOM_CAM: Circle with the stick (the camera moves)
                invalidate();
                // a direction a lost touch left held goes with the new one
                for (int d = 0; d < 4; d++)
                    setMenuDirection(d, false);
            }
            return;
        }

        // everything else is the camera: drag anywhere, as on mobile, and nothing is drawn under the thumb
        if (lookPointer == -1) {
            lookPointer = id;
            beginLook(x, y);
        }
    }

    /** How far a thumb may drift and still be a tap rather than a stick push. */
    private float tapSlop() {
        return Math.min(getWidth(), getHeight()) * 0.035f;
    }

    private static float hitDistance(Control c, float x, float y) {
        return (float) Math.hypot(x - c.x, y - c.y) / c.r;
    }

    /** True when something drawn moved. */
    private boolean pointerMove(MotionEvent event) {
        if (frontend)
            return frontendMove(event);
        boolean changed = false;
        GtaMenu menu = openMenu();
        for (int i = 0; i < event.getPointerCount(); i++) {
            int id = event.getPointerId(i);
            float x = event.getX(i);
            float y = event.getY(i);
            if (HudLayoutManager.arrows(mobile, playContext(), steeringButtons)) {
                Control left = controlById(HudLayoutManager.LEFT), right = controlById(HudLayoutManager.RIGHT);
                if (left != null && right != null && (left.pointerId == id || right.pointerId == id)) {
                    Control current = left.pointerId == id ? left : right;
                    Control target = hitDistance(left,x,y) < hitDistance(right,x,y) ? left : right;
                    if (target != current && target.pointerId == -1) {
                        release(current);
                        current.pointerId = -1;
                        press(target);
                        target.pointerId = id;
                        changed = true;
                    }
                    continue;
                }
            }
            boolean slid = id == tapPointer && Math.hypot(x - tapDownX, y - tapDownY) > tapSlop();
            if (menu != null && menu.owns(id)) {
                changed |= menu.pointerMove(id, x, y);
            } else if (floating != null && floating.owns(id)) {
                changed |= floating.pointerMove(id, x, y);
            } else if (luaButtons.owns(id)) {
                luaButtons.pointerMove(id, x, y);
            } else if (toolbar != null && toolbar.owns(id)) {
                // v1.0.0: the keyboard panel's header drag; a finger on a key stays where it is
                changed |= toolbar.pointerMove(id, x, y);
            } else if (id == stickPointer) {
                float oldX = knobX, oldY = knobY;
                updateStick(x, y);
                changed |= oldX != knobX || oldY != knobY;
            } else if (id == lookPointer) {
                updateLook(x, y);
            }
            if (slid)
                tapPointer = -1;
        }
        return changed;
    }

    private void pointerUp(MotionEvent event, int index) {
        if (event.getPointerId(index) == skipPointer) endSkipTap();
        int id = event.getPointerId(index);
        if (frontend) {
            for (Control c : controls) {
                if (c.pointerId == id) {
                    release(c);
                    c.pointerId = -1;
                    return;
                }
            }
            frontendUp(id, event.getX(index), event.getY(index), event.getEventTime(), event);
            return;
        }
        GtaMenu menu = openMenu();
        if (menu != null && menu.owns(id)) {
            menu.pointerUp(id, event.getX(index), event.getY(index));
            return;
        }
        if (floating != null && floating.owns(id)) {
            floating.pointerUp(id, event.getX(index), event.getY(index));
            invalidate();
            return;
        }
        if (luaButtons.owns(id)) {
            luaButtons.pointerUp(id);
            return;
        }
        if (toolbar != null && toolbar.owns(id)) {
            toolbar.pointerUp(id, event.getX(index), event.getY(index));
            return;
        }
        for (Control c : controls) {
            if (c.pointerId == id) {
                release(c);
                c.pointerId = -1;
            }
        }
        if (id == tapPointer) {
            tapPointer = -1;
            float x = event.getX(index);
            float y = event.getY(index);
            if (event.getEventTime() - tapDownTime < 350 &&
                Math.hypot(x - tapDownX, y - tapDownY) <= tapSlop() &&
                getWidth() > 0 && getHeight() > 0)
                nativeRadarTap(normalized(x, 0), normalized(y, 1));
        }
        if (id == stickPointer)
            releaseStick(true);
        if (id == lookPointer)
            releaseLook();
    }

    /**
     * A pointer we were tracking is gone from the event, though no ACTION_UP named it:
     * Android can lose one when a system gesture or a second window takes over. Releasing
     * it here keeps a direction or a button from staying held forever.
     */
    private boolean releaseLostPointers(MotionEvent event) {
        boolean changed = false;
        for (Control c : controls) {
            if (c.pointerId != -1 && event.findPointerIndex(c.pointerId) == -1) {
                release(c);
                c.pointerId = -1;
                changed = true;
            }
        }
        if (frontend) {
            if (menuPointer != -1 && event.findPointerIndex(menuPointer) == -1) {
                if (menuDragging)
                    nativeMenuPointer(MENU_RELEASE, 0f, 0f);
                menuPointer = -1;
                menuDragging = false;
            }
            if (mapPointerB != -1 && event.findPointerIndex(mapPointerB) == -1)
                mapPointerB = -1;
            if (mapPointerA != -1 && event.findPointerIndex(mapPointerA) == -1) {
                mapPointerA = mapPointerB;
                mapLastAX = mapLastBX;
                mapLastAY = mapLastBY;
                mapPointerB = -1;
            }
            return changed;
        }
        GtaMenu menu = openMenu();
        if (menu != null) {
            for (int id : menu.ownedPointers()) {
                if (event.findPointerIndex(id) == -1) {
                    menu.pointerLost(id);
                    changed = true;
                }
            }
        }
        if (toolbar != null) {
            for (int id : toolbar.ownedPointers()) {
                if (event.findPointerIndex(id) == -1) {
                    toolbar.pointerUp(id);
                    changed = true;
                }
            }
        }
        if (floating != null) {
            for (int id : floating.ownedPointers()) {
                if (event.findPointerIndex(id) == -1) {
                    floating.pointerLost(id);
                    changed = true;
                }
            }
        }
        for (int id : luaButtons.ownedPointers()) {
            if (event.findPointerIndex(id) == -1)
                luaButtons.pointerLost(id);
        }
        if (stickPointer != -1 && event.findPointerIndex(stickPointer) == -1) {
            releaseStick(true);
            changed = true;
        }
        if (lookPointer != -1 && event.findPointerIndex(lookPointer) == -1)
            releaseLook();
        return changed;
    }

    private void releaseStick() {
        releaseStick(false);
    }

    /**
     * Phase 7I: fade, a thumb lifted: the ring stays where it was and fades out (drawStick), its knob back in the
     * middle; otherwise (a pause, a menu, the stick no longer shown) it is gone at once, back home.
     */
    private void releaseStick(boolean fade) {
        stickPointer = -1;
        if (fade) {
            stickFade.release(SystemClock.uptimeMillis());
            knobX = stickX;
            knobY = stickY;
            invalidate();
        } else {
            stickFade.reset();
            stickX = stickHomeX;
            stickY = stickHomeY;
            knobX = stickX;
            knobY = stickY;
        }
        stickAxisX = 0;
        stickAxisY = 0;
        if (frontend) {
            for (int d = 0; d < 4; d++)
                setMenuDirection(d, false);
        } else {
            setAxis(AXIS_LEFT_X, 0);
            setAxis(AXIS_LEFT_Y, 0);
            applyDyomCam();  // v1.0.0 (v41): DYOM_CAM: Circle lets go, the drag may turn
        }
    }

    private void releaseLook() {
        if (lookPointer == -1 && lookAccX == 0f && lookAccY == 0f)
            return;
        lookPointer = -1;
        lookTicking = false;
        removeCallbacks(this);
        // A flick can end between two animation frames: send what is left before the
        // drag state goes, or a short quick swipe would not turn the camera at all.
        if (lookAccX != 0f || lookAccY != 0f)
            sendLookMouse(lookAccX, lookAccY);
        lookAccX = lookAccY = 0f;
        dyomDrag.end();
        applyDyomCam();  // v1.0.0 (v41): DYOM_CAM: the drag's stick centres
        // the right stick is no longer the camera, but leave it centred for an older
        // game state or a pad that still reads it
        setAxis(AXIS_RIGHT_X, 0);
        setAxis(AXIS_RIGHT_Y, 0);
    }

    private final HudLayoutManager.DpadOwners padOwners = new HudLayoutManager.DpadOwners();
    private void rhythmPad(Control c, boolean down) {
        int changed = padOwners.update(HudLayoutManager.dpadBits(c.id), down);
        for (int i=0; i<4; i++) {
            if ((changed & (1<<i)) == 0) continue;
            boolean pressed = (padOwners.active & (1<<i)) != 0;
            nativePadButton(PAD_DPAD_UP+i, pressed);
            nativeScriptPad(scriptButtonOf(PAD_DPAD_UP+i), pressed);
        }
    }

    private boolean press(Control c) {
        c.pressed = true;
        if (c.eightWay) { rhythmPad(c,true); return true; }
        c.downTime = SystemClock.uptimeMillis();
        c.sentKey = 0;
        c.sentPad = -1;
        c.sentAxis = -1;
        c.sentAxes = null;
        c.sentVk = 0;
        c.holdBrief = false;
        c.repeatToken++;
        if (c.nativeAct >= 0 && c.nativeAct < InputContract.ACT_COUNT) {
            nativeActTokens[c.nativeAct]++;
            nativeAction(c.nativeAct, true);
            return true;
        }
        switch (c.action) {
            case ACT_CHEATS:
                // v1.1.0 (56) P10: the Cacmods tab when the adapter runs this session (asked once the game is up)
                try {
                    if (GameActivity.nativeAdapterActive())
                        GtaMenu.addAdapterTab(cheatMenu);
                } catch (UnsatisfiedLinkError ignored) {
                }
                openGtaMenu(cheatMenu);
                return true;
            case ACT_CLEO:
                openCleoMenu();
                return true;
            case ACT_EYE:
                // v1.0.0: in a cutscene the eye is the way back to the controls (and away from them again)
                if (cutscene && !userHidden) {
                    cutsceneOverride = !cutsceneOverride;
                    showToast(cutsceneOverride ? "Kontrol ditampilkan selama cutscene" : "Kontrol disembunyikan (cutscene)");
                    rebuildControls();
                    return true;
                }
                toggleControls();
                return true;
            case ACT_KEYBOARD:
                if (toolbar != null)
                    toolbar.toggleKeyboard();
                invalidate();
                return true;
            case ACT_DYOM_HEIGHT:
                if (HudLayoutManager.DYOM_UP.equals(c.id))
                    dyomUp = true;
                else
                    dyomDown = true;
                applyDyomCam();
                return true;
            default:
                break;
        }
        c.sniperToggled = false;
        // v1.0.4 (v54): Toggle Scope Sniper: with the rifle in hand on foot the aim button latches the scope (off,
        // or anything else: v53's held aim below)
        if (!frontend && isAimButton(c) && sniperToggle.onPress(pressPointer, c.downTime)) {
            c.sniperToggled = true;
            invalidate();
            return true;
        }
        if (HudLayoutManager.LEFT.equals(c.id) || HudLayoutManager.RIGHT.equals(c.id)) {
            setAxis(AXIS_LEFT_X, HudLayoutManager.LEFT.equals(c.id) ? -32767 : 32767);
            return true;
        }
        if (c.alwaysKey) {
            c.sentKey = c.menuKey;
        } else if (frontend) {
            if (c.menuKey != 0)
                c.sentKey = c.menuKey;
        } else if (c.axes != null) {
            c.sentAxes = c.axes;
        } else if (c.triggerAxis != -1) {
            c.sentAxis = c.triggerAxis;
        } else if (c.padButton != -1) {
            c.sentPad = c.padButton;
            if (scriptMenu) {
                // a script menu's loop must see a quick tap, and its arrows read the keyboard too
                c.holdBrief = true;
                c.sentVk = scriptMenuKey(c.padButton);
            } else {
                // v1.0.3: the D-pad is the keyboard's arrows for CLEO (0AB0) in play too, not only in a script menu:
                // Cheat Indonesia.cs's Atur Waktu reads the arrows with no menu of the game's open (DpadMirror)
                c.sentVk = DpadMirror.pressVk(c.padButton, false, frontend, psMinigame, notInPlay);
            }
            // v1.0.3: Triangle (VEHICLE_ENTER_EXIT) is 00E1(0, 15) for the vending machine and Atur Waktu: a quick
            // tap is held MIN_PRESS_MS so the script's loop sees it
            if (c.padButton == PAD_Y)
                c.holdBrief = true;
            if (c.briefTap)
                c.holdBrief = true;
        }
        if (c.sentPad != -1 && HudLayoutManager.DYOM_CANCEL.equals(c.id)) {
            // v1.0.0 (v41): DYOM's "F to cancel" (VEHICLE_ENTER_EXIT: Triangle); the key F goes too
            c.sentVk = 'F';
            c.holdBrief = true;
        } else if (c.sentPad != -1 && HudLayoutManager.DYOM_SELECT.equals(c.id)) {
            c.holdBrief = true;  // a quick tap is still seen by DYOM's loop
        }
        if (c.sentKey != 0) {
            SDLActivity.onNativeKeyDown(c.sentKey);
            if (c.repeat)
                scheduleRepeat(c, c.sentKey, c.repeatToken, REPEAT_DELAY_MS);
        }
        if (c.sentPad != -1) {
            nativePadButton(c.sentPad, true);
            int scriptButton = scriptButtonOf(c.sentPad);
            if (scriptButton != -1)
                nativeScriptPad(scriptButton, true);
        }
        if (c.sentAxis != -1) {
            setAxis(c.sentAxis, TRIGGER_PRESSED);
            nativeScriptPad(c.sentAxis == AXIS_TRIGGER_LEFT ? ModControls.L2 : ModControls.R2, true);
        }
        if (c.sentAxes != null) {
            for (int axis : c.sentAxes)
                setAxis(axis, TRIGGER_PRESSED);
        }
        if (c.sentVk != 0) {
            GameActivity.nativePulseKeyCombo(new int[]{c.sentVk}, ModToolbar.PULSE_FRAMES);
            GameActivity.nativeSetVirtualKey(c.sentVk, true);
        }
        return true;
    }

    /** A held settings arrow steps again: the key goes up and down while the same press holds it. */
    private void scheduleRepeat(final Control c, final int key, final int token, long delay) {
        postDelayed(new Runnable() {
            @Override
            public void run() {
                if (!c.pressed || c.sentKey != key || c.repeatToken != token)
                    return;
                SDLActivity.onNativeKeyUp(key);
                SDLActivity.onNativeKeyDown(key);
                postDelayed(this, REPEAT_MS);
            }
        }, delay);
    }

    /** v1.0.3: the D-pad mirrors the keyboard's arrows for CLEO: in play, not in a rhythm / button minigame. */
    boolean cleoArrows() {
        return DpadMirror.active(frontend, psMinigame, notInPlay);
    }

    /** v1.0.3: the floating shortcuts show: in play, not in a menu, a cutscene, behind the eye or a gamepad. */
    boolean floatingShown() {
        return floating != null && !frontend && !notInPlay && padEnabled && !gamepadHidden && !userHidden
                && !cutscene && openMenu() == null;
    }

    /** v1.0.3: a new floating shortcut (GameActivity's dialog). v1.1.0 (55): never refused (no cap). */
    boolean addFloatingShortcut(FloatingShortcut shortcut) {
        if (floating == null)
            return false;
        floating.add(shortcut);
        invalidate();
        return true;
    }

    /** v1.0.3: the floating shortcuts as they are saved now (after the backup was restored into the prefs). */
    void reloadFloating() {
        if (floating != null) {
            loadFloating();
            invalidate();
        }
    }

    /** v1.1.0 (55): every saved shortcut; a broken line is skipped and said, the others are kept. */
    private void loadFloating() {
        String saved = prefs.getString(HudBackupStore.KEY_FLOATING, "");
        floating.load(FloatingShortcut.decodeList(saved));
        int broken = FloatingShortcut.brokenLines(saved);
        if (broken > 0)
            showToast(broken + " shortcut melayang rusak dilewati; yang lain tetap dipakai");
    }

    /** v1.0.3: a physical gamepad's D-pad key (GameActivity.dispatchKeyEvent): the arrow for CLEO, or 0. */
    static int gamepadArrowVk(int keyCode) {
        return DpadMirror.gamepadVk(keyCode);
    }

    /** The keyboard arrow a D-pad button also holds in a script menu, or 0. */
    static int scriptMenuKey(int padButton) {
        switch (padButton) {
            case PAD_DPAD_UP: return ModControls.VK_UP;
            case PAD_DPAD_DOWN: return ModControls.VK_DOWN;
            case PAD_DPAD_LEFT: return ModControls.VK_LEFT;
            case PAD_DPAD_RIGHT: return ModControls.VK_RIGHT;
            default: return 0;
        }
    }

    /** Undoes what press() sent, whatever the screen is now; a brief script-menu tap is held MIN_PRESS_MS. */
    private void release(Control c) {
        if (!c.pressed)
            return;
        c.pressed = false;
        if (c.eightWay) { rhythmPad(c,false); return; }
        c.repeatToken++;
        if (c.sniperToggled) {
            // v1.0.4 (v54): the toggle's press: the finger is free again, the latch stays; nothing was sent to undo
            c.sniperToggled = false;
            sniperToggle.onRelease(c.pointerId);
            return;
        }
        if (HudLayoutManager.LEFT.equals(c.id) || HudLayoutManager.RIGHT.equals(c.id)) {
            Control other = controlById(HudLayoutManager.LEFT.equals(c.id) ? HudLayoutManager.RIGHT : HudLayoutManager.LEFT);
            setAxis(AXIS_LEFT_X, other != null && other.pressed ? (HudLayoutManager.LEFT.equals(other.id) ? -32767 : 32767) : 0);
            return;
        }
        if (c.nativeAct >= 0 && c.nativeAct < InputContract.ACT_COUNT) {
            // a brief tap stays held MIN_PRESS_MS so a game frame sees it (CPad::Update reads the held set once a
            // frame); a later press of the same action keeps it held
            final int act = c.nativeAct, token = nativeActTokens[act];
            Runnable up = () -> {
                if (nativeActTokens[act] == token)
                    nativeAction(act, false);
            };
            long left = MIN_PRESS_MS - (SystemClock.uptimeMillis() - c.downTime);
            if (left > 0)
                postDelayed(up, left);
            else
                up.run();
            return;
        }
        if (c.action == ACT_DYOM_HEIGHT) {
            if (HudLayoutManager.DYOM_UP.equals(c.id))
                dyomUp = false;
            else
                dyomDown = false;
            applyDyomCam();
            return;
        }
        if (c.action != ACT_NONE)
            return;
        final int key = c.sentKey, pad = c.sentPad, axis = c.sentAxis, vk = c.sentVk;
        final int[] axes = c.sentAxes;
        c.sentKey = 0;
        c.sentPad = -1;
        c.sentAxis = -1;
        c.sentAxes = null;
        c.sentVk = 0;
        Runnable up = () -> {
            if (key != 0)
                SDLActivity.onNativeKeyUp(key);
            if (pad != -1) {
                nativePadButton(pad, false);
                int scriptButton = scriptButtonOf(pad);
                if (scriptButton != -1)
                    nativeScriptPad(scriptButton, false);
            }
            if (axis != -1) {
                setAxis(axis, TRIGGER_RELEASED);
                nativeScriptPad(axis == AXIS_TRIGGER_LEFT ? ModControls.L2 : ModControls.R2, false);
            }
            if (axes != null) {
                for (int a : axes)
                    setAxis(a, TRIGGER_RELEASED);
            }
            if (vk != 0)
                GameActivity.nativeSetVirtualKey(vk, false);
        };
        long left = MIN_PRESS_MS - (SystemClock.uptimeMillis() - c.downTime);
        if (c.holdBrief && left > 0)
            postDelayed(up, left);
        else
            up.run();
        c.holdBrief = false;
    }

    private void updateStick(float x, float y) {
        // travel from where the thumb landed, not from the drawn ring's centre
        float dx = (x - stickOriginX) / stickRadius;
        float dy = (y - stickOriginY) / stickRadius;
        float length = (float) Math.hypot(dx, dy);

        float shownX = dx, shownY = dy;
        if (length > 1f) {
            shownX /= length;
            shownY /= length;
            length = 1f;
        }
        knobX = stickX + shownX * stickRadius * 0.62f;
        knobY = stickY + shownY * stickRadius * 0.62f;

        if (frontend) {
            updateMenuDirection(FORWARD, -dy);
            updateMenuDirection(BACK, dy);
            updateMenuDirection(LEFT, -dx);
            updateMenuDirection(RIGHT, dx);
            return;
        }

        // the pad's own dead zone is 0.3 of the radius in CapturePad; below it the stick is
        // centred, and the knob still follows the thumb so the pad feels alive
        if (length < STICK_DEAD) {
            setStickAxes(0, 0);
            return;
        }
        setStickAxes((int) (shownX * 32767f), (int) (shownY * 32767f));
    }

    private void updateLook(float x, float y) {
        // Drag-to-look: only the distance moved since the last event is the camera's
        // travel. run() sends it as relative mouse motion once an animation frame, so a
        // quick swipe turns further than a slow one and a resting thumb stops the camera.
        float dx = x - lookLastX;
        float dy = y - lookLastY;
        lookLastX = x;
        lookLastY = y;
        if (poolActive()) {
            float reach = Math.max(1f, Math.min(getWidth(), getHeight()) * 0.13f);
            setAxis(AXIS_RIGHT_X, Math.round(32767f * Math.max(-1f, Math.min(1f, (x - cueOriginX) / reach))));
            setAxis(AXIS_RIGHT_Y, Math.round(32767f * Math.max(-1f, Math.min(1f, (y - cueOriginY) / reach))));
        }
        if (invertLookX)
            dx = -dx;
        if (invertLookY)
            dy = -dy;
        lookAccX += dx;
        lookAccY += dy;
    }

    private void beginLook(float x, float y) {
        cueOriginX = x;
        cueOriginY = y;
        lookLastX = x;
        lookLastY = y;
        lookAccX = lookAccY = 0f;
        mouseRemX = mouseRemY = 0f;
        if (!lookTicking) {
            lookTicking = true;
            postOnAnimation(this);
        }
    }

    /** One animation frame of the camera drag. */
    @Override
    public void run() {
        if (lookPointer == -1) {
            lookTicking = false;
            return;
        }
        // v1.0.0 (v41): DYOM_CAM: the drag also turns DYOM's camera, as the left stick alone (its "cursor keys")
        if (dyomCamOn) {
            dyomDrag.frame(lookAccX, lookAccY, SystemClock.uptimeMillis(), Math.min(getWidth(), getHeight()),
                    lookSensitivity);
            applyDyomCam();
        }
        // This frame's drag, as relative mouse motion. The game's mouse camera turns a
        // pixel of mouse at a time, so quick swipes and slow ones behave the same way
        // they do on the PC.
        sendLookMouse(lookAccX, lookAccY);
        lookAccX = lookAccY = 0f;
        postOnAnimation(this);
    }

    /**
     * The game's third-person camera reads the mouse, not the right stick: hand it the
     * drag as whole mouse counts, keeping the fraction for the next frame. The PC's
     * camera code takes mouse Y with its sign opposite to the screen's, so it is
     * flipped here (the launcher's invert switches have already been applied).
     */
    private void sendLookMouse(float dx, float dy) {
        dy = -dy;
        dx *= lookSensitivity;
        dy *= lookSensitivity;
        dx += mouseRemX;
        dy += mouseRemY;
        int ix = (int) dx;
        int iy = (int) dy;
        mouseRemX = dx - ix;
        mouseRemY = dy - iy;
        if (ix != 0 || iy != 0) {
            // Keep the second finger independent of SDL joystick motion. Submit once,
            // without toggling the cursor or treating a swipe as a physical mouse.
            if ((nativeState.caps & InputContract.CAP_SWIMMING) != 0 && !dyomCamOn && !poolActive())
                GameActivity.nativeSwimLook(ix, iy);
            else
                SDLActivity.onNativeMouse(0, 2 /* ACTION_MOVE */, ix, iy, true);
        }
    }

    private void setAxis(int axis, int value) {
        // only send a change: SDL's event queue and the game's pad code both read these, and
        // a stream of identical values would keep the event thread busy
        if (axis == AXIS_LEFT_X) {
            if (leftAxisX == value)
                return;
            leftAxisX = value;
        } else if (axis == AXIS_LEFT_Y) {
            if (leftAxisY == value)
                return;
            leftAxisY = value;
        } else if (axis == AXIS_RIGHT_X) {
            if (rightAxisX == value)
                return;
            rightAxisX = value;
        } else if (axis == AXIS_RIGHT_Y) {
            if (rightAxisY == value)
                return;
            rightAxisY = value;
        } else if (axis == AXIS_TRIGGER_LEFT) {
            if (leftTrigger == value)
                return;
            leftTrigger = value;
        } else if (axis == AXIS_TRIGGER_RIGHT) {
            if (rightTrigger == value)
                return;
            rightTrigger = value;
        }
        nativePadAxis(axis, value);
    }

    private void updateMenuDirection(int direction, float amount) {
        // hysteresis, so a thumb resting on a threshold doesn't scroll a menu forever
        float threshold = directionHeld[direction] ? MENU_OFF : MENU_ON;
        setMenuDirection(direction, amount > threshold);
    }

    private void setMenuDirection(int direction, boolean on) {
        if (directionHeld[direction] == on)
            return;
        directionHeld[direction] = on;
        for (int key : MENU_KEYS[direction]) {
            if (on)
                SDLActivity.onNativeKeyDown(key);
            else
                SDLActivity.onNativeKeyUp(key);
        }
    }

    /** The skip tap's ENTER goes up (its finger lifted, or play started under it). */
    private void endSkipTap() {
        if (skipPointer != -1) {
            skipPointer = -1;
            SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_ENTER);
        }
    }

    /** Releases everything: called when the game pauses, loses focus, or opens a menu. */
    public void releaseAll() {
        // v1.0.4 (v54): a pause, a lost focus, the menus, hidden controls: the latched scope goes too, at once
        removeCallbacks(sniperTick);
        sniperToggle.hardReset("release all");
        endSkipTap();
        if (toolbar != null)
            toolbar.releaseAll();
        if (floating != null)
            floating.releaseAll();
        if (toolbar != null) {
            GameActivity.nativeSetVirtualKeyOwner(InputContract.OWNER_KEYBOARD, -1, false);
            GameActivity.nativeSetVirtualKeyOwner(InputContract.OWNER_SHORTCUT, -1, false);
        }
        luaButtons.releaseAll();  // v1.1.0 (55) P10: one release each to native (ACTION_CANCEL comes here too)
        // a pause, a lost focus or the game's menu: an open CHEAT or CLEO menu goes with its keys
        closeMenus();
        // v1.1.0 (56) P06: every source's pad buttons and every contextual action; releaseTouches then lets a still
        // held keyboard key or latched scope assert itself again, as v55's single mask did
        nativeScriptPadOwner(InputContract.OWNER_ALL, -1, false);
        nativeAction(-1, false);
        releaseTouches();
    }

    // ---- the game's menus and map, by touch ----------------------------------

    /**
     * Forgets the fingers on the menus. cancel: also let the game's button go now (the menu or the map changed under
     * a finger); a new touch does not cancel, so a quick second tap never cuts the first one's click short.
     */
    private void resetFrontendTouches(boolean cancel) {
        boolean wasDragging = menuDragging;
        menuPointer = -1;
        menuDragging = false;
        menuMoved = false;
        mapPointerA = mapPointerB = -1;
        if (cancel || wasDragging)
            nativeMenuPointer(MENU_CANCEL, 0f, 0f);
    }

    private void frontendDown(int id, float x, float y, long time) {
        int w = Math.max(1, getWidth()), h = Math.max(1, getHeight());
        if (mapScreen) {
            if (mapPointerA == -1) {
                mapPointerA = id;
                mapLastAX = x;
                mapLastAY = y;
                // a touch that does not move is a tap: the waypoint, or the map's own row below it
                tapPointer = id;
                tapDownX = x;
                tapDownY = y;
                tapDownTime = time;
            } else if (mapPointerB == -1) {
                mapPointerB = id;
                mapLastBX = x;
                mapLastBY = y;
                tapPointer = -1;  // two fingers are a pinch, never a tap
            }
            return;
        }
        if (menuPointer == -1) {
            menuPointer = id;
            menuDownX = x;
            menuDownY = y;
            menuDragging = false;
            menuMoved = false;
            menuPoint(MENU_HOVER, x, y);
        }
    }

    private boolean frontendMove(MotionEvent event) {
        int w = Math.max(1, getWidth()), h = Math.max(1, getHeight());
        float slop = tapSlop();
        if (mapScreen) {
            int ia = mapPointerA == -1 ? -1 : event.findPointerIndex(mapPointerA);
            int ib = mapPointerB == -1 ? -1 : event.findPointerIndex(mapPointerB);
            if (ia != -1 && ib != -1) {
                float ax = event.getX(ia), ay = event.getY(ia), bx = event.getX(ib), by = event.getY(ib);
                MapGesture g = MapGesture.pinch(mapLastAX, mapLastAY, mapLastBX, mapLastBY, ax, ay, bx, by, w, h);
                if (g != null)
                    nativeMapGesture(g.dx, g.dy, g.zoom, g.cx, g.cy);
                mapLastAX = ax;
                mapLastAY = ay;
                mapLastBX = bx;
                mapLastBY = by;
            } else if (ia != -1) {
                float ax = event.getX(ia), ay = event.getY(ia);
                if (tapPointer == mapPointerA && Math.hypot(ax - tapDownX, ay - tapDownY) > slop)
                    tapPointer = -1;
                if (tapPointer != mapPointerA && (ax != mapLastAX || ay != mapLastAY)) {
                    // the whole way from the last sent place, so the slop a tap allows is not lost from a pan
                    nativeMapGesture((ax - mapLastAX) / w, (ay - mapLastAY) / h, 1f, 0f, 0f);
                    mapLastAX = ax;
                    mapLastAY = ay;
                }
            }
            return false;
        }
        if (menuPointer == -1)
            return false;
        int i = event.findPointerIndex(menuPointer);
        if (i == -1)
            return false;
        float x = event.getX(i), y = event.getY(i);
        float dx = x - menuDownX, dy = y - menuDownY;
        if (!menuDragging && !menuMoved && Math.abs(dx) > slop && Math.abs(dx) > Math.abs(dy) * 1.2f) {
            // sideways: a slider (brightness, volumes, draw distance, mouse speed) follows the held button
            menuDragging = true;
            menuPoint(MENU_DRAG_BEGIN, x, y);
            return false;
        }
        if (!menuDragging && Math.hypot(dx, dy) > slop * 2f)
            menuMoved = true;  // a slide over the list: the cursor follows, and lifting picks nothing
        menuPoint(MENU_HOVER, x, y);
        return false;
    }

    private void frontendUp(int id, float x, float y, long time, MotionEvent event) {
        int w = Math.max(1, getWidth()), h = Math.max(1, getHeight());
        if (mapScreen) {
            if (id == tapPointer) {
                tapPointer = -1;
                if (time - tapDownTime < 350 && Math.hypot(x - tapDownX, y - tapDownY) <= tapSlop()) {
                    // On PC the small right hand legend hint reads "L". Make that row tappable.
                    float nx = normalized(x, 0), ny = normalized(y, 1);
                    if (nx >= 0.77f && ny >= 407f / 448f && ny <= 425f / 448f)
                        nativeMapTap(nx, ny);
                    else if (ny >= MAP_ROW_TOP)
                        menuPoint(MENU_CLICK, x, y);  // the map screen's own entries
                    else
                        nativeMapTap(normalized(x, 0), normalized(y, 1));
                }
            }
            if (id == mapPointerB) {
                mapPointerB = -1;
            } else if (id == mapPointerA) {
                // the second finger, if any, carries the pan on from where it is now
                mapPointerA = mapPointerB;
                mapLastAX = mapLastBX;
                mapLastAY = mapLastBY;
                mapPointerB = -1;
            }
            return;
        }
        if (id != menuPointer)
            return;
        menuPointer = -1;
        if (menuDragging)
            menuPoint(MENU_RELEASE, x, y);
        else if (!menuMoved)
            menuPoint(MENU_CLICK, x, y);
        menuDragging = false;
        menuMoved = false;
    }

    /** What fingers hold; the toolbar's latched SHIFT and CTRL stay down. */
    private void releaseTouches() {
        resetFrontendTouches(false);
        if (toolbar != null)
            toolbar.releaseHeld();
        GtaMenu menu = openMenu();
        if (menu != null)
            menu.resetTouches();
        for (Control c : controls) {
            if (c.pointerId != -1 || c.pressed) {
                release(c);
                c.pointerId = -1;
            }
        }
        releaseStick();
        releaseLook();
        tapPointer = -1;
        for (int d = 0; d < 4; d++)
            setMenuDirection(d, false);
        setAxis(AXIS_TRIGGER_LEFT, TRIGGER_RELEASED);
        setAxis(AXIS_TRIGGER_RIGHT, TRIGGER_RELEASED);
        nativeScriptPad(-1, false);
        // v1.0.4 (v54): a new gesture keeps a latched scope: the scripts' R1 again (the pad's R1 was never let go)
        sniperToggle.reassert();
        if (toolbarHost != null)
            toolbarHost.reassertEnginePads();
        invalidate();
    }
}
