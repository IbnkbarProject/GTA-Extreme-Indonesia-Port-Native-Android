package mu.alma.gtasa.port;

import android.content.Context;
import android.hardware.input.InputManager;
import android.os.Handler;
import android.os.Looper;
import android.view.InputDevice;
import android.view.InputEvent;
import android.view.KeyEvent;
import android.view.MotionEvent;

/**
 * Watches for a physical gamepad (USB, Bluetooth, a phone-clip controller): while one is connected and the launcher's
 * "Auto-hide with gamepad" is on, the touch controls step aside (TouchControlsView.setGamepadConnected). A tap on the
 * screen brings them back until the pad is used again (onGamepadInput); unplugging the last pad brings them back at
 * once. SDL's own "Phone Controls" pad is virtual and is not an Android InputDevice, so it never counts.
 */
final class GamepadMonitor implements InputManager.InputDeviceListener {

    private final InputManager inputManager;
    private final TouchControlsView controls;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private boolean registered;

    GamepadMonitor(Context context, TouchControlsView controls) {
        this.inputManager = (InputManager) context.getSystemService(Context.INPUT_SERVICE);
        this.controls = controls;
    }

    /** onResume: listen, and look at what is plugged in now. */
    void start() {
        if (inputManager == null || registered)
            return;
        inputManager.registerInputDeviceListener(this, handler);
        registered = true;
        refresh();
    }

    /** onPause. */
    void stop() {
        if (inputManager == null || !registered)
            return;
        inputManager.unregisterInputDeviceListener(this);
        registered = false;
    }

    /**
     * Phone parts that register as joysticks: the fingerprint reader (Goodix's "uinput-goodix", 0666:0888, which SDL
     * even maps as a game controller), FPC readers, touch panels, sensor hubs and the power / volume keys.
     */
    static final String[] NOT_A_PAD = {"goodix", "fingerprint", "fpc", "uinput", "touchscreen", "touch_dev",
            "sensor", "gpio-keys", "gpio_keys", "pwrkey", "pon", "qpnp", "virtual"};

    /** True if a device of this name is one of the phone's own parts (NOT_A_PAD), never a controller. */
    static boolean blacklistedName(String name) {
        if (name == null)
            return false;
        String n = name.toLowerCase(java.util.Locale.ROOT);
        for (String part : NOT_A_PAD) {
            if (part.equals("pon")) {
                // a short word: only as a whole token ("qpnp_pon"), not inside a brand name
                for (String token : n.split("[^a-z0-9]+")) {
                    if (token.equals(part))
                        return true;
                }
            } else if (n.contains(part)) {
                return true;
            }
        }
        return false;
    }

    /**
     * The decision, from what InputDevice reports: a gamepad or joystick source, not virtual, not a blacklisted
     * part, with a pad's face button (BUTTON_A) and a stick (X and Y motion ranges); not a keyboard with arrow keys.
     */
    static boolean looksLikePad(String name, int sources, boolean virtual, int keyboardType, boolean hasButtonA,
                                boolean hasStick) {
        if (virtual || blacklistedName(name))
            return false;
        boolean gamepad = (sources & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD;
        boolean joystick = (sources & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK;
        if (!gamepad && !joystick)
            return false;
        if (keyboardType == InputDevice.KEYBOARD_TYPE_ALPHABETIC && !joystick)
            return false;
        return hasButtonA && hasStick;
    }

    /** True for a real gamepad or joystick (looksLikePad). */
    static boolean isGamepad(InputDevice device) {
        if (device == null)
            return false;
        boolean buttonA = false;
        try {
            boolean[] keys = device.hasKeys(KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_BUTTON_B,
                    KeyEvent.KEYCODE_BUTTON_X, KeyEvent.KEYCODE_BUTTON_Y, KeyEvent.KEYCODE_BUTTON_1);
            if (keys != null) for (boolean key : keys) buttonA |= key;
        } catch (RuntimeException e) {
            buttonA = false;
        }
        boolean stick = device.getMotionRange(MotionEvent.AXIS_X) != null
                && device.getMotionRange(MotionEvent.AXIS_Y) != null;
        return looksLikePad(device.getName(), device.getSources(), device.isVirtual(), device.getKeyboardType(),
                buttonA, stick);
    }

    /** True if any connected device is a gamepad. */
    boolean anyGamepad() {
        if (inputManager == null)
            return false;
        for (int id : inputManager.getInputDeviceIds()) {
            if (isGamepad(inputManager.getInputDevice(id)))
                return true;
        }
        return false;
    }

    void refresh() {
        controls.setGamepadConnected(anyGamepad());
    }

    /** True if this key or motion came from a gamepad: GameActivity passes those on, so the controls hide again. */
    static boolean fromGamepad(InputEvent event) {
        int source = event.getSource();
        boolean pad = (source & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
                || (source & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK;
        if (!pad)
            return false;
        if (event instanceof KeyEvent && ((KeyEvent) event).getAction() != KeyEvent.ACTION_DOWN)
            return false;
        if (event instanceof MotionEvent) {
            MotionEvent motion = (MotionEvent) event;
            if (motion.getActionMasked() != MotionEvent.ACTION_MOVE)
                return false;
            // a stick resting a little off centre is not the player picking the pad up
            float most = 0f;
            for (int axis : new int[]{MotionEvent.AXIS_X, MotionEvent.AXIS_Y, MotionEvent.AXIS_Z, MotionEvent.AXIS_RZ,
                    MotionEvent.AXIS_RX, MotionEvent.AXIS_RY, MotionEvent.AXIS_HAT_X, MotionEvent.AXIS_HAT_Y, MotionEvent.AXIS_LTRIGGER,
                    MotionEvent.AXIS_RTRIGGER})
                most = Math.max(most, Math.abs(motion.getAxisValue(axis)));
            if (most < 0.35f)
                return false;
        }
        return isGamepad(event.getDevice());
    }

    @Override
    public void onInputDeviceAdded(int deviceId) {
        refresh();
    }

    @Override
    public void onInputDeviceRemoved(int deviceId) {
        refresh();
    }

    @Override
    public void onInputDeviceChanged(int deviceId) {
        refresh();
    }
}
