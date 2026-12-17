package mu.alma.gtasa.port;

import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.Process;
import android.util.Log;
import android.app.Dialog;
import android.text.InputType;
import android.view.Gravity;
import android.view.InputDevice;
import android.view.MotionEvent;
import android.os.Build;
import org.libsdl.app.SDLSurface;
import android.view.KeyEvent;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.RelativeLayout;
import android.widget.TextView;
import android.widget.Toast;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileInputStream;
import java.util.ArrayList;
import java.util.List;
import java.util.Set;
import android.os.SystemClock;

/**
 * SDL's activity with the on-screen gamepad on top. The launcher (GateActivity)
 * writes the player's settings to SharedPreferences and to launcher.conf, which
 * the native entry point reads before starting the game.
 */
public class GameActivity extends SDLActivity {

    private TouchControlsView controls;
    // a physical gamepad hides the touch controls (the launcher's Auto-hide with gamepad)
    private GamepadMonitor gamepads;
    private TextView fpsView;
    private TextView coopHud;
    private Dialog coopChatDialog;
    private Dialog missionDialog;
    private boolean missionDialogAnswered;
    private Dialog keyboardDialog;
    private boolean keyboardEnter = true;
    // v1.0.0: the cheat entry and the in-game settings, and Back kept from the game a moment after a dialog closes
    // (the Back that closed it, or the keyboard's, must not reach the game as Escape: that opened the pause menu)
    private Dialog cheatDialog;
    InGameSettingsDialog settingsDialog;
    private long suppressBackUntil;
    static final long BACK_SUPPRESS_MS = 350;
    static final long TYPING_RELEASE_MS = 250;
    static final String TAG = "GtaIndPort";
    // v1.0.0: the display cutout's safe insets last sent (fractions: left, right, top, bottom)
    // v1.0.1: the overlay's safe insets and native's apart (SafeInsetSender), and what the display's turns re-check
    private final SafeInsetSender safeInsets = new SafeInsetSender();
    private final SafeInsetSender.Native nativeInsets = new SafeInsetSender.Native() {
        @Override
        public void send(float left, float right, float top, float bottom) {
            nativeSetSafeInsets(left, right, top, bottom);
        }
    };
    private final Handler insetHandler = new Handler(Looper.getMainLooper());
    private final Runnable insetRecheck = new Runnable() {
        @Override
        public void run() {
            refreshSafeInsets("re-check after a turn");
        }
    };
    private android.hardware.display.DisplayManager displayManager;
    private android.hardware.display.DisplayManager.DisplayListener displayListener;
    private int lastRotation = -1;
    private String lastInsetLog;
    // v1.0.2 (v49): the rotation the applied insets were read in, a lowered value waiting for its re-read (a transient
    // 0 must not replace a valid inset), and the one-line diagnostic for port.log (sent only when it changed)
    private int appliedInsetRotation = -2;
    private boolean insetDropPending;
    private final SafeInsetSender.Lines insetDiag = new SafeInsetSender.Lines();
    private final SafeInsetSender.Lines.Sink portLogSink = new SafeInsetSender.Lines.Sink() {
        @Override
        public boolean log(String line) {
            return nativeLogLine(line);
        }
    };
    private final Runnable insetDropRecheck = new Runnable() {
        @Override
        public void run() {
            insetDropPending = false;
            android.view.View decor = getWindow().getDecorView();
            if (decor.getWidth() > 0 && decor.getHeight() > 0)
                updateSafeInsets(decor, decor.getRootWindowInsets(), true);
        }
    };

    /** Phase 7E: the launcher's HUD Android (the game's radar top left), which the controls and the badge make room for. */
    private boolean hudAndroid() {
        return LauncherSettings.HUD_ANDROID.equals(getSharedPreferences(LauncherSettings.PREFS, MODE_PRIVATE)
                .getString(LauncherSettings.KEY_HUD_STYLE, LauncherSettings.HUD_PC));
    }

    private final Handler fpsHandler = new Handler(Looper.getMainLooper());
    private final Runnable fpsTick = new Runnable() {
        @Override
        public void run() {
            if (fpsView != null) {
                int fps = nativeFrameRate();
                if (fps > 0) {
                    String text = fps + " FPS";
                    if (!text.contentEquals(fpsView.getText()))
                        fpsView.setText(text);
                }
            }
            fpsHandler.postDelayed(this, 1000);
        }
    };

    // while a mission pack runs, the DYOM pill says so
    private final Handler packHandler = new Handler(Looper.getMainLooper());
    // PENGATURAN MOD asked for a restart (message 0x8003), and whether the launcher was opened for it
    private boolean relaunchRequested, relaunchOpened;
    private final Runnable packPoll = new Runnable() {
        @Override
        public void run() {
            if (controls != null)
                controls.setMissionPack(nativeMissionPackId());
            // v1.0.2 (v49): an inset diagnostic read before port.log was open goes in now
            insetDiag.flush(portLogSink);
            packHandler.postDelayed(this, 1500);
        }
    };

    private final Handler coopHandler = new Handler(Looper.getMainLooper());
    private final Runnable coopPoll = new Runnable() {
        @Override
        public void run() {
            if (coopHud != null) {
                String text = nativeCoopHud();
                if (text == null)
                    text = "";
                if (!text.contentEquals(coopHud.getText()))
                    coopHud.setText(text);
                coopHud.setVisibility(text.length() == 0 ? android.view.View.GONE
                        : android.view.View.VISIBLE);
            }
            coopHandler.postDelayed(this, 400);
        }
    };

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        applyEdgeToEdge();

        SharedPreferences prefs = getSharedPreferences(LauncherSettings.PREFS, MODE_PRIVATE);
        // v1.0.3: an update that wiped the prefs gets the HUD back from <gameDir>/user/hud_layout.ini first
        HudBackup.sync(this);
        HudLayoutManager.setRadarScale(RadarScale.factor(
                prefs.getInt(RadarScale.KEY, RadarScale.DEFAULT_PERCENT)));
        // the overlay is always there for the game's menus (a finger is their mouse); the launcher's on-screen
        // controls switch only takes the pad and the toolbar out of play
        boolean pad = prefs.getBoolean(LauncherSettings.KEY_CONTROLS, true);
        if (mLayout != null) {
            controls = new TouchControlsView(this,
                    prefs.getInt(LauncherSettings.KEY_CONTROL_SCALE, 100) / 100f,
                    prefs.getInt(LauncherSettings.KEY_CONTROL_OPACITY, 55) / 100f,
                    prefs.getInt(LauncherSettings.KEY_LOOK_SENSITIVITY, 100) / 100f,
                    prefs.getBoolean(LauncherSettings.KEY_LOOK_INVERT_X, false),
                    prefs.getBoolean(LauncherSettings.KEY_LOOK_INVERT_Y, false));
            mLayout.addView(controls,
                    new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                            ViewGroup.LayoutParams.MATCH_PARENT));
            controls.setSurface(mSurface);
            nativePhysicalLook(prefs.getInt(LauncherSettings.KEY_LOOK_SENSITIVITY, 100),
                    (prefs.getBoolean(LauncherSettings.KEY_LOOK_INVERT_X, false) ? 1 : 0)
                    | (prefs.getBoolean(LauncherSettings.KEY_LOOK_INVERT_Y, false) ? 2 : 0));
            controls.setHudAndroid(hudAndroid());
            controls.setKeyboardButton(prefs.getBoolean(LauncherSettings.KEY_KEYBOARD_BUTTON, true));
            controls.setPadEnabled(pad);
            controls.setGamepadAutoHide(prefs.getBoolean(LauncherSettings.KEY_GAMEPAD_AUTOHIDE, true));
            gamepads = new GamepadMonitor(this, controls);
            if (pad && prefs.getBoolean(LauncherSettings.KEY_MOD_TOOLBAR, true)) {
                File gameDir = new File(prefs.getString(LauncherSettings.KEY_DIR, LauncherSettings.DEFAULT_DIR));
                controls.setToolbar(toolbarHost(gameDir));
                prescanCleo(gameDir);
            }
            installSafeInsets();
        }

        // the frame rate, in the corner the game keeps free (the money is top right,
        // the radar bottom left)
        // v1.0.0: made either way and hidden while the switch is off, so the in-game settings can show it live
        if (mLayout != null) {
            float density = getResources().getDisplayMetrics().density;
            fpsView = new TextView(this);
            if (!prefs.getBoolean(LauncherSettings.KEY_FPS, true))
                fpsView.setVisibility(android.view.View.GONE);
            fpsView.setText("-- FPS");
            fpsView.setTextColor(0xFFF3D27A);
            fpsView.setTextSize(12);
            fpsView.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
            fpsView.setShadowLayer(2f, 0f, 0f, Color.BLACK);
            fpsView.setPadding((int) (7 * density), (int) (2 * density),
                    (int) (7 * density), (int) (2 * density));
            GradientDrawable fpsBackground = new GradientDrawable();
            fpsBackground.setColor(0x99101418);
            fpsBackground.setCornerRadius(5 * density);
            fpsBackground.setStroke((int) Math.max(1, density), 0x66F3D27A);
            fpsView.setBackground(fpsBackground);
            RelativeLayout.LayoutParams params = new RelativeLayout.LayoutParams(
                    ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            params.addRule(RelativeLayout.ALIGN_PARENT_TOP);
            params.addRule(RelativeLayout.ALIGN_PARENT_LEFT);
            params.leftMargin = (int) (8 * density);
            params.topMargin = (int) (6 * density);
            fpsView.setGravity(Gravity.START);
            mLayout.addView(fpsView, params);
            // Phase 7E: with HUD Android the radar has the top left corner: the badge sits right of it, where
            // HudLayoutManager keeps its zone free. v1.0.0 (v43): the HUD style changes live, so the listener is
            // always there and asks the current style (placeFpsBadge)
            fpsBadgeAndroid = hudAndroid();
            mLayout.addOnLayoutChangeListener((lv, lLeft, lTop, lRight, lBottom, oLeft, oTop, oRight, oBottom) ->
                    placeFpsBadge(lRight - lLeft, lBottom - lTop));
        }

        // The private co-op's status and chat. The launcher's coop mode decides
        // whether it is there at all; the game itself reports through
        // PortCoopHud (platform/coop.cpp), polled while it runs.
        if (mLayout != null && !"off".equals(prefs.getString(LauncherSettings.KEY_COOP_MODE,
                LauncherSettings.DEFAULT_COOP_MODE)))
            buildCoopOverlay();
    }

    /** What the DYOM and CLEO buttons do. */
    private ModToolbar.Host toolbarHost(final File gameDir) {
        return new ModToolbar.Host() {
            @Override
            public void key(int vk, boolean down) {
                nativeSetVirtualKey(vk, down);
            }

            @Override
            public void pulse(int[] vks, int frames) {
                nativePulseKeyCombo(vks, frames);
            }

            @Override
            public void pad(int button, boolean down) {
                // v1.0.3 (v52): route ModToolbar Y/N pad presses through EngineKeyHold (155 ms floor) so DYOM's
                // WAIT 100 animation browser (ANIMSEL) and multi-WAIT scripts never miss quick taps.
                long now = SystemClock.uptimeMillis();
                if (down)
                    engineKeys.pressPad(button, now);
                else
                    engineKeys.releasePad(button, now);
            }

            @Override
            public void cheat(String word) {
                controls.cheat(word);
            }

            @Override
            public void cheatChar(char c) {
                // v1.0.1: the game thread types it into PC's cheat string (cleo_input.cpp)
                try {
                    nativeQueueCheatChar(c);
                } catch (UnsatisfiedLinkError e) {
                    Log.w(TAG, "cheat char: the game library is not loaded");
                }
            }

            @Override
            public void showKeyboard() {
                showDyomKeyboard();
            }

            @Override
            public void openCleoMenu() {
                controls.openCleoMenu();
            }

            @Override
            public ModControls.Config shortcuts(Set<String> offPacks) {
                ModControls.Config config = GameFolder.controls(gameDir);
                for (ModControls.Group group : config.groups) {
                    if (group.pack != null && !GameFolder.isModEnabled(gameDir, group.pack))
                        offPacks.add(group.pack);
                }
                return config;
            }

            @Override
            public GtaMenu.CleoExtras cleoExtras(ModControls.Config config, Set<String> offPacks) {
                return cleoExtrasFor(gameDir, config);
            }

            @Override
            public void keyboardChanged(String mode, String place) {
                SharedPreferences.Editor edit = getSharedPreferences(LauncherSettings.PREFS, MODE_PRIVATE).edit();
                if (mode != null)
                    edit.putString(LauncherSettings.KEY_KB_MODE, mode);
                if (place != null)
                    edit.putString(LauncherSettings.KEY_PLACE_KEYBOARD, place);
                edit.apply();
                HudBackup.saveSoon(GameActivity.this);
            }

            @Override
            public void engineKey(int vk, boolean down) {
                // v1.0.3 (v51): minimum hold floor + 00E1 scriptPad mirror for SPACE / ENTER / F (EngineKeyHold)
                if (engineKeyCode(vk) == KeyEvent.KEYCODE_UNKNOWN)
                    return;
                long now = SystemClock.uptimeMillis();
                if (down)
                    engineKeys.press(vk, now);
                else
                    engineKeys.release(vk, now);
            }

            @Override
            public void engineKeysClear() {
                engineKeys.releaseAllImmediate();
            }

            @Override
            public void reassertEnginePads() {
                engineKeys.reassertPads();
            }

            @Override
            public void typeKeys(int[] vks) {
                try {
                    nativeTypeVirtualKeys(vks);
                } catch (UnsatisfiedLinkError e) {
                    Log.w(TAG, "type keys: the game library is not loaded");
                }
            }

            @Override
            public void addShortcut() {
                showAddShortcut();
            }
        };
    }

    /** v1.0.3 (v51): minimum hold floor for ModToolbar ENGINE_KEYS on the UI thread. */
    private final EngineKeyHold engineKeys = new EngineKeyHold(new EngineKeyHold.Sink() {
        @Override
        public void nativeKey(int vk, boolean down) {
            int code = engineKeyCode(vk);
            if (code == KeyEvent.KEYCODE_UNKNOWN)
                return;
            if (down)
                SDLActivity.onNativeKeyDown(code);
            else
                SDLActivity.onNativeKeyUp(code);
        }

        @Override
        public void scriptPad(int padButton, boolean down) {
            if (controls != null)
                controls.scriptPad(padButton, down);
        }

        @Override
        public void postDelayed(Runnable action, long delayMs) {
            if (controls != null)
                controls.postDelayed(action, delayMs);
            else
                action.run();
        }
    });

    /** v1.0.3: ModToolbar.ENGINE_KEYS as Android's keys (SDL's scancodes for the PC game's keyboard). */
    static int engineKeyCode(int vk) {
        switch (vk) {
            case ModControls.VK_RETURN: return KeyEvent.KEYCODE_ENTER;
            case 'F': return KeyEvent.KEYCODE_F;
            case ModControls.VK_SPACE: return KeyEvent.KEYCODE_SPACE;
            case ModControls.VK_SHIFT: return KeyEvent.KEYCODE_SHIFT_LEFT;
            case ModControls.VK_TAB: return KeyEvent.KEYCODE_TAB;
            default: return KeyEvent.KEYCODE_UNKNOWN;
        }
    }

    private Dialog shortcutDialog;

    /**
     * v1.0.3: + PIN: Tambah Shortcut Melayang. A label (up to 10 letters, made from the keys when empty), the kind
     * (Kode / Urutan: STM or S+T+M typed one by one; Combo Bersamaan: Z+1, SHIFT+CTRL+F at once; Tombol Tunggal: one
     * key, held while the finger stays) and the keys. The shortcut floats on the game, the panel shut or open.
     */
    private void showAddShortcut() {
        if (shortcutDialog != null || keyboardDialog != null || isFinishing() || isDestroyed() || controls == null)
            return;
        if (controls.floatingFull()) {
            controls.showToast("Maksimal " + FloatingShortcut.MAX_SHORTCUTS + " shortcut melayang");
            return;
        }
        releaseMouse();
        controls.releaseAll();
        GtaDialog box = new GtaDialog(this, "Tambah Shortcut Melayang");
        box.message("Tombol melayang di layar game. Geser untuk memindah, seret ke \uD83D\uDDD1 Buang untuk menghapus.");
        final int[] type = {FloatingShortcut.SEQUENCE};
        final String[] hints = {"Contoh: STM atau S+T+M", "Contoh: Z+1 atau SHIFT+CTRL+F", "Contoh: X, F5, NUM+"};
        final String[] names = {"Kode / Urutan", "Combo Bersamaan", "Tombol Tunggal"};
        final Button[] chips = new Button[3];
        final EditText keys = box.input(hints[0], GtaDialog.CODE_INPUT);
        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);
        for (int i = 0; i < 3; i++) {
            final int kind = i;
            chips[i] = box.chip(names[i]);
            chips[i].setOnClickListener(v -> {
                type[0] = kind;
                keys.setHint(hints[kind]);
                for (int j = 0; j < 3; j++)
                    chips[j].setAlpha(j == kind ? 1f : 0.45f);
            });
            chips[i].setAlpha(i == 0 ? 1f : 0.45f);
            LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            params.rightMargin = box.dp(6);
            row.addView(chips[i], params);
        }
        HorizontalScrollView chipRow = new HorizontalScrollView(this);
        chipRow.addView(row);
        box.view(chipRow);
        final EditText label = box.input("Label (opsional, maks. 10 huruf)",
                InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        label.setFilters(new android.text.InputFilter[]{
                new android.text.InputFilter.LengthFilter(FloatingShortcut.MAX_LABEL)});
        nativeCoopTyping(true);
        box.button("Batal", false, null);
        box.button("Tambah", true, () -> {
            FloatingShortcut.Result result = FloatingShortcut.parse(type[0], keys.getText().toString(),
                    label.getText().toString(), 0.6f, 0.4f);
            if (result.shortcut == null) {
                controls.showToast(result.error);
                return;
            }
            if (controls.addFloatingShortcut(result.shortcut))
                controls.showToast("Shortcut \"" + result.shortcut.label + "\" ditambahkan");
            else
                controls.showToast("Maksimal " + FloatingShortcut.MAX_SHORTCUTS + " shortcut melayang");
        });
        box.onDismiss(() -> {
            shortcutDialog = null;
            suppressBack();
            nativeCoopTyping(false);
        });
        shortcutDialog = box.show(true);
        keys.requestFocus();
    }

    // v1.0.0: the CLEO menu's scan of the game's scripts (CleoAutoScanner): made once a session, off the UI thread
    private volatile Object[] cleoScan;  // {present (Set<String>), auto (List<Script>), madara pack on (Boolean)}

    /** The packs of the modloader folder that are off (modloader.ini). */
    private static List<String> offPacksOf(File gameDir) {
        List<String> off = new ArrayList<String>();
        for (String pack : GameFolder.packNames(gameDir)) {
            if (!GameFolder.isModEnabled(gameDir, pack))
                off.add(pack);
        }
        return off;
    }

    private Object[] scanCleo(File gameDir, ModControls.Config config) {
        long start = SystemClock.uptimeMillis();
        List<String> off = offPacksOf(gameDir);
        Set<String> present = CleoAutoScanner.present(gameDir, off);
        List<CleoAutoScanner.Script> auto = CleoAutoScanner.scanFolder(gameDir, off, config);
        boolean madara = present != null && present.contains("salto.cs");
        Log.i(TAG, "CLEO scan: " + (present == null ? "no folder" : present.size() + " scripts") + ", AUTO "
                + auto.size() + " scripts, salto.cs " + (madara ? "loaded" : "absent") + ", "
                + (SystemClock.uptimeMillis() - start) + " ms");
        return new Object[]{present, auto, madara};
    }

    /** Starts the scan when the game starts, so the first CLEO menu does not wait for it. */
    private void prescanCleo(final File gameDir) {
        Thread thread = new Thread(() -> {
            try {
                cleoScan = scanCleo(gameDir, GameFolder.controls(gameDir));
            } catch (RuntimeException e) {
                Log.w(TAG, "CLEO scan failed: " + e.getClass().getSimpleName());
            }
        }, "cleo-scan");
        thread.setDaemon(true);
        thread.setPriority(Thread.MIN_PRIORITY);
        thread.start();
    }

    @SuppressWarnings("unchecked")
    private GtaMenu.CleoExtras cleoExtrasFor(File gameDir, ModControls.Config config) {
        Object[] scan = cleoScan;
        if (scan == null) {
            scan = scanCleo(gameDir, config);
            cleoScan = scan;
        }
        GtaMenu.CleoExtras extras = new GtaMenu.CleoExtras();
        extras.present = (Set<String>) scan[0];
        extras.auto = (List<CleoAutoScanner.Script>) scan[1];
        extras.madaraShown = (Boolean) scan[2];
        extras.madaraOn = extras.madaraShown && nativeMadaraJumpSafe();
        return extras;
    }

    private static boolean nativeMadaraJumpSafe() {
        try {
            return nativeGetMadaraJump();
        } catch (UnsatisfiedLinkError e) {
            return false;
        }
    }

    /**
     * Android's keyboard for DYOM's text prompts. The text is typed into the game key by key
     * after the dialog has closed, so that no focus change can drop part of it.
     */
    private void showDyomKeyboard() {
        if (keyboardDialog != null || isFinishing() || isDestroyed())
            return;
        releaseMouse();
        controls.releaseAll();

        GtaDialog box = new GtaDialog(this, "Teks DYOM");
        final EditText input = box.input("Text for DYOM",
                InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);

        input.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(1023)});
        LinearLayout chips = new LinearLayout(this);
        chips.setOrientation(LinearLayout.HORIZONTAL);
        for (final String code : new String[]{"~r~", "~g~", "~b~", "~y~", "~p~", "~w~", "~h~", "~n~"}) {
            Button chip = box.chip(code);
            chip.setOnClickListener(v -> {
                int start = Math.max(0, input.getSelectionStart());
                int end = Math.max(start, input.getSelectionEnd());
                input.getText().replace(start, end, code);
            });
            LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(box.dp(52),
                    ViewGroup.LayoutParams.WRAP_CONTENT);
            params.rightMargin = box.dp(4);
            chips.addView(chip, params);
        }
        HorizontalScrollView chipRow = new HorizontalScrollView(this);
        chipRow.addView(chips);
        box.view(chipRow);

        final CheckBox enter = box.checkBox("Tekan ENTER setelah teks", keyboardEnter);

        final String[] typed = new String[1];

        // the game keeps running behind the dialog (as for the co-op chat)
        nativeCoopTyping(true);
        // v1.0.3 (v53): Ketik's work, for its button and for the keyboard's Done / Enter
        final Runnable ketik = () -> {
            if (typed[0] != null)
                return;  // once: Done, then the dialog's own button
            keyboardEnter = enter.isChecked();
            StringBuilder dropped = new StringBuilder();
            typed[0] = ModControls.dyomText(input.getText().toString(), dropped);
            if (keyboardEnter)
                typed[0] += "\n";
            if (dropped.length() > 0 && controls != null)
                controls.showToast("DYOM tidak bisa menulis: " + dropped);
        };
        box.button("Batal", false, null);
        box.button("Ketik", true, ketik);
        // v1.0.3 (v53): Done / Enter on Android's keyboard is Ketik (it did nothing: the text never reached DYOM)
        input.setOnEditorActionListener((v, actionId, event) -> {
            ketik.run();
            if (keyboardDialog != null)
                keyboardDialog.dismiss();
            return true;
        });
        box.onDismiss(() -> {
            keyboardDialog = null;
            suppressBack();
            // v1.0.3 (v53): as showCheatEntry: the button's action runs after dismiss(), so the text is read on the
            // loop's next turn, and the game takes it while it still counts the dialog as typing
            packHandler.post(() -> {
                if (typed[0] != null && !typed[0].isEmpty())
                    nativeTypeVirtualText(typed[0]);
                nativeCoopTyping(false);
            });
        });
        keyboardDialog = box.show(true);
        input.requestFocus();
    }

    private void buildCoopOverlay() {
        float density = getResources().getDisplayMetrics().density;

        coopHud = new TextView(this);
        coopHud.setText("");
        coopHud.setTextColor(0xFFF3D27A);
        coopHud.setTextSize(11);
        coopHud.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        coopHud.setShadowLayer(2f, 0f, 0f, Color.BLACK);
        coopHud.setPadding((int) (7 * density), (int) (3 * density),
                (int) (7 * density), (int) (3 * density));
        coopHud.setMaxWidth((int) (getResources().getDisplayMetrics().widthPixels * 0.52f));
        GradientDrawable hudBackground = new GradientDrawable();
        hudBackground.setColor(0x99101418);
        hudBackground.setCornerRadius(5 * density);
        hudBackground.setStroke((int) Math.max(1, density), 0x66F3D27A);
        coopHud.setBackground(hudBackground);
        RelativeLayout.LayoutParams hudParams = new RelativeLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        hudParams.addRule(RelativeLayout.ALIGN_PARENT_TOP);
        hudParams.addRule(RelativeLayout.ALIGN_PARENT_LEFT);
        hudParams.leftMargin = (int) (8 * density);
        hudParams.topMargin = (int) (40 * density);
        coopHud.setVisibility(android.view.View.GONE);
        mLayout.addView(coopHud, hudParams);

        Button chat = new Button(this);
        chat.setText("CHAT");
        chat.setTextSize(11);
        chat.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        chat.setTextColor(0xFFF3D27A);
        chat.setPadding((int) (10 * density), 0, (int) (10 * density), 0);
        chat.setMinWidth(0);
        chat.setMinimumWidth(0);
        GradientDrawable chatBackground = new GradientDrawable();
        chatBackground.setColor(0x99101418);
        chatBackground.setCornerRadius(5 * density);
        chatBackground.setStroke((int) Math.max(1, density), 0x66F3D27A);
        chat.setBackground(chatBackground);
        chat.setOnClickListener(v -> showCoopChat());
        RelativeLayout.LayoutParams chatParams = new RelativeLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, (int) (30 * density));
        chatParams.addRule(RelativeLayout.ALIGN_PARENT_TOP);
        chatParams.addRule(RelativeLayout.CENTER_HORIZONTAL);
        chatParams.topMargin = (int) (4 * density);
        mLayout.addView(chat, chatParams);
    }

    // ---- v1.0.0: the cheat entry, Back after a dialog, the in-game settings ---------------------------------------

    /**
     * The CHEAT menu's "Ketik Kode": the game is told a dialog is typing while it is up (as the co-op chat does), so
     * the focus it takes is no pause, and the code goes in once it has closed. The typing flag is let go a moment
     * later and Back is kept from the game, so neither the keyboard's Back nor the dialog's own reaches the game as
     * Escape (which opened the pause menu, tester report).
     */
    void showCheatEntry() {
        if (cheatDialog != null || isFinishing() || isDestroyed())
            return;
        releaseMouse();
        if (controls != null)
            controls.releaseAll();
        GtaDialog box = new GtaDialog(this, "Ketik Kode Cheat");
        box.message("Kode cheat PC San Andreas, misalnya INEEDSOMEHELP. Game mengetiknya untuk kamu "
                + "dan menampilkan pesan cheat seperti biasa.");
        final EditText input = box.input("INEEDSOMEHELP", GtaDialog.CODE_INPUT);
        final String[] code = new String[1];
        nativeCoopTyping(true);
        box.button("Batal", false, null);
        box.button("Masukkan", true, () -> code[0] = input.getText().toString());
        input.setOnEditorActionListener((v, actionId, event) -> {
            code[0] = input.getText().toString();
            if (cheatDialog != null)
                cheatDialog.dismiss();
            return true;
        });
        box.onDismiss(() -> {
            cheatDialog = null;
            suppressBack();
            // the button's action runs after dismiss(): the code is read on the next turn of the loop
            packHandler.post(() -> {
                if (code[0] != null && !code[0].trim().isEmpty())
                    TouchControlsView.typeCheat(code[0].trim());
                packHandler.postDelayed(() -> nativeCoopTyping(false), TYPING_RELEASE_MS);
            });
        });
        cheatDialog = box.show(true);
        input.requestFocus();
    }

    /** Back and Escape stay out of the game for BACK_SUPPRESS_MS from now (a dialog just closed). */
    void suppressBack() {
        suppressBackUntil = SystemClock.uptimeMillis() + BACK_SUPPRESS_MS;
    }

    private boolean backSuppressed() {
        return SystemClock.uptimeMillis() < suppressBackUntil;
    }

    /** v1.0.0: PENGATURAN LAUNCHER in the game (the pause menu's entry, the CLEO menu's gear). */
    void showInGameSettings() {
        if (settingsDialog != null || isFinishing() || isDestroyed())
            return;
        releaseMouse();
        if (controls != null)
            controls.releaseAll();
        nativeCoopTyping(true);
        settingsDialog = new InGameSettingsDialog(this);
        settingsDialog.show(() -> {
            settingsDialog = null;
            suppressBack();
            packHandler.postDelayed(() -> nativeCoopTyping(false), TYPING_RELEASE_MS);
            // v1.0.2 (v49): the dialog's window may have brought the bars back: edge to edge again (when Fullscreen
            // is on) and the insets read again; a lower value is re-read before it replaces the valid one
            applyEdgeToEdge();
            if (displayListener != null)
                refreshSafeInsets("settings closed");
        });
    }

    TouchControlsView controls() {
        return controls;
    }

    // v1.0.0 (v43): the HUD style the FPS badge is placed for (Gaya HUD, live)
    private boolean fpsBadgeAndroid;

    /**
     * The FPS badge's corner on a w x h layout: PC HUD 8 x 6 dp from the top left (the game keeps it free), HUD Android
     * right of the 1.35x radar (Phase 7G: its width as a share of the screen follows the aspect).
     */
    private void placeFpsBadge(int w, int h) {
        if (fpsView == null || w <= 0 || h <= 0)
            return;
        int badgeLeft, badgeTop;
        if (fpsBadgeAndroid) {
            final float[] at = HudLayoutManager.fpsBadgeAt(true, w, h);
            badgeLeft = (int) (at[0] * w);
            badgeTop = (int) (at[1] * h);
        } else {
            float density = getResources().getDisplayMetrics().density;
            badgeLeft = (int) (8 * density);
            badgeTop = (int) (6 * density);
        }
        RelativeLayout.LayoutParams badge = (RelativeLayout.LayoutParams) fpsView.getLayoutParams();
        if (badge != null && (badge.leftMargin != badgeLeft || badge.topMargin != badgeTop)) {
            badge.leftMargin = badgeLeft;
            badge.topMargin = badgeTop;
            fpsView.post(() -> fpsView.setLayoutParams(badge));
        }
    }

    /** v1.0.0: the in-game settings' live part, from the prefs it just wrote. */
    void applyLiveSettings() {
        SharedPreferences prefs = getSharedPreferences(LauncherSettings.PREFS, MODE_PRIVATE);
        // v1.0.0 (v43): Gaya HUD live: the game moves its radar (nativeSetHudStyle), the pad's layout and the radar's
        // safe zone are worked out again for it (TouchControlsView.applyLiveSettings), and the FPS badge moves
        boolean androidHud = LauncherSettings.HUD_ANDROID.equals(
                prefs.getString(LauncherSettings.KEY_HUD_STYLE, LauncherSettings.HUD_PC));
        try {
            nativeSetHudStyle(androidHud);
        } catch (UnsatisfiedLinkError ignored) {
        }
        if (fpsBadgeAndroid != androidHud) {
            fpsBadgeAndroid = androidHud;
            if (mLayout != null)
                placeFpsBadge(mLayout.getWidth(), mLayout.getHeight());
        }
        // v1.0.3: Ukuran Peta live: the game's radar, then the zones that keep the pad off it
        float radar = RadarScale.factor(prefs.getInt(RadarScale.KEY, RadarScale.DEFAULT_PERCENT));
        HudLayoutManager.setRadarScale(radar);
        try {
            nativeSetRadarScale(radar);
        } catch (UnsatisfiedLinkError ignored) {
        }
        if (mLayout != null)
            placeFpsBadge(mLayout.getWidth(), mLayout.getHeight());
        if (controls != null) {
            controls.applyLiveSettings(prefs.getInt(LauncherSettings.KEY_CONTROL_SCALE, 100) / 100f,
                    prefs.getInt(LauncherSettings.KEY_CONTROL_OPACITY, 55) / 100f,
                    prefs.getInt(LauncherSettings.KEY_LOOK_SENSITIVITY, 100) / 100f,
                    prefs.getBoolean(LauncherSettings.KEY_LOOK_INVERT_X, false),
                    prefs.getBoolean(LauncherSettings.KEY_LOOK_INVERT_Y, false),
                    !LauncherSettings.CLASSIC.equals(prefs.getString(LauncherSettings.STYLE, LauncherSettings.MOBILE)),
                    LauncherSettings.BUTTONS.equals(prefs.getString(LauncherSettings.STEER, LauncherSettings.ANALOG)),
                    androidHud);
            controls.setGamepadAutoHide(prefs.getBoolean(LauncherSettings.KEY_GAMEPAD_AUTOHIDE, true));
            controls.setKeyboardButton(prefs.getBoolean(LauncherSettings.KEY_KEYBOARD_BUTTON, true));
            controls.setKeyboardMode(prefs.getString(LauncherSettings.KEY_KB_MODE, ModToolbar.KB_COMPACT));
            nativePhysicalLook(prefs.getInt(LauncherSettings.KEY_LOOK_SENSITIVITY, 100),
                    (prefs.getBoolean(LauncherSettings.KEY_LOOK_INVERT_X, false) ? 1 : 0)
                    | (prefs.getBoolean(LauncherSettings.KEY_LOOK_INVERT_Y, false) ? 2 : 0));
        }
        if (fpsView != null)
            fpsView.setVisibility(prefs.getBoolean(LauncherSettings.KEY_FPS, true) ? android.view.View.VISIBLE
                    : android.view.View.GONE);
        applyEdgeToEdge();
    }

    /** v1.0.0: the in-game Fullscreen switch: edge to edge now, or the system bars and the cutout's bar back. */
    void applyFullscreen(boolean on) {
        if (on) {
            applyEdgeToEdge();
        } else {
            showSystemBars();
        }
        // v1.0.2 (v49): the surface and the bars change: the insets are read again once the layout settles
        if (displayListener != null) {
            refreshSafeInsets(on ? "fullscreen on" : "fullscreen off");
            insetHandler.removeCallbacks(insetRecheck);
            insetHandler.postDelayed(insetRecheck, 300);
        }
    }

    /** v1.0.0: Fullscreen off: the system bars and the cutout's bar back. v1.0.2: Android 11+ through the controller. */
    @SuppressWarnings("deprecation")
    private void showSystemBars() {
        android.view.Window window = getWindow();
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            WindowManager.LayoutParams attributes = window.getAttributes();
            attributes.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_DEFAULT;
            window.setAttributes(attributes);
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            window.setDecorFitsSystemWindows(true);
            android.view.WindowInsetsController insets = window.getDecorView().getWindowInsetsController();
            if (insets != null)
                insets.show(android.view.WindowInsets.Type.systemBars());
        } else {
            window.getDecorView().setSystemUiVisibility(android.view.View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
        }
    }

    /**
     * v1.0.2 (v49): SDL's window style (SDLActivity's COMMAND_CHANGE_WINDOW_STYLE and its re-hide) on Android 11+: the
     * launcher's Fullscreen decides, through applyEdgeToEdge or showSystemBars, so SDL's deprecated flags no longer
     * undo the insets controller. Android 10 and older keep SDL's own path.
     */
    @Override
    protected boolean applySystemUiStyle(boolean fullscreen) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R)
            return false;
        boolean launcherFullscreen = getSharedPreferences(LauncherSettings.PREFS, MODE_PRIVATE)
                .getBoolean(LauncherSettings.KEY_FULLSCREEN, true);
        mFullscreenModeActive = fullscreen && launcherFullscreen;
        if (launcherFullscreen)
            applyEdgeToEdge();
        else
            showSystemBars();
        if (displayListener != null)
            insetHandler.post(() -> refreshSafeInsets("window style"));
        return true;
    }

    /** v1.0.0: PENGATURAN MOD's restart (0x8003's path): the launcher starts the game again once this one ends. */
    void restartGame() {
        relaunchRequested = true;
        openLauncherForRelaunch();
        finish();
    }

    // ---- v1.0.0: the display cutout ---------------------------------------------------------------------------

    /**
     * The camera cutout's safe insets go to the overlay (the pad's slots and the panels keep clear) and to the game
     * (the HUD's right column and the radar move in), again at every change: a rotation to the other landscape moves
     * the notch from one side to the other. No cutout: all zero, nothing moves.
     */
    private void installSafeInsets() {
        final android.view.View decor = getWindow().getDecorView();
        decor.setOnApplyWindowInsetsListener((v, insets) -> {
            updateSafeInsets(v, insets);
            return v.onApplyWindowInsets(insets);
        });
        decor.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or, ob) -> {
            if (r - l != or - ol || b - t != ob - ot)
                v.requestApplyInsets();
        });
        decor.requestApplyInsets();
        // v1.0.1: a 180-degree turn (landscape <-> reverse landscape) keeps the size, so neither the layout listener
        // nor a configuration change sees it, and some ROMs dispatch no new insets for it: the notch moved sides
        // and the HUD's right column stayed under it. The display's rotation is watched instead, and the insets
        // are read again then and once more 150 ms later (ROMs that update WindowInsets late)
        displayManager = (android.hardware.display.DisplayManager) getSystemService(DISPLAY_SERVICE);
        if (displayManager != null) {
            displayListener = new android.hardware.display.DisplayManager.DisplayListener() {
                @Override
                public void onDisplayAdded(int displayId) {
                }

                @Override
                public void onDisplayRemoved(int displayId) {
                }

                @Override
                public void onDisplayChanged(int displayId) {
                    android.view.Display display = getWindow().getDecorView().getDisplay();
                    if (display == null || display.getDisplayId() != displayId)
                        return;
                    int rotation = display.getRotation();
                    if (rotation == lastRotation) {
                        safeInsets.retry(nativeInsets);
                        insetDiag.flush(portLogSink);
                        return;
                    }
                    Log.i(TAG, "display rotation " + lastRotation + " -> " + rotation);
                    lastRotation = rotation;
                    getWindow().getDecorView().requestApplyInsets();
                    refreshSafeInsets("rotation " + rotation);
                    insetHandler.removeCallbacks(insetRecheck);
                    insetHandler.postDelayed(insetRecheck, 150);
                }
            };
            displayManager.registerDisplayListener(displayListener, insetHandler);
        }
    }

    /** v1.0.1: the insets read again from the window as it is now (a rotation, focus, resume). */
    private void refreshSafeInsets(String why) {
        android.view.View decor = getWindow().getDecorView();
        if (decor.getWidth() <= 0 || decor.getHeight() <= 0)
            return;
        updateSafeInsets(decor, decor.getRootWindowInsets());
        if (!safeInsets.nativeSent())
            Log.w(TAG, "safe insets (" + why + "): the game library has not taken them yet");
        insetDiag.flush(portLogSink);
    }

    private void updateSafeInsets(android.view.View view, android.view.WindowInsets insets) {
        updateSafeInsets(view, insets, false);
    }

    /**
     * v1.0.1: the largest inset per side of the window's cutout insets, the same ignoring their visibility (11+) and
     * the display's own cutout with its bounding rects (10+), each in the rotation the display has now; then moved
     * into the game's surface (a side an OEM's black bar keeps the surface from reaching has none left) as fractions
     * of it. The overlay is given a changed value; native is sent whatever it lacks (SafeInsetSender).
     * v1.0.2 (v49): also the system bars visible now (11+: getInsets(systemBars()), 0 while immersive hides them; a
     * ROM that keeps the navigation bar on screen, TECNO HiOS's 58 px on the right, now moves the HUD clear of it;
     * before 11 the legacy system window insets when Fullscreen is off). A lower value in the same rotation is read
     * again 300 ms later before it replaces a valid one (confirmed). Every source goes to port.log in one line when
     * it changes (SafeInsetMath.diagnostic).
     */
    @SuppressWarnings("deprecation")
    private void updateSafeInsets(android.view.View view, android.view.WindowInsets insets, boolean confirmed) {
        int w = view.getWidth(), h = view.getHeight();
        if (w <= 0 || h <= 0)
            return;
        boolean fullscreen = getSharedPreferences(LauncherSettings.PREFS, MODE_PRIVATE)
                .getBoolean(LauncherSettings.KEY_FULLSCREEN, true);
        int[] dispatched = null, ignoring = null, display = null, bars30 = null, legacyBars = null, navIgnoring = null;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P && insets != null) {
            android.view.DisplayCutout cutout = insets.getDisplayCutout();
            if (cutout != null)
                dispatched = new int[]{cutout.getSafeInsetLeft(), cutout.getSafeInsetRight(),
                        cutout.getSafeInsetTop(), cutout.getSafeInsetBottom()};
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R && insets != null) {
            android.graphics.Insets cut =
                    insets.getInsetsIgnoringVisibility(android.view.WindowInsets.Type.displayCutout());
            ignoring = new int[]{cut.left, cut.right, cut.top, cut.bottom};
            android.graphics.Insets bars = insets.getInsets(android.view.WindowInsets.Type.systemBars());
            bars30 = new int[]{bars.left, bars.right, bars.top, bars.bottom};
            android.graphics.Insets nav =
                    insets.getInsetsIgnoringVisibility(android.view.WindowInsets.Type.navigationBars());
            navIgnoring = new int[]{nav.left, nav.right, nav.top, nav.bottom};
        } else if (insets != null) {
            legacyBars = new int[]{insets.getSystemWindowInsetLeft(), insets.getSystemWindowInsetRight(),
                    insets.getSystemWindowInsetTop(), insets.getSystemWindowInsetBottom()};
        }
        int[] visibleBars = SafeInsetMath.visibleBars(Build.VERSION.SDK_INT >= Build.VERSION_CODES.R, bars30,
                fullscreen, legacyBars);
        int[] at = new int[2];
        view.getLocationOnScreen(at);
        android.view.Display shown = view.getDisplay();
        int rotation = shown != null ? shown.getRotation() : -1;
        // the physical display and the window on it (11+: WindowMetrics, which also sees a window a ROM shrank or
        // moved; before: the real size and the view's place)
        int realW = 0, realH = 0, winX = at[0], winY = at[1], winW = w, winH = h;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            WindowManager wm = getWindowManager();
            if (wm != null) {
                android.graphics.Rect current = wm.getCurrentWindowMetrics().getBounds();
                android.graphics.Rect maximum = wm.getMaximumWindowMetrics().getBounds();
                winX = current.left;
                winY = current.top;
                winW = current.width();
                winH = current.height();
                realW = maximum.width();
                realH = maximum.height();
            }
        }
        if (realW <= 0 && shown != null) {
            android.graphics.Point real = new android.graphics.Point();
            shown.getRealSize(real);
            realW = real.x;
            realH = real.y;
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q && shown != null) {
            android.view.DisplayCutout cutout = shown.getCutout();
            if (cutout != null && realW > 0 && realH > 0) {
                java.util.List<android.graphics.Rect> bounds = cutout.getBoundingRects();
                int[][] rects = new int[bounds.size()][];
                for (int i = 0; i < rects.length; i++) {
                    android.graphics.Rect r = bounds.get(i);
                    rects[i] = new int[]{r.left, r.top, r.right, r.bottom};
                }
                int[] safe = {cutout.getSafeInsetLeft(), cutout.getSafeInsetRight(), cutout.getSafeInsetTop(),
                        cutout.getSafeInsetBottom()};
                display = SafeInsetMath.inView(SafeInsetMath.max(safe, SafeInsetMath.fromRects(rects, realW, realH)),
                        realW, realH, at[0], at[1], w, h);
            }
        }
        // the game's surface inside the window (the whole of it, unless an OEM bar shrank or moved it)
        int sx = 0, sy = 0, sw = w, sh = h;
        if (mSurface != null && mSurface.getWidth() > 0 && mSurface.getHeight() > 0) {
            int[] s = new int[2];
            mSurface.getLocationOnScreen(s);
            sx = s[0] - at[0];
            sy = s[1] - at[1];
            sw = mSurface.getWidth();
            sh = mSurface.getHeight();
        }
        int[] px = SafeInsetMath.surfacePx(dispatched, ignoring, display, visibleBars, w, h, sx, sy, sw, sh);
        float[] next = SafeInsetMath.fractions(px, sw, sh);
        if (lastRotation < 0)
            lastRotation = rotation;
        insetDiag.offer(SafeInsetMath.diagnostic(sw, sh, sx, sy, winW, winH, winX, winY, realW, realH, rotation,
                dispatched, ignoring, visibleBars, navIgnoring, display, px, next, fullscreen), portLogSink);
        boolean lowers = safeInsets.anyApplied()
                && SafeInsetMath.lowersSameRotation(safeInsets.applied(), next, appliedInsetRotation, rotation);
        if (lowers && !confirmed) {
            // a lower value in the same rotation (a dialog, the bars coming and going): read again before it counts
            if (!insetDropPending) {
                insetDropPending = true;
                insetHandler.postDelayed(insetDropRecheck, 300);
            }
            return;
        }
        insetHandler.removeCallbacks(insetDropRecheck);
        insetDropPending = false;
        boolean changed = safeInsets.update(next, nativeInsets);
        appliedInsetRotation = rotation;
        String line = "safe insets " + SafeInsetMath.describe(px) + " px on the " + sw + "x" + sh + " surface (window "
                + w + "x" + h + ", rotation " + rotation + "; cutout insets "
                + SafeInsetMath.describe(dispatched) + ", ignoring visibility "
                + SafeInsetMath.describe(ignoring) + ", bars " + SafeInsetMath.describe(visibleBars) + ", display "
                + SafeInsetMath.describe(display) + ")"
                + (safeInsets.nativeSent() ? "" : ", not yet in the game");
        if (changed || !line.equals(lastInsetLog)) {
            Log.i(TAG, line);
            lastInsetLog = line;
        }
        if (changed && controls != null)
            controls.setSafeInsets(next);
    }

    private void showCoopChat() {
        if (coopChatDialog != null || isFinishing() || isDestroyed())
            return;

        GtaDialog box = new GtaDialog(this, "Chat Co-op");
        final EditText input = box.input("Pesan",
                InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_CAP_SENTENCES);

        // The dialog is a window of its own and takes the focus from the game;
        // without this the game freezes while the player types.
        nativeCoopTyping(true);

        box.button("Batal", false, null);
        box.button("Kirim", true, () -> {
            String text = input.getText().toString().trim();
            if (!text.isEmpty())
                nativeCoopChat(text);
        });
        box.onDismiss(() -> {
            coopChatDialog = null;
            suppressBack();
            nativeCoopTyping(false);
        });
        coopChatDialog = box.show(true);
        input.requestFocus();
    }

    @Override
    protected void onPause() {
        releaseMouse();
        engineKeys.releaseAllImmediate();
        if (controls != null)
            controls.releaseAll();
        if (gamepads != null)
            gamepads.stop();
        // Before Android destroys the window's surface: the render thread lets go of
        // the GL context here, and takes the new surface back in onResume. A context
        // still bound to the destroyed surface is what made the game come back black.
        nativeSetPaused(true);
        insetHandler.removeCallbacks(insetRecheck);
        fpsHandler.removeCallbacks(fpsTick);
        coopHandler.removeCallbacks(coopPoll);
        packHandler.removeCallbacks(packPoll);
        if (keyboardDialog != null) {
            keyboardDialog.dismiss();
            keyboardDialog = null;
        }
        if (coopChatDialog != null) {
            coopChatDialog.dismiss();
            coopChatDialog = null;
        }
        if (cheatDialog != null) {
            cheatDialog.dismiss();
            cheatDialog = null;
        }
        if (settingsDialog != null)
            settingsDialog.dismiss();
        super.onPause();
    }

    @Override
    protected void onResume() {
        super.onResume();
        applyEdgeToEdge();
        nativeSetPaused(false);
        // v1.0.1: the display may have turned while paused; native gets what it lacks
        if (displayListener != null)
            refreshSafeInsets("resume");
        if (gamepads != null)
            gamepads.start();
        if (controls != null) {
            packHandler.removeCallbacks(packPoll);
            packHandler.postDelayed(packPoll, 1500);
        }
        if (fpsView != null) {
            fpsHandler.removeCallbacks(fpsTick);
            fpsHandler.postDelayed(fpsTick, 1000);
        }
        if (coopHud != null) {
            coopHandler.removeCallbacks(coopPoll);
            coopHandler.postDelayed(coopPoll, 400);
        }
    }

    @Override
    protected void onDestroy() {
        engineKeys.releaseAllImmediate();
        if (keyboardDialog != null) keyboardDialog.dismiss();
        if (coopChatDialog != null) coopChatDialog.dismiss();
        if (cheatDialog != null) cheatDialog.dismiss();
        if (settingsDialog != null) settingsDialog.dismiss();
        dismissMissionDialog();
        fpsHandler.removeCallbacks(fpsTick);
        coopHandler.removeCallbacks(coopPoll);
        packHandler.removeCallbacks(packPoll);
        // v1.0.1: the display listener goes before SDL's onDestroy (a turn now would find no window)
        insetHandler.removeCallbacks(insetRecheck);
        if (displayManager != null && displayListener != null)
            displayManager.unregisterDisplayListener(displayListener);
        displayListener = null;
        boolean ending = isFinishing();
        packHandler.removeCallbacksAndMessages(null);
        if (ending && relaunchRequested)
            openLauncherForRelaunch();
        // SDL's onDestroy stops the game's thread (or finds it ended: Quit Game) and lets SDL go
        super.onDestroy();
        // The game's process ends with it, so the next PLAY loads libmain.so into a new one with every global as the
        // game starts it. Only in ":game" (the manifest's): the launcher, in the app's main process, stays.
        if (ending && inGameProcess()) {
            Log.v("GtaIndPort", "the game ended: its process (" + Process.myPid() + ") goes with it");
            Process.killProcess(Process.myPid());
        }
    }

    // a physical gamepad's key or stick: the touch controls a tap brought back step aside again
    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        int key = event.getKeyCode();
        if (key == KeyEvent.KEYCODE_BACK || key == KeyEvent.KEYCODE_ESCAPE) {
            releaseMouse();
            // v1.0.0: the Back that closed a dialog (or its keyboard) is not the game's Escape
            if (backSuppressed())
                return true;
        }
        if (controls != null && event.isFromSource(InputDevice.SOURCE_KEYBOARD)
                && event.getDevice() != null && !event.getDevice().isVirtual()
                && event.getDevice().getKeyboardType() == InputDevice.KEYBOARD_TYPE_ALPHABETIC
                && !event.isFromSource(InputDevice.SOURCE_GAMEPAD)
                && key != KeyEvent.KEYCODE_VOLUME_UP && key != KeyEvent.KEYCODE_VOLUME_DOWN) {
            if (key == KeyEvent.KEYCODE_BACK) key = KeyEvent.KEYCODE_ESCAPE;
            if (event.getAction() == KeyEvent.ACTION_DOWN) {
                controls.onGamepadInput();
                SDLActivity.onNativeKeyDown(key);
                return true;
            }
            if (event.getAction() == KeyEvent.ACTION_UP) {
                SDLActivity.onNativeKeyUp(key);
                return true;
            }
        }
        if (controls != null && GamepadMonitor.fromGamepad(event)) {
            controls.onGamepadInput();
            mirrorGamepadKey(event);
        }
        return super.dispatchKeyEvent(event);
    }

    // v1.0.3: the physical gamepad's arrows CLEO holds, and when its Y went down
    private final java.util.Set<Integer> gamepadArrows = new java.util.HashSet<Integer>();
    private long gamepadYDown;
    private final Handler gamepadHandler = new Handler(Looper.getMainLooper());
    private final Runnable gamepadYRelease = () -> {
        if (controls != null)
            controls.scriptPad(ModControls.TRIANGLE, false);
    };

    /**
     * v1.0.3: a physical gamepad's D-pad is the keyboard's arrows for CLEO (0AB0) in play too, as the touch D-pad's
     * is; a quick tap of Y (Triangle) is held 140 ms on the scripts' pad so 00E1(0, 15) sees it. The game reads the
     * gamepad itself as before (super.dispatchKeyEvent).
     */
    private void mirrorGamepadKey(KeyEvent event) {
        int action = event.getAction();
        if (action != KeyEvent.ACTION_DOWN && action != KeyEvent.ACTION_UP)
            return;
        boolean down = action == KeyEvent.ACTION_DOWN;
        int vk = TouchControlsView.gamepadArrowVk(event.getKeyCode());
        if (vk != 0) {
            if (down && event.getRepeatCount() == 0 && controls.cleoArrows() && gamepadArrows.add(vk))
                nativeSetVirtualKey(vk, true);
            else if (!down && gamepadArrows.remove(vk))
                nativeSetVirtualKey(vk, false);
            return;
        }
        if (event.getKeyCode() == KeyEvent.KEYCODE_BUTTON_Y) {
            if (down && event.getRepeatCount() == 0 && controls.cleoArrows()) {
                gamepadHandler.removeCallbacks(gamepadYRelease);
                gamepadYDown = SystemClock.uptimeMillis();
                controls.scriptPad(ModControls.TRIANGLE, true);
            } else if (!down && gamepadYDown != 0) {
                long left = 140 - (SystemClock.uptimeMillis() - gamepadYDown);
                gamepadYDown = 0;
                if (left > 0)
                    gamepadHandler.postDelayed(gamepadYRelease, left);
                else
                    controls.scriptPad(ModControls.TRIANGLE, false);
            }
        }
    }

    @Override
    public boolean dispatchGenericMotionEvent(android.view.MotionEvent event) {
        if (mouse(event, false)) return true;
        if (controls != null && GamepadMonitor.fromGamepad(event))
            controls.onGamepadInput();
        return super.dispatchGenericMotionEvent(event);
    }

    /** This activity runs in the ":game" process the manifest gives it (minSdk 24: no Application.getProcessName). */
    static boolean inGameProcess() {
        return processName().endsWith(":game");
    }

    private static String processName() {
        try (FileInputStream in = new FileInputStream("/proc/self/cmdline")) {
            byte[] buffer = new byte[256];
            int count = in.read(buffer);
            int end = 0;
            while (end < Math.max(count, 0) && buffer[end] != 0)
                end++;
            return new String(buffer, 0, end, "UTF-8");
        } catch (Exception e) {
            return "";
        }
    }

    /**
     * The game reports where the player is (on foot, driving, in a menu) through
     * SDL_AndroidSendMessage from the port's frame loop, so the on-screen pad can
     * change with it. The constant is SDLActivity's COMMAND_USER + 1.
     */
    @Override
    protected boolean onUnhandledMessage(int command, Object param) {
        if (command == COMMAND_USER + 1 && param instanceof Integer) {
            int state = (Integer) param;
            frontend = (state & (2 | 64)) != 0;
            if (frontend) releaseMouse();
            if (controls != null)
                controls.setGameStateBits(state);
            return true;
        }
        // The game reports a failed mission: (failures << 1) | skipAvailable, or
        // 0 when the prompt must go away. See platform/mission_tools.cpp.
        if (command == COMMAND_USER + 2 && param instanceof Integer) {
            int value = (Integer) param;
            if (value == 0)
                dismissMissionDialog();
            else
                showMissionDialog(value >> 1, (value & 1) != 0);
            return true;
        }
        // PENGATURAN MOD wrote modloader.ini and the game is quitting (port_mods_menu.cpp): the launcher starts it
        // again once this process is gone, so the packs load from a clean start
        if (command == COMMAND_USER + 3) {
            if (!relaunchRequested) {
                relaunchRequested = true;
                // the game's quit finishes this activity; should it stall, the launcher takes over anyway
                packHandler.postDelayed(this::openLauncherForRelaunch, 4000);
            }
            return true;
        }
        // v1.0.0: the pause menu's PENGATURAN LAUNCHER (port_mods_menu.cpp, MENUOPT_PORT_LAUNCHER_SETTINGS)
        if (command == COMMAND_USER + 4) {
            showInGameSettings();
            return true;
        }
        // v1.0.0: the game's own LAYAR LEBAR switch was toggled (Frontend.cpp): the launcher's switch follows it
        if (command == COMMAND_USER + 5 && param instanceof Integer) {
            boolean on = (Integer) param != 0;
            getSharedPreferences(LauncherSettings.PREFS, MODE_PRIVATE).edit()
                    .putBoolean(LauncherSettings.KEY_WIDESCREEN, on).apply();
            Log.i(TAG, "widescreen " + (on ? "on" : "off") + " from the game's menu, saved");
            return true;
        }
        return super.onUnhandledMessage(command, param);
    }

    /** The launcher on top again, told to wait for this process to end and start the game (GateActivity). */
    private void openLauncherForRelaunch() {
        if (relaunchOpened)
            return;
        relaunchOpened = true;
        Intent intent = new Intent(this, GateActivity.class);
        intent.putExtra(GateActivity.EXTRA_RELAUNCH, true);
        intent.addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP | Intent.FLAG_ACTIVITY_SINGLE_TOP);
        try {
            startActivity(intent);
        } catch (RuntimeException e) {
            Log.w("GtaIndPort", "could not open the launcher to restart the game", e);
        }
    }

    private void showMissionDialog(int failures, boolean canSkip) {
        dismissMissionDialog();
        if (isFinishing() || isDestroyed())
            return;

        missionDialogAnswered = false;
        String message = failures <= 1
                ? "Ulangi misi dari awal?"
                : "Gagal " + failures + " kali. Ulangi misi dari awal?";

        GtaDialog box = new GtaDialog(this, "Misi Gagal").message(message).cancelable(true);
        box.button("Nanti", false, () -> {
            missionDialogAnswered = true;
            nativeMissionDismiss();
        });
        if (canSkip)
            box.button("Lewati Misi", false, () -> {
                missionDialogAnswered = true;
                nativeMissionSkip();
            });
        box.button("Ulangi", true, () -> {
            missionDialogAnswered = true;
            nativeMissionRetry();
        });
        box.onDismiss(() -> {
            // dismiss() runs before a button's action: let that action answer first
            new Handler(Looper.getMainLooper()).post(() -> {
                if (!missionDialogAnswered)
                    nativeMissionDismiss();
            });
            missionDialog = null;
        });
        missionDialog = box.show(false);
    }

    private void dismissMissionDialog() {
        if (missionDialog != null) {
            missionDialogAnswered = true;
            missionDialog.dismiss();
            missionDialog = null;
        }
    }

    private static native void nativePhysicalLook(int percent, int flags);
    private static native void nativeExternalMouseMotion(int dx, int dy);
    private static native void nativeExternalMouseButton(int mask);
    private static native void nativeExternalMouseWheel(int wheel);
    private static native void nativeTrimMemory(int level);
    private float lastX = Float.NaN, lastY, remainderX, remainderY;
    private boolean frontend = true, mouseDown;

    @Override public void onTrimMemory(int level) {
        super.onTrimMemory(level);
        if (controls != null && (level == TRIM_MEMORY_RUNNING_MODERATE || level == TRIM_MEMORY_RUNNING_LOW
                || level == TRIM_MEMORY_RUNNING_CRITICAL || level == TRIM_MEMORY_UI_HIDDEN))
            nativeTrimMemory(level);
    }

    @Override public void onLowMemory() {
        super.onLowMemory();
        if (controls != null) nativeTrimMemory(TRIM_MEMORY_RUNNING_CRITICAL);
    }

    @Override protected SDLSurface createSDLSurface(android.content.Context context) {
        return new SDLSurface(context) {
            @Override public boolean onCapturedPointerEvent(MotionEvent event) {
                return mouse(event, true);
            }
        };
    }

    void releaseMouse() {
        if (Build.VERSION.SDK_INT >= 26 && mSurface != null && mSurface.hasPointerCapture())
            mSurface.releasePointerCapture();
        if (controls != null) nativeExternalMouseButton(0);
        mouseDown = false;
        lastX = Float.NaN;
    }

    @Override public boolean dispatchTouchEvent(MotionEvent event) {
        if (mouse(event, false)) return true;
        if (event.getActionMasked() == MotionEvent.ACTION_DOWN) releaseMouse();
        return super.dispatchTouchEvent(event);
    }

    private boolean mouse(MotionEvent e, boolean captured) {
        if (controls == null || (!captured && !e.isFromSource(InputDevice.SOURCE_MOUSE)
                && !e.isFromSource(InputDevice.SOURCE_MOUSE_RELATIVE))) return false;
        if (controls.overlayOpen() || keyboardDialog != null || coopChatDialog != null || missionDialog != null
                || cheatDialog != null || settingsDialog != null || !hasWindowFocus()) {
            releaseMouse();
            return false;
        }
        controls.onGamepadInput();
        float x = e.getX(), y = e.getY();
        int buttons = e.getActionMasked() == MotionEvent.ACTION_CANCEL ? 0 : e.getButtonState();
        float wheel = e.getAxisValue(MotionEvent.AXIS_VSCROLL);
        if (wheel != 0) nativeExternalMouseWheel(Math.round(wheel * 120));
        if (frontend) {
            if (captured) { releaseMouse(); return true; }
            boolean down = (buttons & MotionEvent.BUTTON_PRIMARY) != 0;
            controls.mouseMenu(x,y,mouseDown,down);
            mouseDown = down;
            return true;
        }
        if (!captured && Build.VERSION.SDK_INT >= 26 && !mSurface.hasPointerCapture()) {
            mSurface.requestFocus();
            mSurface.requestPointerCapture();
        }
        float dx = e.getAxisValue(MotionEvent.AXIS_RELATIVE_X);
        float dy = e.getAxisValue(MotionEvent.AXIS_RELATIVE_Y);
        if (dx == 0 && dy == 0) {
            boolean relative = captured || e.isFromSource(InputDevice.SOURCE_MOUSE_RELATIVE);
            dx = relative ? x : Float.isNaN(lastX) ? 0 : x-lastX;
            dy = relative ? y : Float.isNaN(lastX) ? 0 : y-lastY;
        }
        lastX = x;
        lastY = y;
        remainderX += dx;
        remainderY += dy;
        nativeExternalMouseMotion((int)remainderX,(int)remainderY);
        remainderX -= (int)remainderX;
        remainderY -= (int)remainderY;
        // SDL stores middle before right. Android stores secondary before tertiary.
        nativeExternalMouseButton((buttons & 1) | ((buttons & 2) << 1) | ((buttons & 4) >> 1));
        return true;
    }

    private static native void nativeSetPaused(boolean paused);

    private static native int nativeFrameRate();

    private static native void nativeMissionRetry();

    private static native void nativeMissionSkip();

    private static native void nativeMissionDismiss();

    private static native String nativeCoopHud();

    private static native void nativeCoopChat(String text);

    static native void nativeCoopTyping(boolean typing);

    // v1.0.0 (main.c): the cutout's safe insets, LAYAR LEBAR live, Auto Aim, the Madara jump (salto.cs)
    private static native void nativeSetSafeInsets(float left, float right, float top, float bottom);

    /** v1.0.2 (v49): a line straight into port.log; false while port.log is not open yet (the caller sends it again). */
    private static native boolean nativeLogLine(String line);

    static native void nativeSetWidescreen(boolean on);

    static native void nativeSetAutoAim(boolean on);

    static native boolean nativeGetAutoAim();

    static native void nativeSetMadaraJump(boolean on);

    static native boolean nativeGetMadaraJump();

    // v1.0.0 (v43, main.c): Bayangan (0 off, 1 low, 2 high), Lalu Lintas and Gaya HUD, live from PENGATURAN LAUNCHER
    static native void nativeSetShadowQuality(int quality);

    static native void nativeSetLowTraffic(boolean low);

    static native void nativeSetHudStyle(boolean androidHud);

    /* CLEO's keyboard (0AB0): Windows virtual keys held, tapped for some game frames, or typed. */
    static native void nativeSetVirtualKey(int vk, boolean down);

    static native void nativePulseVirtualKey(int vk, int frames);

    static native void nativeTypeVirtualText(String text);

    /** Several keys down together for some game frames. */
    static native void nativePulseKeyCombo(int[] vks, int frames);

    /** v1.0.1: a letter or digit of the QWERTY panel into PC's cheat string (main.c, platform/cleo_input.cpp). */
    static native void nativeQueueCheatChar(int c);

    /** v1.0.3: keys one after another into CLEO's 0AB0 (cleo_input.cpp PortCleoTypeVirtualKeys), at most 32. */
    static native void nativeTypeVirtualKeys(int[] vks);

    /** v1.0.3: Ukuran Peta live (gtaind_mods.cpp PortSetRadarScale): 0.70 to 1.85. */
    static native void nativeSetRadarScale(float scale);

    /** The mission pack that runs (CGame::bMissionPackGame), 0 for the game itself. */
    static native int nativeMissionPackId();

    /** 1 while the map screen is open (the pause menu's too); the overlay hears it as state bit 4. */
    static native int nativeIsMapScreen();

    /** 1 during a cutscene, the game's or a script's widescreen one (DYOM); state bit 32. */
    static native int nativeIsCutscene();

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) applyEdgeToEdge();
        // v1.0.1: the insets again with the focus (the library is loaded by then): native gets what it lacks
        if (hasFocus && displayListener != null)
            refreshSafeInsets("focus");
        if (!hasFocus) releaseMouse();
        if (!hasFocus && controls != null)
            controls.releaseAll();
    }

    /**
     * Phase 7G: with the launcher's Fullscreen on (its default), the game's surface takes the whole panel, the camera
     * cutout's side included (Android 9+: SHORT_EDGES, the notch side in landscape; 11+: ALWAYS), with the system bars
     * hidden and shown only for a swipe. 7F set this in the launcher only, so the game kept a black bar over the notch.
     */
    @SuppressWarnings("deprecation")
    private void applyEdgeToEdge() {
        boolean fullscreen = getSharedPreferences(LauncherSettings.PREFS, MODE_PRIVATE)
                .getBoolean(LauncherSettings.KEY_FULLSCREEN, true);
        if (!fullscreen)
            return;
        android.view.Window window = getWindow();
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            WindowManager.LayoutParams attributes = window.getAttributes();
            int mode = Build.VERSION.SDK_INT >= Build.VERSION_CODES.R
                    ? WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
                    : WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            if (attributes.layoutInDisplayCutoutMode != mode) {
                attributes.layoutInDisplayCutoutMode = mode;
                window.setAttributes(attributes);
            }
        }
        // v1.0.2 (v49): transparent bars with no contrast scrim, so a bar Android or HiOS shows for a moment (a swipe)
        // is never painted as a solid black band over the side of the game
        window.setStatusBarColor(Color.TRANSPARENT);
        window.setNavigationBarColor(Color.TRANSPARENT);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            window.setNavigationBarContrastEnforced(false);
            window.setStatusBarContrastEnforced(false);
        }
        android.view.View decor = window.getDecorView();
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            // v1.0.2 (v49): Android 11+ through WindowInsetsController only. The deprecated setSystemUiVisibility
            // flags (here and SDL's FLAG_FULLSCREEN) fought the controller on TECNO HiOS (Android 14 Go), which then
            // kept a solid 58 px navigation bar over the right of the HUD (tecno_kl4_v48_hud_cutoff.png)
            window.clearFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN
                    | WindowManager.LayoutParams.FLAG_FORCE_NOT_FULLSCREEN);
            window.setDecorFitsSystemWindows(false);
            android.view.WindowInsetsController insets = decor.getWindowInsetsController();
            if (insets != null) {
                // v1.0.1: the system bars only. Hiding displayCutout() too made some ROMs dispatch no cutout (null
                // or zero) to the window, so the HUD never moved clear of the notch; the cutout mode above still
                // lays the surface out under it
                insets.hide(android.view.WindowInsets.Type.systemBars());
                insets.setSystemBarsBehavior(
                        android.view.WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            }
        } else {
            decor.setSystemUiVisibility(android.view.View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                    | android.view.View.SYSTEM_UI_FLAG_FULLSCREEN
                    | android.view.View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                    | android.view.View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                    | android.view.View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                    | android.view.View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
        }
    }

    /**
     * Back pauses the game (Escape, as on the PC) instead of killing it on a
     * stray press; the game's own menu quits it.
     */
    @Override
    public void onBackPressed() {
        releaseMouse();
        if (backSuppressed())
            return;
        SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_ESCAPE);
        SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_ESCAPE);
    }
}
