package mu.alma.gtasa.port;

import android.app.Dialog;
import android.content.SharedPreferences;
import android.content.res.ColorStateList;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.text.InputType;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.TextView;
import android.widget.Toast;

import java.io.File;

/**
 * v1.0.0: PENGATURAN LAUNCHER inside the game: the pause menu's entry (0x8004) and the CLEO menu's gear open it.
 *
 * v1.0.0 (v43): every row is LIVE, nothing waits for a restart: the controls' look and size, the camera, the keyboard
 * panel, Auto Aim, LAYAR LEBAR, the FPS badge, fullscreen, and the shadows (the real-time pool is rebuilt on the game's
 * thread), the traffic (the game's thread sets the maxima) and the HUD style (the radar moves, the pad is laid out
 * again). The Madara jump (salto.cs) is the CLEO menu's alone. The resolution, the streaming memory and the ModLoader
 * packs stay in the launcher. Every change is written to the launcher's prefs at once, so the launcher shows it too (it
 * reloads them on resume) and the next start begins with it.
 */
final class InGameSettingsDialog {

    private final GameActivity activity;
    private final SharedPreferences prefs;
    private final GtaDialog box;
    private final LinearLayout list;
    private Dialog dialog;

    InGameSettingsDialog(GameActivity activity, boolean overlay) {
        this.activity = activity;
        this.prefs = activity.getSharedPreferences(LauncherSettings.PREFS, android.content.Context.MODE_PRIVATE);
        box = new GtaDialog(activity, "Pengaturan Launcher", overlay);
        box.cancelable(true);
        list = new LinearLayout(activity);
        list.setOrientation(LinearLayout.VERTICAL);
        build();
        ScrollView scroll = new ScrollView(activity);
        scroll.setFillViewport(false);
        scroll.addView(list);
        int height = (int) (activity.getResources().getDisplayMetrics().heightPixels * 0.62f);
        scroll.setLayoutParams(new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, height));
        box.view(scroll);
        box.button("Tutup", false, null);
    }

    void show(Runnable onClosed) {
        box.onDismiss(() -> {
            dialog = null;
            if (onClosed != null)
                onClosed.run();
        });
        dialog = box.show(false);
    }

    void dismiss() {
        if (dialog != null)
            dialog.dismiss();
    }

    // ---- the rows -------------------------------------------------------------------

    private void build() {
        section("LIVE — langsung berlaku");
        slider("Lebar tampilan 3D",80,135,prefs.getInt(LauncherSettings.KEY_WORLD_WIDTH,100),"%", value -> {
            prefs.edit().putInt(LauncherSettings.KEY_WORLD_WIDTH,value).commit();
            GameActivity.nativeGameOption(0,value);
        });
        slider("Cahaya cat kendaraan",0,100,prefs.getInt(LauncherSettings.KEY_CAR_FILL,100),"%", value -> {
            prefs.edit().putInt(LauncherSettings.KEY_CAR_FILL,value).commit();
            GameActivity.nativeGameOption(1,value);
        });
        note("Lebar 3D memerlukan Layar Lebar. Cahaya cat memerlukan refleksi kendaraan.");
        choice("Bentuk tombol melayang",new String[]{"Kapsul","Bulat","Kotak"},new String[]{"pill","circle","square"},
                prefs.getString("float_form","pill"), value -> {
            prefs.edit().putString("float_form",value).commit();
            activity.applyLiveSettings();
        });
        slider("Ukuran tombol melayang",60,160,5,prefs.getInt("float_percent",100),"%", value -> {
            prefs.edit().putInt("float_percent",value).commit();
            activity.applyLiveSettings();
        });
        toggle("Auto Aim", "Kamera sentuh mengunci target terdekat saat membidik (geser kamera untuk lepas)",
                prefs.getBoolean(LauncherSettings.KEY_AUTO_AIM, true), on -> {
                    prefs.edit().putBoolean(LauncherSettings.KEY_AUTO_AIM, on).commit();
                    try {
                        GameActivity.nativeSetAutoAim(on);
                    } catch (UnsatisfiedLinkError ignored) {
                    }
                });
        toggle("Toggle Scope Sniper", "Ketuk tombol bidik sekali untuk mempertahankan scope sniper. Ketuk lagi untuk keluar.",
                prefs.getBoolean(LauncherSettings.KEY_TOGGLE_SNIPER_SCOPE, false), on -> {
                    prefs.edit().putBoolean(LauncherSettings.KEY_TOGGLE_SNIPER_SCOPE, on).commit();
                    activity.applyLiveSettings();
                });
        toggle("Layar Lebar", "Gambar 16:9 penuh (sama dengan LAYAR LEBAR di menu Display game)",
                prefs.getBoolean(LauncherSettings.KEY_WIDESCREEN, true), on -> {
                    prefs.edit().putBoolean(LauncherSettings.KEY_WIDESCREEN, on).commit();
                    try {
                        GameActivity.nativeSetWidescreen(on);
                    } catch (UnsatisfiedLinkError ignored) {
                    }
                });
        choice("Gaya Kontrol", new String[]{"GTA Mobile", "Klasik PS"},
                new String[]{LauncherSettings.MOBILE, LauncherSettings.CLASSIC},
                prefs.getString(LauncherSettings.STYLE, LauncherSettings.MOBILE), value -> {
                    prefs.edit().putString(LauncherSettings.STYLE, value).commit();
                    activity.applyLiveSettings();
                });
        choice("Mode Kemudi", new String[]{"Analog", "Tombol"},
                new String[]{LauncherSettings.ANALOG, LauncherSettings.BUTTONS},
                prefs.getString(LauncherSettings.STEER, LauncherSettings.ANALOG), value -> {
                    prefs.edit().putString(LauncherSettings.STEER, value).commit();
                    activity.applyLiveSettings();
                });
        slider("Ukuran Tombol", 70, 140, prefs.getInt(LauncherSettings.KEY_CONTROL_SCALE, 100), "%", value -> {
            prefs.edit().putInt(LauncherSettings.KEY_CONTROL_SCALE, value).commit();
            activity.applyLiveSettings();
        });
        slider("Transparansi", 20, 100, prefs.getInt(LauncherSettings.KEY_CONTROL_OPACITY, 55), "%", value -> {
            prefs.edit().putInt(LauncherSettings.KEY_CONTROL_OPACITY, value).commit();
            activity.applyLiveSettings();
        });
        slider("Sensitivitas Kamera", 30, 250, prefs.getInt(LauncherSettings.KEY_LOOK_SENSITIVITY, 100), "%",
                value -> {
                    prefs.edit().putInt(LauncherSettings.KEY_LOOK_SENSITIVITY, value).commit();
                    activity.applyLiveSettings();
                });
        toggle("Auto-Fade dengan Gamepad", "Kontrol sentuh menyingkir saat gamepad dipakai",
                prefs.getBoolean(LauncherSettings.KEY_GAMEPAD_AUTOHIDE, true), on -> {
                    prefs.edit().putBoolean(LauncherSettings.KEY_GAMEPAD_AUTOHIDE, on).commit();
                    activity.applyLiveSettings();
                });
        // v1.1.0 (55) P03: two layouts (RINGKAS is gone; a saved one shows as QWERTY)
        choice("Mode Keyboard", new String[]{"QWERTY", "NUM/FN"},
                new String[]{ModToolbar.KB_QWERTY, ModToolbar.KB_EXT},
                KeyboardModes.normalize(prefs.getString(LauncherSettings.KEY_KB_MODE, null)), value -> {
                    prefs.edit().putString(LauncherSettings.KEY_KB_MODE, value).commit();
                    activity.applyLiveSettings();
                });
        toggle("Tombol Keyboard / DYOM", "Tombol keyboard di dok kiri",
                prefs.getBoolean(LauncherSettings.KEY_KEYBOARD_BUTTON, true), on -> {
                    prefs.edit().putBoolean(LauncherSettings.KEY_KEYBOARD_BUTTON, on).commit();
                    activity.applyLiveSettings();
                });
        toggle("FPS Counter", null, prefs.getBoolean(LauncherSettings.KEY_FPS, true), on -> {
            prefs.edit().putBoolean(LauncherSettings.KEY_FPS, on).commit();
            activity.applyLiveSettings();
        });
        // v1.1.0 (55) P09: the Performance Monitor, live
        choice("Monitor Performa", PerfMonitor.MODE_LABELS, new String[]{"0", "1", "2", "3"},
                String.valueOf(PerfMonitor.mode(prefs.getInt(LauncherSettings.KEY_PERF_MODE, PerfMonitor.OFF))),
                value -> {
                    prefs.edit().putInt(LauncherSettings.KEY_PERF_MODE, Integer.parseInt(value)).commit();
                    activity.applyPerfMonitor(true);
                });
        toggle("Fullscreen", "Layar penuh sampai ke area notch, bar sistem tersembunyi",
                prefs.getBoolean(LauncherSettings.KEY_FULLSCREEN, true), on -> {
                    prefs.edit().putBoolean(LauncherSettings.KEY_FULLSCREEN, on).commit();
                    activity.applyFullscreen(on);
                });
        // v1.0.0 (v43): these three were PERLU RESTART; they apply at once now
        String shadow = prefs.getString(LauncherSettings.KEY_SHADOWS, LauncherSettings.DEFAULT_SHADOWS);
        try {
            int live = GameActivity.nativeRequestedShadowQuality();
            if (live >= 0 && live <= 2)
                shadow = live == 0 ? "off" : live == 1 ? "low" : "high";
        } catch (UnsatisfiedLinkError ignored) {
        }
        choice("Bayangan", "LOW memakai bayangan kontak ringan", new String[]{"OFF", "LOW", "HIGH"},
                new String[]{"off", "low", "high"}, shadow, value -> {
                    prefs.edit().putString(LauncherSettings.KEY_SHADOWS, value)
                            .putBoolean(LauncherSettings.KEY_GFX_AUTO, false).commit();
                    try {
                        GameActivity.nativeSetShadowQuality(shadowQuality(value));
                    } catch (UnsatisfiedLinkError ignored) {
                    }
                });
        choice("Lalu Lintas", new String[]{"LOW", "NORMAL"}, new String[]{"low", "normal"},
                prefs.getString(LauncherSettings.KEY_TRAFFIC, "normal"), value -> {
                    prefs.edit().putString(LauncherSettings.KEY_TRAFFIC, value).commit();
                    try {
                        GameActivity.nativeSetLowTraffic("low".equals(value));
                    } catch (UnsatisfiedLinkError ignored) {
                    }
                });
        choice("Gaya HUD", new String[]{"HUD PC Ori", "HUD Android"},
                new String[]{LauncherSettings.HUD_PC, LauncherSettings.HUD_ANDROID},
                prefs.getString(LauncherSettings.KEY_HUD_STYLE, LauncherSettings.HUD_PC), value -> {
                    prefs.edit().putString(LauncherSettings.KEY_HUD_STYLE, value).commit();
                    try {
                        GameActivity.nativeSetHudStyle(LauncherSettings.HUD_ANDROID.equals(value));
                    } catch (UnsatisfiedLinkError ignored) {
                    }
                    activity.applyLiveSettings();
                });
        // v1.0.3: Ukuran Peta: the radar's size, live; the pad's zones and the FPS badge follow it
        slider("Ukuran Peta", RadarScale.MIN_PERCENT, RadarScale.MAX_PERCENT, RadarScale.STEP_PERCENT,
                RadarScale.clampPercent(prefs.getInt(RadarScale.KEY, RadarScale.DEFAULT_PERCENT)), "%", value -> {
                    prefs.edit().putInt(RadarScale.KEY, RadarScale.clampPercent(value)).commit();
                    activity.applyLiveSettings();
                    HudBackup.saveSoon(activity);
                });
        section("GRAFIS — berlaku setelah keluar dan PLAY lagi");
        action("Rasio aspek  ·  " + prefs.getString(LauncherSettings.ASPECT,"full")).setOnClickListener(v ->
                new android.app.AlertDialog.Builder(activity).setTitle("Rasio aspek")
                        .setItems(LauncherSettings.RATIOS, (d,i) -> {
                            prefs.edit().putString(LauncherSettings.ASPECT,LauncherSettings.ASPECTS[i]).commit();
                            ((Button)v).setText("RASIO ASPEK  ·  " + LauncherSettings.RATIOS[i]);
                        }).show());
        choice("Upscaling", new String[]{"OFF","Bilinear","Sharp","FSR 1.0"},new String[]{"0","1","2","3"},
                prefs.getString("upscale_mode","0"), value -> prefs.edit().putString("upscale_mode",value).commit());
        slider("Ketajaman Sharp / FSR",0,100,5,prefs.getInt("upscale_sharpness",35),"%",
                value -> prefs.edit().putInt("upscale_sharpness",value).commit());
        toggle("HUD resolusi asli","Memerlukan upscaling",prefs.getBoolean("upscale_hud",true),
                on -> prefs.edit().putBoolean("upscale_hud",on).commit());
        toggle("Resolusi dinamis","Memerlukan upscaling",prefs.getBoolean("upscale_dynamic",false),
                on -> prefs.edit().putBoolean("upscale_dynamic",on).commit());
        choice("Target FPS",new String[]{"30","45","60","90"},new String[]{"30","45","60","90"},
                prefs.getString("upscale_fps","30"),value -> prefs.edit().putString("upscale_fps",value).commit());
        toggle("Efek IMFX",null,prefs.getBoolean(LauncherSettings.KEY_IMFX,true),
                on -> prefs.edit().putBoolean(LauncherSettings.KEY_IMFX,on).commit());
        note("Resolusi dasar, RAM streaming dan pack ModLoader tetap di launcher.");

        section("BANTUAN");
        Button send = action("Kirim port.log ke Developer");
        send.setOnClickListener(v -> confirmSend());
        note("Mengirim 512 KB terakhir port.log beserta info perangkat (model, Android, RAM). Tidak ada data lain.");
    }

    /** v1.0.0 (v43): the Bayangan chip's value as shadow_quality.cpp's 0 off, 1 low, 2 high. */
    static int shadowQuality(String value) {
        if ("off".equals(value))
            return 0;
        if ("high".equals(value))
            return 2;
        return 1;
    }

    private void confirmSend() {
        GtaDialog ask = new GtaDialog(activity, "Kirim port.log");
        ask.message("Ceritakan singkat masalahnya (opsional), lalu ketuk KIRIM.");
        final EditText words = ask.input("Contoh: crash saat ganti skin", InputType.TYPE_CLASS_TEXT
                | InputType.TYPE_TEXT_FLAG_CAP_SENTENCES);
        ask.button("Batal", false, null);
        ask.button("Kirim", true, () -> {
            File gameDir = new File(LaunchConfiguration.gameDirOr(
                    prefs.getString(LauncherSettings.KEY_DIR, LauncherSettings.DEFAULT_DIR)));
            Toast.makeText(activity, "Mengirim port.log\u2026", Toast.LENGTH_SHORT).show();
            LogReporter.send(activity, LogReporter.logFile(gameDir), words.getText().toString(),
                    (ok, message) -> Toast.makeText(activity, message, Toast.LENGTH_LONG).show());
        });
        ask.onDismiss(activity::suppressBack);
        ask.show(false);
    }

    // ---- widgets ----------------------------------------------------------------------

    interface OnToggle {
        void changed(boolean on);
    }

    interface OnValue<T> {
        void changed(T value);
    }

    private int dp(float v) {
        return box.dp(v);
    }

    private void section(String title) {
        TextView view = new TextView(activity);
        view.setText(title);
        view.setTextColor(GtaMenu.GOLD);
        view.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        view.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13);
        view.setLetterSpacing(0.06f);
        view.setPadding(0, dp(list.getChildCount() == 0 ? 2 : 14), 0, dp(4));
        list.addView(view);
        View rule = new View(activity);
        rule.setBackgroundColor(0x55E8A838);
        list.addView(rule, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, Math.max(1, dp(1))));
    }

    private TextView note(String text) {
        TextView view = new TextView(activity);
        view.setText(text);
        view.setTextColor(GtaMenu.DIM);
        view.setTextSize(TypedValue.COMPLEX_UNIT_SP, 12);
        view.setPadding(0, dp(4), 0, dp(4));
        list.addView(view);
        return view;
    }

    private TextView label(LinearLayout into, String title, String sub) {
        LinearLayout texts = new LinearLayout(activity);
        texts.setOrientation(LinearLayout.VERTICAL);
        TextView t = new TextView(activity);
        t.setText(title);
        t.setTextColor(GtaMenu.WHITE);
        t.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        t.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
        texts.addView(t);
        if (sub != null) {
            TextView s = new TextView(activity);
            s.setText(sub);
            s.setTextColor(GtaMenu.DIM);
            s.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11.5f);
            texts.addView(s);
        }
        into.addView(texts, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        return t;
    }

    private LinearLayout row() {
        LinearLayout row = new LinearLayout(activity);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPadding(0, dp(6), 0, dp(6));
        list.addView(row, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT));
        return row;
    }

    /**
     * v1.0.0 (v41): a switch is NYALA | MATI, two chips as a choice's (the gold one is on): an android.widget.Switch
     * drew almost nothing under the game's Theme.NoTitleBar (seen on Android 15).
     */
    private void toggle(String title, String sub, boolean checked, OnToggle listener) {
        choice(title, sub, ToggleChoice.LABELS, ToggleChoice.VALUES, ToggleChoice.valueOf(checked),
                value -> listener.changed(ToggleChoice.isOn(value)));
    }

    private void choice(String title, String[] labels, String[] values, String current,
                        OnValue<String> listener) {
        choice(title, null, labels, values, current, listener);
    }

    private void choice(String title, String sub, String[] labels, String[] values, String current,
                        OnValue<String> listener) {
        LinearLayout row = row();
        label(row, title, sub);
        final ToggleChoice state = new ToggleChoice(current);
        final Button[] buttons = new Button[labels.length];
        for (int i = 0; i < labels.length; i++) {
            final String value = values[i];
            Button chip = box.chip(labels[i]);
            buttons[i] = chip;
            chip.setTag(value);
            chip.setOnClickListener(v -> {
                // the chip already on changes nothing (no second toast, no second save)
                if (!state.select(value))
                    return;
                for (Button b : buttons)
                    paint(b, state.isSelected((String) b.getTag()));
                listener.changed(value);
            });
            paint(chip, state.isSelected(value));
            LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            params.leftMargin = dp(4);
            row.addView(chip, params);
        }
    }

    private void paint(Button chip, boolean on) {
        GradientDrawable back = new GradientDrawable();
        back.setColor(on ? GtaMenu.GOLD : 0xFF1E2125);
        back.setCornerRadius(dp(2));
        back.setStroke(Math.max(1, dp(1)), on ? GtaMenu.GOLD : 0x55FFFFFF);
        chip.setBackground(back);
        chip.setTextColor(on ? 0xFF1A1206 : GtaMenu.WHITE);
    }

    private void slider(String title, final int min, int max, int value, final String suffix,
                        OnValue<Integer> listener) {
        slider(title, min, max, 1, value, suffix, listener);
    }

    /** v1.0.3: a slider in steps (Ukuran Peta: 70% to 185% by 5%). */
    private void slider(String title, final int min, int max, final int step, int value, final String suffix,
                        OnValue<Integer> listener) {
        LinearLayout row = row();
        final TextView t = label(row, title + "  " + value + suffix, null);
        SeekBar bar = new SeekBar(activity);
        bar.setMax((max - min) / step);
        bar.setProgress(Math.max(0, Math.min((max - min) / step, (value - min) / step)));
        bar.setThumbTintList(ColorStateList.valueOf(GtaMenu.GOLD));
        bar.setProgressTintList(ColorStateList.valueOf(GtaMenu.GOLD));
        bar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override
            public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
                t.setText(title + "  " + (progress * step + min) + suffix);
            }

            @Override
            public void onStartTrackingTouch(SeekBar seekBar) {
            }

            @Override
            public void onStopTrackingTouch(SeekBar seekBar) {
                listener.changed(seekBar.getProgress() * step + min);
            }
        });
        row.addView(bar, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1.1f));
    }

    private Button action(String text) {
        Button button = new Button(activity);
        button.setText(text.toUpperCase());
        button.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        button.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14);
        button.setTextColor(GtaMenu.GOLD);
        GradientDrawable back = new GradientDrawable();
        back.setColor(0x14E8A838);
        back.setCornerRadius(dp(2));
        back.setStroke(Math.max(1, dp(1)), GtaMenu.GOLD);
        button.setBackground(back);
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT);
        params.topMargin = dp(8);
        list.addView(button, params);
        return button;
    }
}
