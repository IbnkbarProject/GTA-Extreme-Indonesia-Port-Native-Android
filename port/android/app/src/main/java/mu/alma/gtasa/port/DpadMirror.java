package mu.alma.gtasa.port;

/**
 * v1.0.3: the D-pad as the keyboard's arrows for CLEO (0AB0), the touch D-pad's and a physical gamepad's. v1.0.2 sent
 * the arrows only while a script's menu was open; Cheat Indonesia.cs's Atur Waktu and other GTA Extreme Indonesia
 * scripts read them with no menu of the game's, so the arrows are mirrored whenever the game plays: not in the game's
 * own menus (the front end), not in a rhythm / button minigame (its pad is the minigame's) and not before play. No
 * Android classes: the host tests run it.
 */
final class DpadMirror {

    // TouchControlsView's virtual pad buttons (SDL's game controller numbering)
    static final int PAD_DPAD_UP = 11, PAD_DPAD_RIGHT = 12, PAD_DPAD_DOWN = 13, PAD_DPAD_LEFT = 14;
    // android.view.KeyEvent's codes (KEYCODE_DPAD_UP .. KEYCODE_DPAD_RIGHT, KEYCODE_BUTTON_Y)
    static final int KEYCODE_DPAD_UP = 19, KEYCODE_DPAD_DOWN = 20, KEYCODE_DPAD_LEFT = 21, KEYCODE_DPAD_RIGHT = 22,
            KEYCODE_BUTTON_Y = 100;

    private DpadMirror() {
    }

    /** Whether the D-pad's arrows go to CLEO now. */
    static boolean active(boolean frontend, boolean psMinigame, boolean notInPlay) {
        return !frontend && !psMinigame && !notInPlay;
    }

    /** The arrow a touch D-pad button holds, or 0. */
    static int padVk(int padButton) {
        switch (padButton) {
            case PAD_DPAD_UP: return ModControls.VK_UP;
            case PAD_DPAD_DOWN: return ModControls.VK_DOWN;
            case PAD_DPAD_LEFT: return ModControls.VK_LEFT;
            case PAD_DPAD_RIGHT: return ModControls.VK_RIGHT;
            default: return 0;
        }
    }

    /** The arrow a physical gamepad's D-pad key holds, or 0. */
    static int gamepadVk(int keyCode) {
        switch (keyCode) {
            case KEYCODE_DPAD_UP: return ModControls.VK_UP;
            case KEYCODE_DPAD_DOWN: return ModControls.VK_DOWN;
            case KEYCODE_DPAD_LEFT: return ModControls.VK_LEFT;
            case KEYCODE_DPAD_RIGHT: return ModControls.VK_RIGHT;
            default: return 0;
        }
    }

    /** What a touch D-pad press sends as an arrow: in a script menu always, in play when active(). */
    static int pressVk(int padButton, boolean scriptMenu, boolean frontend, boolean psMinigame, boolean notInPlay) {
        if (scriptMenu || active(frontend, psMinigame, notInPlay))
            return padVk(padButton);
        return 0;
    }
}
