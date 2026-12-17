package mu.alma.gtasa.port;

import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.os.SystemClock;

import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

/**
 * The KEY panel (the left dock's keyboard button opens it) of keyboard keys (DYOM's), for the scripts
 * that read a PC keyboard (CLEO's 0AB0). The CLEO pill opens the CLEO menu (GtaMenu), drawn and
 * touched by TouchControlsView. TouchControlsView owns the touches
 * and offers each one here first: a finger that lands on a pill or a panel, a button or the
 * gap between two, belongs to this class until it lifts, so it never turns the camera,
 * moves the stick or presses the pad underneath.
 */
final class ModToolbar {

    /** What the buttons act on; TouchControlsView passes them to the game. */
    interface Host {
        void key(int vk, boolean down);

        /** The keys go down together and stay for at least this many game frames. */
        void pulse(int[] vks, int frames);

        /** A pad button, numbered as ModControls numbers them (the scripts' numbers). */
        void pad(int button, boolean down);

        void cheat(String word);

        /**
         * v1.0.1: a letter or digit typed on the panel, for PC's cheat string, as a PC keyboard fills it: a script's
         * test_cheat ("DBALL") reads it (GameActivity: nativeQueueCheatChar). Not while DYOM takes a text, nor with
         * SHIFT, CTRL or ALT down.
         */
        default void cheatChar(char c) {
        }

        void showKeyboard();

        /** controls_cleo.ini as it is now; the packs of its groups that are off go in offPacks. */
        ModControls.Config shortcuts(Set<String> offPacks);

        /** The CLEO pill: open the CLEO menu. */
        void openCleoMenu();

        /** v1.0.0: the CLEO menu's auto-hide, AUTO tab and Madara switch for config, or null for none. */
        default GtaMenu.CleoExtras cleoExtras(ModControls.Config config, Set<String> offPacks) {
            return null;
        }

        /** v1.0.0: the keyboard panel's mode (KB_COMPACT or KB_QWERTY) or place changed: saved by the host. */
        default void keyboardChanged(String mode, String place) {
        }
    }

    static final int PAD = 0, DYOM = 1, CLEO = 2;

    /** v1.0.0: the keyboard panel's two layouts (LauncherSettings.KEY_KB_MODE). */
    static final String KB_COMPACT = "compact", KB_QWERTY = "qwerty";

    /** How long a tapped key stays down, so that a script's loop cannot miss it. */
    static final int PULSE_FRAMES = 8;
    /** A SHIFT, CTRL or CAPS press shorter than this latches; a longer one is a hold. */
    static final long LATCH_TAP_MS = 400;
    private static final int KEYS = 0, PADS = 1, MODE = 3, LATCH = 4, KEYBOARD = 5,
            FILTERS = 6, NUMBERS = 7, KB_MODE = 8, RESET = 9, CLOSE = 10, FKEYS = 11, HOLD = 12;

    // v1.0.0: QWERTY's look: a light dark glass panel, semi-transparent keys with a thin bright rim, white text
    static final int QWERTY_PANEL = 0x7A0B0F14, QWERTY_KEY = 0x8C18202A, QWERTY_KEY_ON = 0xB0466030,
            QWERTY_RIM = 0x99DDE3E8, HEADER_FILL = 0xB00B0F14, GOLD = 0xFFE8A838;

    static final class Button {
        final String label;
        final int type;
        final RectF rect = new RectF();
        int[] keys = new int[0];
        int[] pads = new int[0];
        int value;           // the mode
        int pointerId = -1;
        boolean padsSent;    // v1.0.0 (v41): the press sent its pads (not while DYOM took a text)
        boolean wasLatched;
        // v1.0.1: TAHAN: this press holds its keys when it lifts (holdLatch) / let go of keys TAHAN held (holdUnlatch)
        boolean holdLatch, holdUnlatch;
        long downTime;
        float weight = 1f;   // its share of a row

        Button(String label, int type) {
            this.label = label;
            this.type = type;
        }
    }

    private final Host host;
    private float scale;

    final List<Button> buttons = new ArrayList<Button>();
    final RectF panel = new RectF();
    /** v1.0.0: the thin bar over the panel: RINGKAS | QWERTY, the reset and the close; the rest of it drags. */
    final RectF header = new RectF();
    /** v1.0.0 (v41): where the header shows KETIK DYOM while DYOM takes a text (QWERTY), between its buttons. */
    final RectF typingBadge = new RectF();
    /** v1.0.0: where the panel is, as an offset from its default place (the header's drag). */
    final PanelPlacement place = new PanelPlacement();
    private final Set<Integer> pointers = new HashSet<Integer>();
    private final Set<Integer> latched = new HashSet<Integer>();

    private int mode = PAD;
    private String kbMode = KB_COMPACT;
    private boolean filtersOpen, numbersOpen, fkeysOpen;
    // v1.0.1: TAHAN (QWERTY's bottom row): while on, a tapped key stays down until it's tapped again or TAHAN goes off
    // (DBALL Z's "hold TAB, then press 1" with one finger, or two keys held for a third)
    private boolean holdMode;
    // v1.0.0 (v41): DYOM takes a text (the game's state bit 16384): Y and N type only, the CLEO scripts are held
    private boolean dyomTyping;
    private int missionPack;
    private int width, height;
    private float[] insets = new float[4];
    // the panel's default place (without the drag) and the offset it is drawn at now
    private final RectF home = new RectF();
    private float headerH, offsetX, offsetY;

    ModToolbar(Host host, float scale) {
        this.host = host;
        // the panels keep their size above this, or they would reach the D-pad
        this.scale = Math.max(0.7f, Math.min(scale, 1.05f));
    }

    int mode() {
        return mode;
    }

    String keyboardMode() {
        return kbMode;
    }

    /** The dock's keyboard button: the KEY panel opens, or closes back to the pad. */
    void toggleKeyboard() {
        setMode(mode == DYOM ? PAD : DYOM);
    }

    boolean keyboardOpen() {
        return mode == DYOM;
    }

    /** The mission pack that runs (DYOM's), 0 for none: the dock's keyboard button shows an amber dot. */
    int missionPack() {
        return missionPack;
    }

    void setSize(int w, int h) {
        width = w;
        height = h;
        rebuild();
    }

    /** v1.0.0: the controls' size from the in-game settings. */
    void setScale(float scale) {
        this.scale = Math.max(0.7f, Math.min(scale, 1.05f));
        rebuild();
    }

    /** v1.0.0: RINGKAS (KB_COMPACT) or QWERTY (KB_QWERTY); anything else is RINGKAS. */
    void setKeyboardMode(String next) {
        String value = KB_QWERTY.equals(next) ? KB_QWERTY : KB_COMPACT;
        if (value.equals(kbMode))
            return;
        kbMode = value;
        if (mode == DYOM) {
            releaseAll();
            rebuild();
        }
    }

    /** v1.0.0: the display cutout's safe insets (fractions: left, right, top, bottom) the header keeps inside. */
    void setSafeInsets(float[] fractions) {
        insets = fractions == null ? new float[4] : fractions.clone();
        reposition();
    }

    /**
     * v1.0.0 (v41): DYOM takes a text (a title, a line): Y and N then only type their letter, as the D-pad's right / left
     * would answer DYOM's menu instead; the game holds every CLEO script's keys meanwhile (cleo.cpp PortIsDyomTyping).
     */
    void setDyomTyping(boolean typing) {
        dyomTyping = typing;
    }

    boolean dyomTyping() {
        return dyomTyping;
    }

    /** v1.0.0 (v41): the header's KETIK DYOM badge is drawn (QWERTY's panel open while DYOM takes a text). */
    boolean typingBadgeShown() {
        return dyomTyping && mode == DYOM && KB_QWERTY.equals(kbMode) && !typingBadge.isEmpty();
    }

    void setMissionPack(int id) {
        missionPack = id;
    }

    // ---- layout ----------------------------------------------------------

    private void rebuild() {
        releaseHeld();
        buttons.clear();
        panel.setEmpty();
        header.setEmpty();
        typingBadge.setEmpty();
        home.setEmpty();
        offsetX = 0f;
        offsetY = 0f;
        if (width <= 0 || height <= 0)
            return;
        float unit = Math.min(width, height);

        // the PAD / KEY / CLEO pills are the overlay's left dock now (TouchControlsView): only the KEY panel is here
        if (mode == DYOM) {
            if (KB_QWERTY.equals(kbMode))
                buildQwerty(unit);
            else
                buildDyom(unit);
            buildHeader(unit);
            home.set(header.left, header.top, panel.right, panel.bottom);
            reposition();
        }
    }

    /** The panel moved to its placed offset (clamped to the screen and the safe insets). */
    private void reposition() {
        if (home.isEmpty())
            return;
        float[] offset = place.offsetPx(home.left, home.top, home.right, home.bottom, headerH, width, height,
                insets);
        float dx = offset[0] - offsetX, dy = offset[1] - offsetY;
        if (dx == 0f && dy == 0f)
            return;
        offsetX = offset[0];
        offsetY = offset[1];
        panel.offset(dx, dy);
        header.offset(dx, dy);
        typingBadge.offset(dx, dy);
        for (Button button : buttons)
            button.rect.offset(dx, dy);
    }

    /** RINGKAS: DYOM's shortcuts, as 7A to 7I had them. */
    private void buildDyom(float unit) {
        float left = width * 0.37f, right = width * 0.73f;
        float top = height * 0.232f;
        float rowH = unit * 0.080f * scale;

        row(left, right, top, rowH,
                // the menus read the pad (PC's Y and N are its D-pad right and left); the
                // keys go too, for the scripts that read them
                padKey("Y", ModControls.DPAD_RIGHT, 'Y'),
                padKey("N", ModControls.DPAD_LEFT, 'N'),
                keys("Y+N", 'Y', 'N'),
                keys("ENTER", ModControls.VK_RETURN),
                keys("BACK", ModControls.VK_BACK));
        row(left, right, top + rowH, rowH,
                keys("SPACE", ModControls.VK_SPACE),
                latch("SHIFT", ModControls.VK_SHIFT),
                latch("CTRL", ModControls.VK_CONTROL),
                latch("CAPS", ModControls.VK_CAPITAL),
                new Button("KB", KEYBOARD));
        row(left, right, top + rowH * 2, rowH,
                new Button("H C B P S", FILTERS),
                new Button("0-9", NUMBERS),
                keys("L", 'L'),
                keys("CTRL+P", ModControls.VK_CONTROL, 'P'));
        int rows = 3;
        if (filtersOpen) {
            row(left, right, top + rowH * rows, rowH,
                    keys("H", 'H'), keys("C", 'C'), keys("B", 'B'), keys("P", 'P'), keys("S", 'S'));
            rows++;
        }
        if (numbersOpen) {
            row(left, right, top + rowH * rows, rowH,
                    keys("1", '1'), keys("2", '2'), keys("3", '3'), keys("4", '4'), keys("5", '5'));
            row(left, right, top + rowH * (rows + 1), rowH,
                    keys("6", '6'), keys("7", '7'), keys("8", '8'), keys("9", '9'), keys("0", '0'));
            rows += 2;
        }
        panel.set(left - unit * 0.01f, top - unit * 0.008f,
                right + unit * 0.01f, top + rowH * rows + unit * 0.008f);
    }

    static final int VK_ESCAPE = 0x1B, VK_ALT = 0x12, VK_F1 = 0x70;

    /** QWERTY: the whole keyboard, five rows (and F1-F12 over them while that key is on). */
    private void buildQwerty(float unit) {
        float panelW = Math.min(width * 0.66f, unit * 1.55f);
        float left = (width - panelW) * 0.5f, right = left + panelW;
        float rowH = unit * 0.074f * scale;
        float top = height * 0.30f;
        int rows = 0;
        if (fkeysOpen) {
            Button[] f = new Button[12];
            for (int i = 0; i < 12; i++)
                f[i] = keys("F" + (i + 1), VK_F1 + i);
            row(left, right, top, rowH, (Object[]) f);
            rows++;
        }
        row(left, right, top + rowH * rows++, rowH, w(1.2f, keys("ESC", VK_ESCAPE)),
                keys("1", '1'), keys("2", '2'), keys("3", '3'), keys("4", '4'), keys("5", '5'),
                keys("6", '6'), keys("7", '7'), keys("8", '8'), keys("9", '9'), keys("0", '0'),
                w(1.5f, keys("BACK", ModControls.VK_BACK)));
        row(left, right, top + rowH * rows++, rowH, gap(0.35f), letters("QWERTYUIOP", 1.2f), gap(0.35f));
        row(left, right, top + rowH * rows++, rowH, gap(0.6f), letters("ASDFGHJKL", 1.2f),
                w(1.3f, keys("ENTER", ModControls.VK_RETURN)));
        row(left, right, top + rowH * rows++, rowH, w(1.6f, latch("SHIFT", ModControls.VK_SHIFT)),
                letters("ZXCVBNM", 1.2f), w(1.2f, keys("\u2191", ModControls.VK_UP)),
                w(1.5f, new Button("KB", KEYBOARD)));
        row(left, right, top + rowH * rows++, rowH, w(1.4f, latch("CTRL", ModControls.VK_CONTROL)),
                // v1.0.1: TAB latches as SHIFT does (DBALL Z's transformations are "hold TAB, then 1 to 6"); TAHAN
                // holds any key
                w(1.3f, latch("ALT", VK_ALT)), w(1.3f, latch("TAB", ModControls.VK_TAB)),
                w(2.9f, keys("SPACE", ModControls.VK_SPACE)), w(1.2f, new Button("TAHAN", HOLD)),
                w(1.2f, keys("\u2190", ModControls.VK_LEFT)),
                w(1.2f, keys("\u2193", ModControls.VK_DOWN)), w(1.2f, keys("\u2192", ModControls.VK_RIGHT)),
                w(1.0f, new Button("F1-12", FKEYS)));
        panel.set(left - unit * 0.01f, top - unit * 0.008f, right + unit * 0.01f,
                top + rowH * rows + unit * 0.008f);
    }

    /** The header bar over the panel: RINGKAS | QWERTY on the left, the reset and the close on the right. */
    private void buildHeader(float unit) {
        headerH = Math.max(unit * 0.052f, Math.min(unit * 0.07f, unit * 0.058f * scale));
        header.set(panel.left, panel.top - headerH, panel.right, panel.top);
        float pad = headerH * 0.12f;
        float segW = Math.min(header.width() * 0.26f, headerH * 2.6f);
        Button compact = new Button("RINGKAS", KB_MODE);
        compact.value = 0;
        Button qwerty = new Button("QWERTY", KB_MODE);
        qwerty.value = 1;
        place(compact, header.left + pad, header.top + pad, header.left + pad + segW, header.bottom - pad, 0f);
        place(qwerty, header.left + pad + segW, header.top + pad, header.left + pad + segW * 2f,
                header.bottom - pad, 0f);
        float size = headerH - pad * 2f;
        Button close = new Button("\u00D7", CLOSE);
        place(close, header.right - pad - size * 1.3f, header.top + pad, header.right - pad, header.bottom - pad,
                0f);
        Button reset = new Button("\u21BA", RESET);
        place(reset, close.rect.left - pad - size * 1.3f, header.top + pad, close.rect.left - pad,
                header.bottom - pad, 0f);
        // v1.0.0 (v41): KETIK DYOM's place, centred between QWERTY and the reset
        float from = qwerty.rect.right + pad, to = reset.rect.left - pad;
        float badgeW = Math.min(to - from, headerH * 3.6f);
        if (badgeW > headerH) {
            float mid = (from + to) * 0.5f;
            typingBadge.set(mid - badgeW * 0.5f, header.top + pad, mid + badgeW * 0.5f, header.bottom - pad);
        }
    }

    private static Button w(float weight, Button button) {
        button.weight = weight;
        return button;
    }

    /** A blank of a row (not a button). */
    private static Button gap(float weight) {
        return w(weight, new Button("", -1));
    }

    private static Button[] letters(String keys, float weight) {
        Button[] out = new Button[keys.length()];
        for (int i = 0; i < out.length; i++) {
            char c = keys.charAt(i);
            // v1.0.0 (v41): Y and N as RINGKAS has them: DYOM's menu reads the D-pad's right / left (PC's Y / N), the
            // key goes too; while DYOM takes a text only the key (press)
            Button key = c == 'Y' ? padKey("Y", ModControls.DPAD_RIGHT, 'Y')
                    : c == 'N' ? padKey("N", ModControls.DPAD_LEFT, 'N')
                    : keys(String.valueOf(c), c);
            out[i] = w(weight, key);
        }
        return out;
    }

    private static Button keys(String label, int... keys) {
        Button button = new Button(label, KEYS);
        button.keys = keys;
        return button;
    }

    private static Button padKey(String label, int pad, int key) {
        Button button = new Button(label, PADS);
        button.pads = new int[]{pad};
        button.keys = new int[]{key};
        return button;
    }

    private static Button latch(String label, int key) {
        Button button = new Button(label, LATCH);
        button.keys = new int[]{key};
        return button;
    }

    /** A row of cells, each its weight's share of the width; an array in the cells is spread in. */
    private void row(float left, float right, float top, float rowH, Object... cells) {
        List<Button> flat = new ArrayList<Button>();
        for (Object cell : cells) {
            if (cell instanceof Button[])
                flat.addAll(java.util.Arrays.asList((Button[]) cell));
            else
                flat.add((Button) cell);
        }
        float total = 0f;
        for (Button b : flat)
            total += b.weight;
        float x = left;
        for (Button b : flat) {
            float cellW = (right - left) * b.weight / total;
            if (b.type >= 0)
                place(b, x, top, x + cellW, top + rowH, Math.min(width, height));
            x += cellW;
        }
    }

    private void place(Button button, float left, float top, float right, float bottom, float unit) {
        float gap = unit * 0.005f;
        button.rect.set(left + gap, top + gap, right - gap, bottom - gap);
        buttons.add(button);
    }

    // ---- touch -----------------------------------------------------------

    /** True if this finger is the toolbar's. */
    boolean pointerDown(int id, float x, float y) {
        for (Button button : buttons) {
            if (button.rect.contains(x, y)) {
                pointers.add(id);
                if (button.pointerId == -1)
                    press(button, id);
                return true;
            }
        }
        // v1.0.0: the rest of the header drags the panel; a double tap puts it back
        if (!header.isEmpty() && header.contains(x, y)) {
            pointers.add(id);
            if (place.begin(id, x, y, SystemClock.uptimeMillis(), Math.min(width, height))) {
                reposition();
                host.keyboardChanged(null, place.save());
            }
            return true;
        }
        if (!panel.isEmpty() && panel.contains(x, y)) {
            pointers.add(id);
            return true;
        }
        return false;
    }

    /** v1.0.0: a finger moved: true when it dragged the panel (to redraw). */
    boolean pointerMove(int id, float x, float y) {
        if (!place.owns(id) || !place.move(id, x, y, width, height))
            return false;
        reposition();
        return true;
    }

    boolean owns(int id) {
        return pointers.contains(id);
    }

    List<Integer> ownedPointers() {
        return new ArrayList<Integer>(pointers);
    }

    void pointerUp(int id) {
        pointerUp(id, Float.NaN, Float.NaN);
    }

    void pointerUp(int id, float x, float y) {
        pointers.remove(id);
        if (place.owns(id)) {
            if (place.end(id, x, y, SystemClock.uptimeMillis()))
                host.keyboardChanged(null, place.save());
            return;
        }
        for (Button button : buttons) {
            if (button.pointerId == id) {
                release(button, true);
                break;
            }
        }
    }

    private void press(Button button, int id) {
        button.pointerId = id;
        button.downTime = SystemClock.uptimeMillis();
        switch (button.type) {
            case KEYS:
            case PADS:
                // v1.0.1: TAHAN on: a second tap on keys it holds lets them go
                button.holdUnlatch = holdMode && allLatched(button.keys);
                if (button.holdUnlatch) {
                    for (int key : button.keys) {
                        latched.remove(key);
                        host.key(key, false);
                    }
                    button.padsSent = false;
                    break;
                }
                button.holdLatch = holdMode && button.keys.length > 0;
                if (button.keys.length > 0) {
                    host.pulse(button.keys, PULSE_FRAMES);
                    for (int key : button.keys)
                        host.key(key, true);
                }
                // v1.0.1: a letter or digit into PC's cheat string too
                if (!dyomTyping && button.keys.length == 1 && cheatKey(button.keys[0]) && !modifierDown())
                    host.cheatChar((char) button.keys[0]);
                // v1.0.0 (v41): not while DYOM takes a text: Y / N would answer its menu, not type
                button.padsSent = !dyomTyping;
                if (button.padsSent) {
                    for (int pad : button.pads)
                        host.pad(pad, true);
                }
                break;
            case LATCH:
                button.wasLatched = latched.remove(button.keys[0]);
                host.pulse(button.keys, PULSE_FRAMES);
                host.key(button.keys[0], true);
                break;
            default:
                break;
        }
    }

    /** lifted: the finger came off the button; false when the toolbar lets it go by itself. */
    private void release(Button button, boolean lifted) {
        if (button.pointerId == -1)
            return;
        button.pointerId = -1;
        switch (button.type) {
            case KEYS:
            case PADS:
                if (button.holdUnlatch) {
                    // the press let TAHAN's keys go already
                    button.holdUnlatch = false;
                    break;
                }
                for (int key : button.keys) {
                    // v1.0.1: TAHAN's tap keeps the keys down
                    if (button.holdLatch && lifted)
                        latched.add(key);
                    // a latched SHIFT or CTRL stays down
                    else if (!latched.contains(key))
                        host.key(key, false);
                }
                button.holdLatch = false;
                // what the press sent, even if DYOM's typing changed since
                if (button.padsSent) {
                    for (int pad : button.pads)
                        host.pad(pad, false);
                }
                button.padsSent = false;
                break;
            case LATCH:
                if (lifted && !button.wasLatched
                        && SystemClock.uptimeMillis() - button.downTime < LATCH_TAP_MS)
                    latched.add(button.keys[0]);
                else
                    host.key(button.keys[0], false);
                break;
            case MODE:
                if (lifted)
                    setMode(button.value);
                break;
            case KEYBOARD:
                if (lifted)
                    host.showKeyboard();
                break;
            case FILTERS:
                if (lifted) {
                    filtersOpen = !filtersOpen;
                    rebuild();
                }
                break;
            case NUMBERS:
                if (lifted) {
                    numbersOpen = !numbersOpen;
                    rebuild();
                }
                break;
            case FKEYS:
                if (lifted) {
                    fkeysOpen = !fkeysOpen;
                    rebuild();
                }
                break;
            case HOLD:
                if (lifted)
                    setHoldMode(!holdMode);
                break;
            case KB_MODE:
                if (lifted) {
                    String next = button.value == 1 ? KB_QWERTY : KB_COMPACT;
                    if (!next.equals(kbMode)) {
                        setKeyboardMode(next);
                        host.keyboardChanged(kbMode, null);
                    }
                }
                break;
            case RESET:
                if (lifted) {
                    place.reset();
                    reposition();
                    host.keyboardChanged(null, place.save());
                }
                break;
            case CLOSE:
                if (lifted)
                    setMode(PAD);
                break;
            default:
                break;
        }
    }

    /** Lets go of what fingers hold; a latched SHIFT or CTRL stays. */
    void releaseHeld() {
        for (Button button : new ArrayList<Button>(buttons))
            release(button, false);
        pointers.clear();
        place.cancelAll();
    }

    /** Lets go of everything: pause, focus loss, a menu, another mode, the keyboard dialog. */
    void releaseAll() {
        releaseHeld();
        for (int key : latched)
            host.key(key, false);
        latched.clear();
    }

    boolean isLatched(int key) {
        return latched.contains(key);
    }

    /** v1.0.1: TAHAN on or off; off lets go of every key it, or a latch, holds. */
    void setHoldMode(boolean on) {
        holdMode = on;
        if (!on) {
            for (int key : latched)
                host.key(key, false);
            latched.clear();
        }
    }

    boolean holdMode() {
        return holdMode;
    }

    private boolean allLatched(int[] keys) {
        if (keys.length == 0)
            return false;
        for (int key : keys)
            if (!latched.contains(key))
                return false;
        return true;
    }

    /** v1.0.1: what PC's cheat string takes from a key: A to Z and 0 to 9 (the virtual keys are their ASCII). */
    static boolean cheatKey(int vk) {
        return (vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9');
    }

    /** v1.0.1: SHIFT, CTRL or ALT down (latched or under a finger): a shortcut, not a letter of a cheat. */
    private boolean modifierDown() {
        if (latched.contains(ModControls.VK_SHIFT) || latched.contains(ModControls.VK_CONTROL)
                || latched.contains(VK_ALT))
            return true;
        for (Button b : buttons) {
            if (b.type == LATCH && b.pointerId != -1 && (b.keys[0] == ModControls.VK_SHIFT
                    || b.keys[0] == ModControls.VK_CONTROL || b.keys[0] == VK_ALT))
                return true;
        }
        return false;
    }

    private void setMode(int next) {
        if (next == CLEO) {
            // the CLEO menu takes the screen; the toolbar keeps its mode under it
            releaseAll();
            host.openCleoMenu();
            return;
        }
        if (next == mode)
            return;
        releaseAll();
        mode = next;
        rebuild();
    }

    // ---- drawing ---------------------------------------------------------

    private boolean on(Button button) {
        return button.pointerId != -1
                || (button.type == MODE && button.value == mode)
                || (button.type == LATCH && latched.contains(button.keys[0]))
                || (button.type == FILTERS && filtersOpen)
                || (button.type == NUMBERS && numbersOpen)
                || (button.type == FKEYS && fkeysOpen)
                || (button.type == HOLD && holdMode)
                || ((button.type == KEYS || button.type == PADS) && allLatched(button.keys))
                || (button.type == KB_MODE && (button.value == 1) == KB_QWERTY.equals(kbMode));
    }

    private static boolean inHeader(Button button) {
        return button.type == KB_MODE || button.type == RESET || button.type == CLOSE;
    }

    void draw(Canvas canvas, Paint fill, Paint border, Paint label, int alpha) {
        float unit = Math.min(width, height);
        boolean qwerty = KB_QWERTY.equals(kbMode);
        label.setTypeface(Typeface.DEFAULT_BOLD);
        if (!panel.isEmpty()) {
            fill.setStyle(Paint.Style.FILL);
            fill.setColor(qwerty ? QWERTY_PANEL : Color.argb((int) (alpha * 0.45f), 8, 10, 12));
            canvas.drawRoundRect(panel, unit * 0.012f, unit * 0.012f, fill);
        }
        if (!header.isEmpty()) {
            fill.setStyle(Paint.Style.FILL);
            fill.setColor(HEADER_FILL);
            canvas.drawRoundRect(header, unit * 0.010f, unit * 0.010f, fill);
            if (typingBadgeShown()) {
                // v1.0.0 (v41): KETIK DYOM in gold: DYOM takes a text, the CLEO scripts wait
                float corner = typingBadge.height() * 0.3f;
                fill.setColor(GOLD);
                canvas.drawRoundRect(typingBadge, corner, corner, fill);
                headerText(canvas, label, "KETIK DYOM", typingBadge, 0xFF1A1206);
            } else {
                // a grip in the middle: the bar drags
                fill.setColor(0x66FFFFFF);
                float gy = header.centerY(), gw = header.height() * 0.9f;
                canvas.drawRect(header.centerX() - gw, gy - Math.max(1f, unit * 0.0016f), header.centerX() + gw,
                        gy + Math.max(1f, unit * 0.0016f), fill);
            }
        }
        border.setStyle(Paint.Style.STROKE);
        border.setStrokeWidth(Math.max(qwerty ? 1.5f : 2f, unit * (qwerty ? 0.0016f : 0.0022f)));
        for (int i = 0; i < buttons.size(); i++) {
            Button button = buttons.get(i);
            boolean on = on(button);
            float corner = button.rect.height() * 0.22f;
            fill.setStyle(Paint.Style.FILL);
            if (inHeader(button)) {
                fill.setColor(on ? GOLD : 0x33FFFFFF);
                canvas.drawRoundRect(button.rect, corner, corner, fill);
                headerText(canvas, label, button.label, button.rect, on ? 0xFF1A1206 : 0xFFF5F7F8);
                continue;
            }
            if (qwerty) {
                fill.setColor(on ? QWERTY_KEY_ON : QWERTY_KEY);
                canvas.drawRoundRect(button.rect, corner, corner, fill);
                border.setColor(on ? GOLD : QWERTY_RIM);
                canvas.drawRoundRect(button.rect, corner, corner, border);
                label.setShadowLayer(Math.max(1.5f, unit * 0.003f), 0f, Math.max(1f, unit * 0.0012f), 0xE6000000);
                text(canvas, label, button.label, button.rect, 255);
                label.clearShadowLayer();
                continue;
            }
            fill.setColor(on ? Color.argb((int) (alpha * 0.72f), 70, 96, 46)
                    : Color.argb((int) (alpha * 0.50f), 16, 18, 22));
            canvas.drawRoundRect(button.rect, corner, corner, fill);
            border.setColor(Color.argb((int) (alpha * 0.75f), 215, 222, 226));
            canvas.drawRoundRect(button.rect, corner, corner, border);
            text(canvas, label, button.label, button.rect, alpha);
        }
    }

    private void headerText(Canvas canvas, Paint paint, String text, RectF rect, int color) {
        float size = rect.height() * 0.56f;
        paint.setTextSize(size);
        float wide = paint.measureText(text);
        if (wide > rect.width() * 0.86f)
            paint.setTextSize(size * rect.width() * 0.86f / wide);
        paint.setColor(color);
        canvas.drawText(text, rect.centerX(), rect.centerY() - (paint.ascent() + paint.descent()) * 0.5f, paint);
    }

    private void text(Canvas canvas, Paint paint, String text, RectF rect, int alpha) {
        float size = rect.height() * 0.42f;
        paint.setTextSize(size);
        float wide = paint.measureText(text);
        if (wide > rect.width() * 0.92f)
            paint.setTextSize(size * rect.width() * 0.92f / wide);
        paint.setColor(Color.argb(alpha, 245, 247, 248));
        canvas.drawText(text, rect.centerX(), rect.centerY() - (paint.ascent() + paint.descent()) * 0.5f, paint);
    }
}
