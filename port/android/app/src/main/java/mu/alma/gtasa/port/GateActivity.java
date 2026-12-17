package mu.alma.gtasa.port;

import android.Manifest;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.DialogInterface;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.graphics.Typeface;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.Handler;
import android.os.Looper;
import android.provider.Settings;
import android.text.InputType;
import android.util.DisplayMetrics;
import android.view.Display;
import android.view.DisplayCutout;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.view.WindowManager;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ListView;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.Switch;
import android.widget.TextView;
import android.widget.Toast;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileOutputStream;
import java.io.FileReader;
import java.io.FileWriter;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;

/**
 * The GTA Extreme Indonesia launcher: a home screen (the loading-screen art, what is installed, PLAY) and a
 * two-pane settings screen (GENERAL, GRAPHICS, MODS &amp; ENGINE, CONTROLS, ABOUT). It checks the player's own game
 * files and storage access, and holds the settings the game cannot show before it starts. Settings are staged on
 * their screen and written by APPLY &amp; SAVE (prefs with commit(), limit_adjuster.ini, modloader.ini), since the
 * game runs in its own process (":game") and reads them once when it starts. PLAY writes launcher.conf and starts
 * GameActivity.
 */
public class GateActivity extends Activity {

    private static final int REQUEST_STORAGE = 1;
    private static final int REQUEST_ADD_MUSIC = 3;
    /** The two hero screens cross-fade this often. */
    private static final long HERO_ROTATE_MS = 8000;

    /** GameActivity's restart after PENGATURAN MOD: wait for the ":game" process to end, then PLAY again. */
    static final String EXTRA_RELAUNCH = "mu.alma.gtasa.port.RELAUNCH";
    // how long the relaunch waits for the old game process, and how often it looks
    private static final long RELAUNCH_WAIT_MS = 5000, RELAUNCH_POLL_MS = 150;

    static final int TAB_GENERAL = 0, TAB_GRAPHICS = 1, TAB_MODS = 2, TAB_CONTROLS = 3, TAB_ABOUT = 4;
    private static final String[] TAB_NAMES = {"GENERAL", "GRAPHICS", "MODS & ENGINE", "CONTROLS", "ABOUT"};
    /** The resolution scale chips, in percent of the screen's own size. */
    static final int[] RESOLUTION_SCALES = LauncherSettings.RESOLUTION_SCALES;

    private SharedPreferences prefs;
    private LauncherUi ui;
    private final Handler handler = new Handler(Looper.getMainLooper());

    // the two screens
    private FrameLayout screens;
    /** v1.0.1: the gold "Update vX.Y.Z tersedia" banner over the screens, while one is shown. */
    private View updateBanner;
    /** v1.0.1: the ABOUT tab's update line, its note says what the last check found. */
    private TextView updateNote;
    private View homeView, settingsView;
    private boolean settingsShown;

    // home
    private ImageView heroA, heroB;
    private boolean heroAShown = true;
    private TextView headerStorage, headerMemory, heroStatus, modsStat, dyomStat, footerVersion, footerStatus;
    private TextView playButton;
    private final Runnable heroRotate = new Runnable() {
        @Override
        public void run() {
            crossFadeHero();
            handler.postDelayed(this, HERO_ROTATE_MS);
        }
    };

    // settings
    private int activeTab = TAB_GENERAL;
    private final TextView[] tabLabels = new TextView[TAB_NAMES.length];
    private final View[] tabMarks = new View[TAB_NAMES.length];
    private final View[] tabPanes = new View[TAB_NAMES.length];
    private ScrollView paneScroll;
    private String loadedSnapshot = "";

    // GENERAL
    private EditText dirField;
    private LinearLayout checklist;
    private TextView accessButton;
    private Switch fpsSwitch, soundSwitch;
    private LinearLayout coopBody;
    private TextView coopToggle;
    private Spinner coopModeSpinner;
    private EditText coopNameField, coopAddrField, coopPortField, coopRoomField;

    // GRAPHICS
    private LauncherUi.Chips streamingChips, resolutionChips, shadowChips;
    private LauncherUi.Chips style, steering;
    // v1.0.0: the keyboard panel's layout (RINGKAS / QWERTY) and Auto Aim
    private LauncherUi.Chips kbModeChips;
    private Switch autoAimSwitch;
    private LauncherUi.Chips gfxPresetChips, drawDistChips, texCapChips, trafficChips, hudStyleChips;
    private Switch postFxSwitch, plantsSwitch, reflectionsSwitch, atcSwitch, resyncSwitch;
    private TextView gfxPresetNote;
    private boolean applyingGfx;          // a preset is setting the knobs: they do not re-mark the preset
    private LauncherUi.Meter streamingMeter;
    private TextView streamingNote, resolutionNote;
    private int streamingShown = -1;      // the value the chips showed for the folder's file
    private int streamingFile = -1;       // the folder's StreamingMemory as the game reads it, -1 for none
    private File streamingDir;            // the folder streamingShown was read from
    private boolean scopedWarned;         // Android 10 without legacy storage, said once
    // the budget for launcher.conf's streaming_mb: the chips' (or this phone's) when limit_adjuster.ini can't be written
    private int streamingForGame = -1;
    private boolean streamingOverride;     // limit_adjuster.ini could not be written: launcher.conf's budget wins
    private Switch fullscreenSwitch, widescreenSwitch, imfxSwitch;

    // MODS & ENGINE
    private LinearLayout modList;
    private final Map<String, Boolean> pendingMods = new LinkedHashMap<String, Boolean>();
    private Switch radarRectSwitch, driverViewSwitch, missionRetrySwitch;

    // CONTROLS
    private Switch controlsSwitch, toolbarSwitch, invertXSwitch, invertYSwitch, gamepadSwitch, keyboardButtonSwitch;
    private TextView toolbarNote;
    private LauncherUi.Slider scaleRow, opacityRow, lookRow;
    // v1.0.3: Ukuran Peta, the radar's size (RadarScale: 70% to 185% by 5%)
    private LauncherUi.Slider radarRow;

    private int nativeWidth, nativeHeight;
    private AlertDialog dialog;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if (Build.VERSION.SDK_INT >= 28) {
            WindowManager.LayoutParams attributes = getWindow().getAttributes();
            attributes.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(attributes);
        }
        prefs = getSharedPreferences(LauncherSettings.PREFS, MODE_PRIVATE);
        // v1.0.3: an update that wiped the prefs gets the HUD back from <gameDir>/user/hud_layout.ini, or the first
        // backup is written
        HudBackup.sync(this);
        measureScreen();
        DisplayMetrics metrics = getResources().getDisplayMetrics();
        int heightDp = (int) (Math.min(metrics.widthPixels, metrics.heightPixels) / metrics.density);
        ui = new LauncherUi(this, heightDp);
        setContentView(buildScreens());
        if (autoDetectGameFolder())
            prefs.edit().putString(LauncherSettings.KEY_DIR, dirField.getText().toString().trim()).commit();
        loadedSnapshot = snapshot();
        updateStatus();
        handleRelaunch(getIntent());
        checkForUpdate(false);
    }

    // ---- v1.0.1: the update check -------------------------------------------

    /**
     * Asks GitHub for the latest release (UpdateChecker: at most once in 6 hours, unless manual). Nothing is shown
     * for no newer release or any failure, except on a manual check, whose answer is the ABOUT tab's note.
     */
    private void checkForUpdate(final boolean manual) {
        if (manual && updateNote != null)
            updateNote.setText("Memeriksa\u2026");
        UpdateChecker.check(prefs, versionName(), manual, new UpdateChecker.Listener() {
            @Override
            public void done(final UpdateChecker.Release release) {
                handler.post(new Runnable() {
                    @Override
                    public void run() {
                        if (isFinishing() || isDestroyed())
                            return;
                        if (manual && updateNote != null)
                            updateNote.setText(release != null ? "Versi baru: v" + release.version
                                    : "Tidak ada update baru (atau sedang offline)");
                        if (release != null)
                            showUpdateBanner(release, manual);
                    }
                });
            }
        });
    }

    /** The gold banner: a tap opens the release page, the x hides it (and that release's banner from then on). */
    private void showUpdateBanner(final UpdateChecker.Release release, boolean manual) {
        final String tag = release.version.toString();
        if (screens == null || (!manual && tag.equals(prefs.getString(UpdateChecker.KEY_DISMISSED, ""))))
            return;
        if (updateBanner != null)
            screens.removeView(updateBanner);
        LinearLayout bar = new LinearLayout(this);
        bar.setOrientation(LinearLayout.HORIZONTAL);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        bar.setPadding(ui.sdp(14), ui.sdp(6), ui.sdp(6), ui.sdp(6));
        bar.setBackground(LauncherUi.round(LauncherUi.AMBER, ui.sdp(18), 0x66FFE3A6, Math.max(1, ui.dp(1))));
        bar.setElevation(ui.dp(6));
        TextView text = ui.text(UpdateChecker.bannerText(release), 12.5f, LauncherUi.ON_AMBER, true);
        bar.addView(text);
        TextView close = ui.text("\u00D7", 18f, LauncherUi.ON_AMBER, true);
        close.setPadding(ui.sdp(12), 0, ui.sdp(8), 0);
        close.setContentDescription("Tutup");
        bar.addView(close);
        bar.setOnClickListener(v -> openUpdate(release.url));
        close.setOnClickListener(v -> {
            prefs.edit().putString(UpdateChecker.KEY_DISMISSED, tag).apply();
            screens.removeView(bar);
            if (updateBanner == bar)
                updateBanner = null;
        });
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.TOP | Gravity.CENTER_HORIZONTAL);
        lp.topMargin = ui.sdp(8);
        screens.addView(bar, lp);
        updateBanner = bar;
    }

    /** The release page in the system browser (checked against the port's releases once more). */
    private void openUpdate(String url) {
        if (!UpdateChecker.allowedUrl(url))
            return;
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url)));
        } catch (ActivityNotFoundException e) {
            Toast.makeText(this, "Tidak ada browser untuk membuka halaman update", Toast.LENGTH_SHORT).show();
        }
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        handleRelaunch(intent);
    }

    /**
     * After PENGATURAN MOD the game quits and asks for a restart: the new modloader.ini, CLEO scripts, models and
     * sounds load only at start. A clean start needs the old ":game" process gone first (it ends in
     * GameActivity.onDestroy), so this waits for it, at most RELAUNCH_WAIT_MS, then plays.
     */
    private void handleRelaunch(Intent intent) {
        if (intent == null || !intent.getBooleanExtra(EXTRA_RELAUNCH, false))
            return;
        // the in-game settings may have changed the prefs (the ":game" process wrote them)
        reloadPrefs();
        intent.removeExtra(EXTRA_RELAUNCH);
        setIntent(new Intent(this, GateActivity.class));
        Toast.makeText(this, "Memuat ulang mod\u2026", Toast.LENGTH_SHORT).show();
        final long deadline = android.os.SystemClock.uptimeMillis() + RELAUNCH_WAIT_MS;
        handler.post(new Runnable() {
            @Override
            public void run() {
                if (isFinishing() || isDestroyed())
                    return;
                if (gameProcessRunning() && android.os.SystemClock.uptimeMillis() < deadline) {
                    handler.postDelayed(this, RELAUNCH_POLL_MS);
                    return;
                }
                startGame();
            }
        });
    }

    /**
     * v1.0.0: the game's process (":game") writes the prefs too (the in-game settings, the panels' places, the
     * keyboard's layout, the game's own LAYAR LEBAR), and this process keeps its own copy in memory, which a later
     * saveSettings() would write back over them. So the copy is read again from the file whenever the launcher
     * comes back (MODE_MULTI_PROCESS reloads a file changed by another process), and the settings controls follow
     * it unless the settings screen is open with changes of its own.
     */
    @SuppressWarnings("deprecation")
    private void reloadPrefs() {
        prefs = getSharedPreferences(LauncherSettings.PREFS, MODE_PRIVATE | MODE_MULTI_PROCESS);
        if (dirField != null && (!settingsShown || !isDirty()))
            loadControls();
    }

    /** True while the app's ":game" process (GameActivity's) is still alive. */
    private boolean gameProcessRunning() {
        android.app.ActivityManager manager = (android.app.ActivityManager) getSystemService(ACTIVITY_SERVICE);
        java.util.List<android.app.ActivityManager.RunningAppProcessInfo> running =
                manager != null ? manager.getRunningAppProcesses() : null;
        if (running == null)
            return false;
        String name = getPackageName() + ":game";
        for (android.app.ActivityManager.RunningAppProcessInfo info : running) {
            if (name.equals(info.processName))
                return true;
        }
        return false;
    }

    @Override
    protected void onResume() {
        super.onResume();
        reloadPrefs();
        immersive();
        updateStatus();
        handler.removeCallbacks(heroRotate);
        handler.postDelayed(heroRotate, HERO_ROTATE_MS);
    }

    @Override
    protected void onPause() {
        super.onPause();
        handler.removeCallbacks(heroRotate);
        // staged settings wait for APPLY & SAVE; outside the settings screen the controls already match the prefs
        if (!settingsShown || !isDirty())
            saveSettings();
        dismissDialog();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus)
            immersive();
    }

    @Override
    public void onBackPressed() {
        if (settingsShown) {
            leaveSettings();
            return;
        }
        super.onBackPressed();
    }

    /** Full screen, bars hidden until swiped: a landscape launcher needs every row it can get. */
    @SuppressWarnings("deprecation")
    private void immersive() {
        getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);
    }

    private void measureScreen() {
        int w, h;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            // Phase 7G: the whole panel, the cutout's side included (the game's surface is edge to edge)
            android.graphics.Rect bounds = getWindowManager().getMaximumWindowMetrics().getBounds();
            w = bounds.width();
            h = bounds.height();
        } else {
            Display display = getWindowManager().getDefaultDisplay();
            DisplayMetrics metrics = new DisplayMetrics();
            display.getRealMetrics(metrics);
            w = metrics.widthPixels;
            h = metrics.heightPixels;
        }
        nativeWidth = Math.max(w, h);
        nativeHeight = Math.min(w, h);
    }

    // ---- the two screens ---------------------------------------------------

    private View buildScreens() {
        screens = new FrameLayout(this);
        screens.setBackgroundColor(LauncherUi.CANVAS);
        homeView = buildHome();
        settingsView = buildSettings();
        screens.addView(homeView, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
        screens.addView(settingsView, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
        settingsView.setVisibility(View.GONE);
        // a notch or a rounded corner keeps its side: the content stays inside the safe area
        screens.setOnApplyWindowInsetsListener((v, insets) -> {
            int left = 0, top = 0, right = 0, bottom = 0;
            if (Build.VERSION.SDK_INT >= 28) {
                DisplayCutout cutout = insets.getDisplayCutout();
                if (cutout != null) {
                    left = cutout.getSafeInsetLeft();
                    top = cutout.getSafeInsetTop();
                    right = cutout.getSafeInsetRight();
                    bottom = cutout.getSafeInsetBottom();
                }
            }
            v.setPadding(left, top, right, bottom);
            return insets;
        });
        return screens;
    }

    private View buildHome() {
        LinearLayout home = new LinearLayout(this);
        home.setOrientation(LinearLayout.VERTICAL);
        home.setPadding(ui.sdp(18), ui.sdp(10), ui.sdp(18), ui.sdp(12));

        // header: the title in the game's own face with its by-line on the left, storage and memory on the right
        LinearLayout header = new LinearLayout(this);
        header.setOrientation(LinearLayout.HORIZONTAL);
        header.setGravity(Gravity.CENTER_VERTICAL);
        // a 16:9 phone has about 600 dp for the whole row: a smaller title keeps the RAM badge on screen
        DisplayMetrics metrics = getResources().getDisplayMetrics();
        float rowDp = Math.max(metrics.widthPixels, metrics.heightPixels) / metrics.density - 36f * ui.scale;
        LinearLayout titles = new LinearLayout(this);
        titles.setOrientation(LinearLayout.VERTICAL);
        titles.addView(ui.title(LauncherText.TITLE, rowDp < 720f ? 22f : 25f));
        TextView byline = ui.line(LauncherText.BYLINE, 11f, 0xFFB4BCC4, false);
        byline.setLetterSpacing(0.04f);
        byline.setPadding(ui.dp(2), 0, 0, 0);
        titles.addView(byline);
        header.addView(titles, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        headerStorage = ui.pill("STORAGE", LauncherUi.TEXT_DIM, LauncherUi.CARD, LauncherUi.BORDER);
        header.addView(headerStorage);
        header.addView(ui.gap(ui.sdp(6), true));
        headerMemory = ui.pill("RAM", LauncherUi.TEXT_DIM, LauncherUi.CARD, LauncherUi.BORDER);
        header.addView(headerMemory);
        home.addView(header, ui.matchWrap());
        home.addView(ui.gap(ui.sdp(10), false));

        // middle: the hero on the left, two cards on the right
        LinearLayout middle = new LinearLayout(this);
        middle.setOrientation(LinearLayout.HORIZONTAL);
        middle.addView(buildHero(), ui.weight(64f, true));
        middle.addView(ui.gap(ui.sdp(12), true));
        LinearLayout side = new LinearLayout(this);
        side.setOrientation(LinearLayout.VERTICAL);
        modsStat = ui.line("", 11.5f, LauncherUi.TEXT_DIM, false);
        dyomStat = ui.line("", 11.5f, LauncherUi.TEXT_DIM, false);
        // the two ways into the settings: MODS (packs and CLEO) and SETTINGS (folder, game, everything else)
        side.addView(buildSideCard(R.drawable.card_mods, LauncherText.CARD_MODS, modsStat,
                v -> openSettings(TAB_MODS)), ui.weight(1f, false));
        side.addView(ui.gap(ui.sdp(12), false));
        side.addView(buildSideCard(R.drawable.card_dyom, LauncherText.CARD_SETTINGS, dyomStat,
                v -> openSettings(TAB_GENERAL)), ui.weight(1f, false));
        middle.addView(side, ui.weight(36f, true));
        home.addView(middle, ui.weight(1f, false));
        home.addView(ui.gap(ui.sdp(12), false));

        // bottom bar: the build and a status on the left, PLAY alone on the right
        LinearLayout bar = new LinearLayout(this);
        bar.setOrientation(LinearLayout.HORIZONTAL);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        LinearLayout info = new LinearLayout(this);
        info.setOrientation(LinearLayout.VERTICAL);
        footerVersion = ui.line("", 12f, LauncherUi.TEXT, true);
        footerStatus = ui.line("", 11f, LauncherUi.TEXT_FAINT, false);
        footerStatus.setPadding(0, ui.sdp(3), 0, 0);
        info.addView(footerVersion);
        info.addView(footerStatus);
        bar.addView(info, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        // community and support: two quiet dark pills, PLAY stays the one amber button
        LinearLayout telegram = ui.iconPill(new LauncherUi.TelegramIcon(), "Telegram", LauncherUi.BORDER);
        telegram.setOnClickListener(v -> openCommunity());
        bar.addView(telegram, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ui.sdp(40)));
        bar.addView(ui.gap(ui.sdp(8), true));
        // Phase 7E: the YouTube channel, between them; on a narrow screen (a 640 dp landscape phone) the icon alone,
        // so the build and status keep their room beside the three pills and PLAY
        boolean narrow = getResources().getConfiguration().screenWidthDp < 760;
        LinearLayout youtube = narrow
                ? ui.iconOnlyPill(new LauncherUi.YoutubeIcon(), "YouTube", LauncherUi.BORDER)
                : ui.iconPill(new LauncherUi.YoutubeIcon(), "YouTube", LauncherUi.BORDER);
        youtube.setOnClickListener(v -> openYoutube());
        bar.addView(youtube, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ui.sdp(40)));
        bar.addView(ui.gap(ui.sdp(8), true));
        LinearLayout donate = ui.iconPill(new LauncherUi.DonateIcon(), "Donate Me", LauncherUi.BORDER);
        donate.setOnClickListener(v -> showQrisDialog());
        bar.addView(donate, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ui.sdp(40)));
        bar.addView(ui.gap(ui.sdp(14), true));
        playButton = ui.button("PLAY", LauncherUi.BUTTON_PRIMARY);
        playButton.setTextSize(16f * ui.scale);
        playButton.setLetterSpacing(0.22f);
        playButton.setMinWidth(ui.sdp(narrow ? 150 : 170));
        playButton.setOnClickListener(v -> startGame());
        bar.addView(playButton, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ui.sdp(48)));
        home.addView(bar, ui.matchWrap());
        return home;
    }

    /** The hero card: Wisma 46 and Patung Sudirman taking turns, whole on their black, under a corner scrim. */
    private View buildHero() {
        FrameLayout hero = new FrameLayout(this);
        hero.setBackground(LauncherUi.round(LauncherUi.WELL, ui.sdp(14), LauncherUi.BORDER, Math.max(1, ui.dp(1))));
        hero.setClipToOutline(true);
        heroA = ui.art(R.drawable.hero_gtaind);
        heroB = ui.art(R.drawable.hero_alt_sudirman);
        heroB.setAlpha(0f);
        int match = ViewGroup.LayoutParams.MATCH_PARENT;
        hero.addView(heroA, ui.frame(match, match, Gravity.CENTER));
        hero.addView(heroB, ui.frame(match, match, Gravity.CENTER));
        hero.addView(ui.scrim(true), ui.frame(match, match, Gravity.BOTTOM));

        LinearLayout text = new LinearLayout(this);
        text.setOrientation(LinearLayout.VERTICAL);
        text.setPadding(ui.sdp(18), 0, ui.sdp(18), ui.sdp(16));
        heroStatus = ui.pill("CHECKING", LauncherUi.TEXT_DIM, 0xCC0A0C0F, LauncherUi.BORDER);
        heroStatus.setOnClickListener(v -> fixSetup());
        LinearLayout chipRow = new LinearLayout(this);
        chipRow.addView(heroStatus);
        text.addView(chipRow);
        hero.addView(text, ui.frame(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT,
                Gravity.BOTTOM | Gravity.START));
        return hero;
    }

    private View buildSideCard(int art, String title, TextView stat, View.OnClickListener click) {
        FrameLayout card = new FrameLayout(this);
        card.setBackground(LauncherUi.round(LauncherUi.WELL, ui.sdp(12), LauncherUi.BORDER, Math.max(1, ui.dp(1))));
        card.setClipToOutline(true);
        int match = ViewGroup.LayoutParams.MATCH_PARENT;
        card.addView(ui.art(art), ui.frame(match, match, Gravity.CENTER));
        card.addView(ui.scrim(false), ui.frame(match, match, Gravity.BOTTOM));
        LinearLayout text = new LinearLayout(this);
        text.setOrientation(LinearLayout.VERTICAL);
        text.setPadding(ui.sdp(12), 0, ui.sdp(12), ui.sdp(10));
        LinearLayout titleRow = new LinearLayout(this);
        titleRow.setGravity(Gravity.CENTER_VERTICAL);
        TextView name = ui.line(title, 13.5f, LauncherUi.TEXT, true);
        name.setLetterSpacing(0.06f);
        name.setShadowLayer(ui.dp(4), 0, 0, 0xFF000000);
        titleRow.addView(name, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        titleRow.addView(ui.text("›", 18f, LauncherUi.AMBER, true));
        text.addView(titleRow, ui.matchWrap());
        stat.setPadding(0, ui.sdp(4), 0, 0);
        stat.setShadowLayer(ui.dp(4), 0, 0, 0xFF000000);
        text.addView(stat, ui.matchWrap());
        card.addView(text, ui.frame(match, ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.BOTTOM));
        card.setClickable(true);
        card.setForeground(getDrawable(android.R.drawable.list_selector_background));
        card.setOnClickListener(click);
        return card;
    }

    private void crossFadeHero() {
        if (heroA == null || heroB == null || settingsShown)
            return;
        heroAShown = !heroAShown;
        heroA.animate().alpha(heroAShown ? 1f : 0f).setDuration(1200).start();
        heroB.animate().alpha(heroAShown ? 0f : 1f).setDuration(1200).start();
    }

    // ---- settings -----------------------------------------------------------

    private View buildSettings() {
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(ui.sdp(18), ui.sdp(10), ui.sdp(18), ui.sdp(12));

        // top bar
        LinearLayout top = new LinearLayout(this);
        top.setGravity(Gravity.CENTER_VERTICAL);
        View mark = new View(this);
        mark.setBackground(LauncherUi.round(LauncherUi.CRIMSON, ui.sdp(2), 0, 0));
        top.addView(mark, new LinearLayout.LayoutParams(ui.sdp(4), ui.sdp(20)));
        top.addView(ui.gap(ui.sdp(9), true));
        top.addView(ui.title(LauncherText.TITLE, 19f));
        TextView crumb = ui.line("  /  SETTINGS", 15f, LauncherUi.AMBER, true);
        crumb.setLetterSpacing(0.06f);
        top.addView(crumb);
        top.addView(new View(this), new LinearLayout.LayoutParams(0, 1, 1f));
        TextView back = ui.button("‹  BACK", LauncherUi.BUTTON_SECONDARY);
        back.setOnClickListener(v -> leaveSettings());
        top.addView(back, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ui.sdp(36)));
        root.addView(top, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ui.sdp(40)));
        root.addView(ui.gap(ui.sdp(10), false));

        // sidebar and pane
        LinearLayout middle = new LinearLayout(this);
        middle.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout sidebar = new LinearLayout(this);
        sidebar.setOrientation(LinearLayout.VERTICAL);
        sidebar.setBackground(ui.cardBackground());
        sidebar.setPadding(0, ui.sdp(8), 0, ui.sdp(8));
        for (int i = 0; i < TAB_NAMES.length; i++) {
            final int tab = i;
            LinearLayout item = new LinearLayout(this);
            item.setGravity(Gravity.CENTER_VERTICAL);
            View indicator = new View(this);
            item.addView(indicator, new LinearLayout.LayoutParams(ui.sdp(3), ui.sdp(22)));
            TextView label = ui.caps(TAB_NAMES[i], 12f, LauncherUi.TEXT_DIM);
            label.setPadding(ui.sdp(13), 0, ui.sdp(8), 0);
            item.addView(label, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
            item.setClickable(true);
            item.setOnClickListener(v -> showTab(tab));
            tabLabels[i] = label;
            tabMarks[i] = indicator;
            sidebar.addView(item, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f));
        }
        middle.addView(sidebar, ui.weight(22f, true));
        middle.addView(ui.gap(ui.sdp(12), true));

        paneScroll = new ScrollView(this);
        paneScroll.setFillViewport(false);
        paneScroll.setVerticalScrollBarEnabled(true);
        FrameLayout panes = new FrameLayout(this);
        tabPanes[TAB_GENERAL] = buildGeneral();
        tabPanes[TAB_GRAPHICS] = buildGraphics();
        tabPanes[TAB_MODS] = buildMods();
        tabPanes[TAB_CONTROLS] = buildControls();
        tabPanes[TAB_ABOUT] = buildAbout();
        for (View pane : tabPanes)
            panes.addView(pane, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.WRAP_CONTENT));
        paneScroll.addView(panes, new ScrollView.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT));
        middle.addView(paneScroll, ui.weight(78f, true));
        root.addView(middle, ui.weight(1f, false));
        root.addView(ui.gap(ui.sdp(10), false));

        // bottom bar
        LinearLayout bar = new LinearLayout(this);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        TextView restore = ui.button("RESTORE DEFAULTS", LauncherUi.BUTTON_DANGER);
        restore.setOnClickListener(v -> restoreDefaults());
        bar.addView(restore, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ui.sdp(40)));
        bar.addView(new View(this), new LinearLayout.LayoutParams(0, 1, 1f));
        TextView cancel = ui.button("CANCEL", LauncherUi.BUTTON_SECONDARY);
        cancel.setOnClickListener(v -> cancelSettings());
        bar.addView(cancel, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ui.sdp(40)));
        bar.addView(ui.gap(ui.sdp(10), true));
        TextView apply = ui.button("APPLY & SAVE", LauncherUi.BUTTON_PRIMARY);
        apply.setMinWidth(ui.sdp(150));
        apply.setOnClickListener(v -> applySettings(true));
        bar.addView(apply, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ui.sdp(40)));
        root.addView(bar, ui.matchWrap());

        loadControls();
        showTab(TAB_GENERAL);
        return root;
    }

    private LinearLayout pane() {
        LinearLayout pane = new LinearLayout(this);
        pane.setOrientation(LinearLayout.VERTICAL);
        return pane;
    }

    private void addCard(LinearLayout pane, View card) {
        LinearLayout.LayoutParams p = ui.matchWrap();
        p.bottomMargin = ui.sdp(10);
        pane.addView(card, p);
    }

    private LinearLayout buttonRow(TextView... buttons) {
        LinearLayout row = new LinearLayout(this);
        row.setPadding(0, ui.sdp(8), 0, ui.sdp(2));
        for (int i = 0; i < buttons.length; i++) {
            LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(0, ui.sdp(38), 1f);
            if (i > 0)
                p.leftMargin = ui.sdp(8);
            row.addView(buttons[i], p);
        }
        return row;
    }

    private EditText field(String value, String hint, int inputType) {
        EditText e = new EditText(this);
        e.setSingleLine(true);
        e.setInputType(inputType);
        e.setText(value);
        e.setHint(hint);
        e.setTextSize(13.5f * ui.scale);
        e.setTextColor(LauncherUi.TEXT);
        e.setHintTextColor(LauncherUi.TEXT_FAINT);
        e.setBackground(LauncherUi.round(0xFF0F1216, ui.sdp(8), LauncherUi.BORDER, Math.max(1, ui.dp(1))));
        e.setPadding(ui.sdp(10), ui.sdp(8), ui.sdp(10), ui.sdp(8));
        return e;
    }

    private View buildGeneral() {
        LinearLayout pane = pane();

        LinearLayout folder = ui.card();
        ui.cardTitle(folder, "GAME FOLDER", "The folder with your own GTA Extreme Indonesia v7.1 files "
                + "(models/, data/, CLEO/, modloader/). The APK ships no game files.");
        dirField = field(prefs.getString(LauncherSettings.KEY_DIR, LauncherSettings.DEFAULT_DIR),
                LauncherSettings.DEFAULT_DIR, InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI);
        LinearLayout.LayoutParams fp = ui.matchWrap();
        fp.topMargin = ui.sdp(8);
        folder.addView(dirField, fp);
        TextView choose = ui.button("CHOOSE FOLDER", LauncherUi.BUTTON_SECONDARY);
        choose.setOnClickListener(v -> showFolderPicker());
        TextView find = ui.button("FIND AUTOMATICALLY", LauncherUi.BUTTON_SECONDARY);
        find.setOnClickListener(v -> {
            if (!autoDetectGameFolder())
                Toast.makeText(this, "No game folder found. Tap Choose folder and pick the folder that contains "
                        + "models/ and data/.", Toast.LENGTH_LONG).show();
            updateStatus();
        });
        accessButton = ui.button("GRANT STORAGE ACCESS", LauncherUi.BUTTON_PRIMARY);
        accessButton.setOnClickListener(v -> requestStorageAccess());
        folder.addView(buttonRow(choose, find, accessButton), ui.matchWrap());
        folder.addView(ui.divider());
        folder.addView(ui.caps("CHECKLIST", 10.5f, LauncherUi.TEXT_FAINT));
        checklist = new LinearLayout(this);
        checklist.setOrientation(LinearLayout.VERTICAL);
        checklist.setPadding(0, ui.sdp(4), 0, 0);
        folder.addView(checklist, ui.matchWrap());
        TextView recheck = ui.button("RECHECK FILES", LauncherUi.BUTTON_GHOST);
        recheck.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
        recheck.setPadding(0, 0, 0, 0);
        recheck.setOnClickListener(v -> updateStatus());
        folder.addView(recheck, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ui.sdp(30)));
        addCard(pane, folder);

        LinearLayout game = ui.card();
        ui.cardTitle(game, "IN GAME", null);
        fpsSwitch = ui.toggle(true);
        game.addView(ui.switchRow("Show FPS counter", "A small counter in the top-left corner.", fpsSwitch));
        soundSwitch = ui.toggle(true);
        game.addView(ui.switchRow("Sound", "Turn off only if the game freezes while a cutscene or the radio "
                + "loads: the audio engine then runs silently.", soundSwitch));
        addCard(pane, game);

        LinearLayout music = ui.card();
        ui.cardTitle(music, "MUSIC & LOG", "MP3, OGG or WAV for the User Track Player radio, copied to "
                + "<game folder>/user/User Tracks. The log is port.log, for reports.");
        TextView addMusic = ui.button("ADD MUSIC", LauncherUi.BUTTON_SECONDARY);
        addMusic.setOnClickListener(v -> addMusic());
        TextView musicFolder = ui.button("MUSIC FOLDER", LauncherUi.BUTTON_SECONDARY);
        musicFolder.setOnClickListener(v -> showMusicFolder());
        TextView log = ui.button("COPY LOG", LauncherUi.BUTTON_SECONDARY);
        log.setOnClickListener(v -> copyLog());
        TextView send = ui.button("KIRIM LOG", LauncherUi.BUTTON_SECONDARY);
        send.setOnClickListener(v -> sendLog());
        music.addView(buttonRow(addMusic, musicFolder, log, send), ui.matchWrap());
        addCard(pane, music);

        // co-op: experimental, folded away
        LinearLayout coop = ui.card();
        coopToggle = ui.line("▸  CO-OP (EXPERIMENTAL, PRIVATE)", 11.5f, LauncherUi.AMBER, true);
        coopToggle.setLetterSpacing(0.12f);
        coopToggle.setPadding(0, ui.sdp(4), 0, ui.sdp(4));
        coopToggle.setOnClickListener(v -> setCoopOpen(coopBody.getVisibility() != View.VISIBLE));
        coop.addView(coopToggle, ui.matchWrap());
        coopBody = new LinearLayout(this);
        coopBody.setOrientation(LinearLayout.VERTICAL);
        TextView coopNote = ui.text("Two players, freeroam. Same Wi-Fi or a hotspot: one phone hosts and the other "
                + "joins the address shown in the host's overlay. Online modes meet on a free public relay with the "
                + "same room code on both phones. Both need this build and their own game files; missions and the "
                + "story stay local to each phone.", 11f, LauncherUi.TEXT_FAINT, false);
        coopNote.setPadding(0, ui.sdp(4), 0, ui.sdp(6));
        coopBody.addView(coopNote);
        coopModeSpinner = new Spinner(this);
        ArrayAdapter<String> coopAdapter = new ArrayAdapter<String>(this, android.R.layout.simple_spinner_item,
                new String[]{"Off", "Host (same Wi-Fi)", "Join (same Wi-Fi)", "Host (online room)",
                        "Join (online room)"});
        coopAdapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        coopModeSpinner.setAdapter(coopAdapter);
        coopModeSpinner.setBackground(LauncherUi.round(0xFF0F1216, ui.sdp(8), LauncherUi.BORDER,
                Math.max(1, ui.dp(1))));
        coopBody.addView(coopModeSpinner, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ui.sdp(40)));
        coopNameField = field("", "Your name in chat", InputType.TYPE_CLASS_TEXT);
        coopAddrField = field("", "Host IP or name, e.g. 192.168.1.5",
                InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI);
        coopPortField = field("", "7777", InputType.TYPE_CLASS_NUMBER);
        coopRoomField = field("", "Room code for online play (both phones)", InputType.TYPE_CLASS_TEXT);
        for (EditText e : new EditText[]{coopNameField, coopAddrField, coopPortField, coopRoomField}) {
            LinearLayout.LayoutParams p = ui.matchWrap();
            p.topMargin = ui.sdp(6);
            coopBody.addView(e, p);
        }
        coop.addView(coopBody, ui.matchWrap());
        addCard(pane, coop);
        setCoopOpen(false);
        return pane;
    }

    private void setCoopOpen(boolean open) {
        coopBody.setVisibility(open ? View.VISIBLE : View.GONE);
        coopToggle.setText((open ? "▾" : "▸") + "  CO-OP (EXPERIMENTAL, PRIVATE)");
    }

    private View buildGraphics() {
        LinearLayout pane = pane();

        LinearLayout memory = ui.card();
        ui.cardTitle(memory, "STREAMING MEMORY", null);
        TextView ram = ui.text("", 12f, LauncherUi.TEXT_DIM, false);
        ram.setText(memoryLine());
        ram.setPadding(0, ui.sdp(4), 0, ui.sdp(8));
        memory.addView(ram);
        streamingMeter = new LauncherUi.Meter(this);
        memory.addView(streamingMeter, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ui.sdp(8)));
        streamingChips = new LauncherUi.Chips(ui);
        streamingChips.onChange = this::paintStreaming;
        memory.addView(streamingChips.view, ui.matchWrap());
        streamingNote = ui.text("", 11f, LauncherUi.TEXT_FAINT, false);
        streamingNote.setPadding(0, ui.sdp(4), 0, 0);
        memory.addView(streamingNote);
        addCard(pane, memory);

        LinearLayout perf = ui.card();
        ui.cardTitle(perf, "PERFORMANCE PRESET", "Sets every option below at once; change any of them after.");
        gfxPresetChips = new LauncherUi.Chips(ui);
        gfxPresetChips.add("KENTANG (FPS)", "low-end, 40+ fps", LauncherSettings.GFX_POTATO);
        gfxPresetChips.add("SEIMBANG", "default", LauncherSettings.GFX_BALANCED);
        gfxPresetChips.add("TINGGI", "PC look", LauncherSettings.GFX_HIGH);
        gfxPresetChips.onChange = () -> applyGraphicsPreset((String) gfxPresetChips.value());
        perf.addView(gfxPresetChips.view, ui.matchWrap());
        gfxPresetNote = ui.text("", 11f, LauncherUi.TEXT_FAINT, false);
        gfxPresetNote.setPadding(0, ui.sdp(4), 0, 0);
        perf.addView(gfxPresetNote);
        addCard(pane, perf);

        LinearLayout display = ui.card();
        ui.cardTitle(display, "RESOLUTION SCALE", null);
        resolutionChips = new LauncherUi.Chips(ui);
        resolutionChips.onChange = () -> {
            paintResolution();
            graphicsChanged();
        };
        display.addView(resolutionChips.view, ui.matchWrap());
        resolutionNote = ui.text("", 11f, LauncherUi.TEXT_FAINT, false);
        resolutionNote.setPadding(0, ui.sdp(4), 0, 0);
        display.addView(resolutionNote);
        display.addView(ui.divider());
        display.addView(ui.caps("SHADOWS", 10.5f, LauncherUi.TEXT_FAINT));
        shadowChips = new LauncherUi.Chips(ui);
        shadowChips.add("LOW", "default", "low");
        shadowChips.add("OFF", "most fps", "off");
        shadowChips.add("HIGH", "PC path", "high");
        shadowChips.onChange = this::graphicsChanged;
        display.addView(shadowChips.view, ui.matchWrap());
        // Phase 7H: one draw distance for every preset (perf_tuning.cpp's NATIVE_DRAW_DIST_PERCENT): the chips are
        // kept, unshown, so the presets still compare their knobs, and only the note is on screen
        display.addView(ui.caps("DRAW DISTANCE", 10.5f, LauncherUi.TEXT_FAINT));
        drawDistChips = new LauncherUi.Chips(ui);
        drawDistChips.add("55%", "FPS", 55);
        drawDistChips.add("80%", "Sedang", 80);
        drawDistChips.add("100%", "PC", 100);
        drawDistChips.add("125%", "Jauh", 125);
        drawDistChips.onChange = this::graphicsChanged;
        TextView drawDistNote = ui.text(LauncherSettings.DRAW_DIST_NOTE, 11f, LauncherUi.TEXT_FAINT, false);
        drawDistNote.setPadding(0, ui.sdp(4), 0, ui.sdp(4));
        display.addView(drawDistNote);
        display.addView(ui.caps("TEXTURE CAP", 10.5f, LauncherUi.TEXT_FAINT));
        texCapChips = new LauncherUi.Chips(ui);
        texCapChips.add("256", "Mali / 2 GB", 256);
        texCapChips.add("512", "less VRAM", 512);
        texCapChips.add("FULL", "default", 0);
        texCapChips.onChange = this::graphicsChanged;
        display.addView(texCapChips.view, ui.matchWrap());
        display.addView(ui.caps("TRAFFIC", 10.5f, LauncherUi.TEXT_FAINT));
        trafficChips = new LauncherUi.Chips(ui);
        trafficChips.add("LOW", "8 cars, 12 peds", "low");
        trafficChips.add("NORMAL", "default", "normal");
        trafficChips.onChange = this::graphicsChanged;
        display.addView(trafficChips.view, ui.matchWrap());
        // Phase 7E: the radar and the touch controls as PC has them, or as the mobile edition (radar top left)
        display.addView(ui.caps("HUD", 10.5f, LauncherUi.TEXT_FAINT));
        hudStyleChips = new LauncherUi.Chips(ui);
        hudStyleChips.add("HUD PC Ori", "radar bottom left", LauncherSettings.HUD_PC);
        hudStyleChips.add("HUD Android", "radar top left", LauncherSettings.HUD_ANDROID);
        display.addView(hudStyleChips.view, ui.matchWrap());
        radarRow = ui.slider(display, "Ukuran Peta", RadarScale.MIN_PERCENT, RadarScale.MAX_PERCENT,
                RadarScale.STEP_PERCENT, RadarScale.DEFAULT_PERCENT);
        display.addView(ui.divider());
        postFxSwitch = ui.toggle(false);
        display.addView(ui.switchRow("Post-FX", "Heat haze, radiosity, grain, SpeedFX and MSAA: full-screen "
                + "passes a weak GPU pays for every frame (off, the colour grade is still drawn, cheaply).",
                postFxSwitch));
        plantsSwitch = ui.toggle(true);
        display.addView(ui.switchRow("Grass", "The ground plants (CPlantMgr).", plantsSwitch));
        reflectionsSwitch = ui.toggle(true);
        display.addView(ui.switchRow("Reflections", "Wet-road light reflections and the car paint's environment "
                + "map.", reflectionsSwitch));
        for (Switch t : new Switch[]{postFxSwitch, plantsSwitch, reflectionsSwitch})
            t.setOnCheckedChangeListener((b, on) -> graphicsChanged());
        display.addView(ui.divider());
        fullscreenSwitch = ui.toggle(true);
        display.addView(ui.switchRow("Fullscreen (use the notch area)", null, fullscreenSwitch));
        widescreenSwitch = ui.toggle(true);
        display.addView(ui.switchRow("Widescreen fix", "Hor+ field of view and an unstretched HUD on 19.5:9 and "
                + "20:9 screens (GTASA_widescreen_fix.ini).", widescreenSwitch));
        imfxSwitch = ui.toggle(true);
        display.addView(ui.switchRow("IMFX effects", "The sun's lens flare, moon phases, round coronas and rain "
                + "drops on the screen (imfx/).", imfxSwitch));
        imfxSwitch.setOnCheckedChangeListener((b, on) -> graphicsChanged());
        display.addView(ui.divider());
        display.addView(ui.caps("ADRENO DIAGNOSTICS", 10.5f, LauncherUi.TEXT_FAINT));
        atcSwitch = ui.toggle(true);
        display.addView(ui.switchRow("ATC texture conversion", "Adreno's DXT-to-ATC path. Off decodes textures to "
                + "RGBA instead (more memory): an A/B test for see-through cars.", atcSwitch));
        resyncSwitch = ui.toggle(true);
        display.addView(ui.switchRow("Render state resync", "Re-sends depth and blend state before vehicles, poles "
                + "and trees are drawn.", resyncSwitch));
        TextView driver = ui.text("Renderer: OpenGL ES 2 (system driver). Vulkan is not compiled in.", 11f,
                LauncherUi.TEXT_FAINT, false);
        driver.setPadding(0, ui.sdp(6), 0, 0);
        display.addView(driver);
        addCard(pane, display);
        return pane;
    }

    private View buildMods() {
        LinearLayout pane = pane();
        LinearLayout packs = ui.card();
        ui.cardTitle(packs, "MODLOADER PACKS", "Each switch is a folder in modloader/. Saved to modloader.ini "
                + "with APPLY & SAVE; every other line of the file is kept.");
        modList = new LinearLayout(this);
        modList.setOrientation(LinearLayout.VERTICAL);
        modList.setPadding(0, ui.sdp(4), 0, 0);
        packs.addView(modList, ui.matchWrap());
        addCard(pane, packs);

        LinearLayout engine = ui.card();
        ui.cardTitle(engine, "NATIVE ENGINE MODS", "GTA Extreme Indonesia's .asi mods, built into the engine.");
        radarRectSwitch = ui.toggle(true);
        engine.addView(ui.switchRow("Rectangular radar", "The square minimap of radarrect.asi.", radarRectSwitch));
        driverViewSwitch = ui.toggle(true);
        engine.addView(ui.switchRow("Driver view (1st person)", "One more step of the camera button in a car; "
                + "drag to look around.", driverViewSwitch));
        missionRetrySwitch = ui.toggle(false);
        engine.addView(ui.switchRow("Mission retry popup", "Offers to restart a failed story mission (never "
                + "the intro or DYOM). Off keeps free roam and CLEO uninterrupted.", missionRetrySwitch));
        engine.addView(ui.divider());
        ui.cardTitle(engine, "Patch PC Bawaan Aktif", "SilentPatch • Widescreen Fix + Hor+ • Flickr Fix (12K) • "
                + "Limit Adjuster • High-FPS Physics Guard. Sesuai pengaturan • IMFX, RadarRect, DriverView.");
        addCard(pane, engine);
        return pane;
    }

    private View buildControls() {
        LinearLayout pane = pane();
        LinearLayout touch = ui.card();
        ui.cardTitle(touch, "TOUCH CONTROLS", "The game's own menus and map are always touched directly: tap "
                + "an entry, drag a slider, drag or pinch the map.");
        controlsSwitch = ui.toggle(true);
        touch.addView(ui.switchRow("On-screen controls", "The pad in play. Off for a paired controller.",
                controlsSwitch));
        toolbarSwitch = ui.toggle(true);
        toolbarNote = ui.text("", 11f, LauncherUi.TEXT_FAINT, false);
        touch.addView(ui.switchRow("Gameplay mod toolbar", "The left dock's CLEO menu and KEY panel (DYOM's keys).",
                toolbarSwitch));
        toolbarNote.setPadding(0, 0, 0, ui.sdp(4));
        touch.addView(toolbarNote);
        keyboardButtonSwitch = ui.toggle(true);
        touch.addView(ui.switchRow("Tombol Keyboard / DYOM", "The dock's keyboard button (DYOM's keys). Off hides "
                + "it alone: the eye, CLEO and cheats stay.", keyboardButtonSwitch));
        touch.addView(ui.caps("MODE KEYBOARD", 11, LauncherUi.TEXT_FAINT));
        kbModeChips = new LauncherUi.Chips(ui);
        kbModeChips.add("RINGKAS", "DYOM's keys", ModToolbar.KB_COMPACT);
        kbModeChips.add("QWERTY", "full keyboard", ModToolbar.KB_QWERTY);
        kbModeChips.add("NUM/FN", "F1-F12, numpad", ModToolbar.KB_EXT);
        touch.addView(kbModeChips.view, ui.matchWrap());
        touch.addView(ui.divider());
        touch.addView(ui.caps("GAYA KONTROL", 11, LauncherUi.TEXT_FAINT));
        style = new LauncherUi.Chips(ui);
        style.add("GTA Mobile", null, LauncherSettings.MOBILE);
        style.add("Classic PS Pad", null, LauncherSettings.CLASSIC);
        touch.addView(style.view, ui.matchWrap());
        touch.addView(ui.caps("SETIR KENDARAAN", 11, LauncherUi.TEXT_FAINT));
        steering = new LauncherUi.Chips(ui);
        steering.add("Analog", null, LauncherSettings.ANALOG);
        steering.add("Tombol Kiri/Kanan", null, LauncherSettings.BUTTONS);
        touch.addView(steering.view, ui.matchWrap());
        TextView edit = ui.button("ATUR POSISI TOMBOL", LauncherUi.BUTTON_SECONDARY);
        edit.setOnClickListener(v -> startActivity(new Intent(this, HudEditorActivity.class)
                .putExtra("mobile", LauncherSettings.MOBILE.equals(style.value()))
                .putExtra("buttons", LauncherSettings.BUTTONS.equals(steering.value()))
                .putExtra("android", LauncherSettings.HUD_ANDROID.equals(selectedHudStyle()))
                .putExtra("scale", scaleRow.get() / 100f)
                .putExtra("keyboard", keyboardButtonSwitch.isChecked())
                .putExtra("toolbar", toolbarSwitch.isChecked())));
        touch.addView(edit, ui.matchWrap());
        gamepadSwitch = ui.toggle(true);
        touch.addView(ui.switchRow("Auto-hide with gamepad", "A connected controller hides the touch buttons; "
                + "tap the screen to bring them back.", gamepadSwitch));
        touch.addView(ui.divider());
        scaleRow = ui.slider(touch, "Button size", 70, 140, 100);
        opacityRow = ui.slider(touch, "Opacity", 20, 100, 55);
        addCard(pane, touch);

        LinearLayout camera = ui.card();
        ui.cardTitle(camera, "CAMERA", null);
        lookRow = ui.slider(camera, "Look sensitivity", 30, 250, 100);
        invertXSwitch = ui.toggle(false);
        camera.addView(ui.switchRow("Invert look left / right", null, invertXSwitch));
        invertYSwitch = ui.toggle(false);
        camera.addView(ui.switchRow("Invert look up / down", null, invertYSwitch));
        autoAimSwitch = ui.toggle(true);
        camera.addView(ui.switchRowWithState("Auto Aim", "Aiming locks onto the nearest target, as a pad's aim does; "
                + "drag the camera to let go. Also in the game: PENGATURAN LAUNCHER.", autoAimSwitch));
        addCard(pane, camera);
        return pane;
    }

    private View buildAbout() {
        LinearLayout pane = pane();
        FrameLayout banner = new FrameLayout(this);
        banner.setBackground(LauncherUi.round(LauncherUi.WELL, ui.sdp(12), LauncherUi.BORDER, Math.max(1, ui.dp(1))));
        banner.setClipToOutline(true);
        int match = ViewGroup.LayoutParams.MATCH_PARENT;
        banner.addView(ui.art(R.drawable.hero_alt_sudirman), ui.frame(match, match, Gravity.CENTER));
        LinearLayout.LayoutParams bp = new LinearLayout.LayoutParams(match, ui.sdp(150));
        bp.bottomMargin = ui.sdp(10);
        pane.addView(banner, bp);

        LinearLayout port = ui.card();
        ui.cardTitle(port, "GTA EXTREME INDONESIA — NATIVE ANDROID", null);
        TextView body = ui.text("Version " + installedVersion() + ". Your own copy of GTA San Andreas PC v1.0 with "
                + "GTA Extreme Indonesia v7.1, running natively on ARM64 and ARMv7 with the PC engine: CLEO scripts, "
                + "ModLoader packs, DYOM and the v7.1 .asi mods ported into the engine. The APK contains no game "
                + "files.", 12.5f, LauncherUi.TEXT_DIM, false);
        body.setPadding(0, ui.sdp(6), 0, 0);
        body.setLineSpacing(ui.sdp(2), 1f);
        port.addView(body);
        addCard(pane, port);

        LinearLayout license = ui.card();
        ui.cardTitle(license, "LICENSE", null);
        TextView gpl = ui.text("This program is free software under the GNU General Public License v3.0 "
                + "(see LICENSE in its source). It comes with no warranty. Grand Theft Auto and San Andreas are "
                + "trademarks of Take-Two Interactive; this project is not affiliated with them.", 12f,
                LauncherUi.TEXT_DIM, false);
        gpl.setPadding(0, ui.sdp(6), 0, 0);
        gpl.setLineSpacing(ui.sdp(2), 1f);
        license.addView(gpl);
        addCard(pane, license);

        LinearLayout credits = ui.card();
        ui.cardTitle(credits, "CREDITS", null);
        String[][] rows = LauncherText.CREDITS;
        for (String[] row : rows) {
            LinearLayout line = new LinearLayout(this);
            line.setOrientation(LinearLayout.VERTICAL);
            line.setPadding(0, ui.sdp(7), 0, 0);
            line.addView(ui.text(row[0], 13f, LauncherUi.TEXT, true));
            TextView what = ui.text(row[1], 11.5f, LauncherUi.TEXT_FAINT, false);
            what.setPadding(0, ui.sdp(2), 0, 0);
            line.addView(what);
            credits.addView(line);
        }
        addCard(pane, credits);

        LinearLayout community = ui.card();
        ui.cardTitle(community, "COMMUNITY & SUPPORT DEV", null);
        LinearLayout tg = ui.iconButton(new LauncherUi.TelegramIcon(), "Buka Telegram", LauncherUi.TEXT,
                LauncherUi.TELEGRAM_BLUE);
        tg.setOnClickListener(v -> openCommunity());
        community.addView(aboutRow("Komunitas Telegram", "Tanya-tanya, diskusi & lapor bug", tg));
        community.addView(ui.divider());
        LinearLayout yt = ui.iconButton(new LauncherUi.YoutubeIcon(), "Buka YouTube", LauncherUi.TEXT,
                LauncherUi.YOUTUBE_RED);
        yt.setOnClickListener(v -> openYoutube());
        // the channel's handle comes from the vault's link, like the link itself: none of it is in the dex
        String ytUrl = LauncherVault.getYoutubeUrl(this);
        int at = ytUrl != null ? ytUrl.lastIndexOf('@') : -1;
        community.addView(aboutRow(at >= 0 ? "YouTube Channel (" + ytUrl.substring(at) + ")" : "YouTube Channel",
                "Video gameplay, update & tutorial", yt));
        community.addView(ui.divider());
        LinearLayout qris = ui.iconButton(new LauncherUi.DonateIcon(), "Lihat QRIS", LauncherUi.AMBER,
                LauncherUi.AMBER);
        qris.setOnClickListener(v -> showQrisDialog());
        community.addView(aboutRow("Donate Me (QRIS)", "Dukung pengembangan GTA Extreme Indonesia Android", qris));
        community.addView(ui.divider());
        TextView report = ui.button("KIRIM PORT.LOG", LauncherUi.BUTTON_SECONDARY);
        report.setOnClickListener(v -> sendLog());
        community.addView(aboutRow("Lapor Bug ke Developer", "Kirim 512 KB terakhir port.log + info perangkat",
                report));
        // v1.0.1: the update check by hand (the launcher checks by itself at most once in 6 hours)
        community.addView(ui.divider());
        TextView update = ui.button("CEK UPDATE", LauncherUi.BUTTON_SECONDARY);
        update.setOnClickListener(v -> checkForUpdate(true));
        LinearLayout updateRow = aboutRow("Cek Update", "Versi terpasang v" + versionName() + " \u2022 GitHub Releases",
                update);
        community.addView(updateRow);
        updateNote = ui.text("", 11f, LauncherUi.TEXT_FAINT, false);
        updateNote.setPadding(0, ui.sdp(2), 0, 0);
        community.addView(updateNote);
        addCard(pane, community);
        return pane;
    }

    /** An ABOUT row: a title and a note on the left, its button on the right. */
    private LinearLayout aboutRow(String title, String note, View button) {
        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPadding(0, ui.sdp(6), 0, ui.sdp(2));
        LinearLayout texts = new LinearLayout(this);
        texts.setOrientation(LinearLayout.VERTICAL);
        texts.addView(ui.text(title, 13.5f, LauncherUi.TEXT, true));
        TextView n = ui.text(note, 11.5f, LauncherUi.TEXT_FAINT, false);
        n.setPadding(0, ui.sdp(3), ui.sdp(10), 0);
        texts.addView(n);
        row.addView(texts, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        row.addView(button, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ui.sdp(38)));
        return row;
    }

    // ---- community and support ---------------------------------------------

    /** The Telegram group: the link comes from the vault; no browser or Telegram copies it instead. */
    private void openCommunity() {
        String url = LauncherVault.getCommunityUrl(this);
        if (url == null) {
            Toast.makeText(this, "APK tidak resmi / telah dimodifikasi", Toast.LENGTH_LONG).show();
            return;
        }
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url)));
        } catch (ActivityNotFoundException e) {
            ClipboardManager clip = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
            if (clip != null)
                clip.setPrimaryClip(ClipData.newPlainText("Telegram GTA IND", url));
            Toast.makeText(this, "Tidak ada aplikasi untuk membuka link. Link disalin ke clipboard.",
                    Toast.LENGTH_LONG).show();
        }
    }

    /** Phase 7E: the YouTube channel, from the vault like the Telegram link. */
    private void openYoutube() {
        String url = LauncherVault.getYoutubeUrl(this);
        if (url == null) {
            Toast.makeText(this, "APK tidak resmi / telah dimodifikasi", Toast.LENGTH_LONG).show();
            return;
        }
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url)));
        } catch (ActivityNotFoundException e) {
            ClipboardManager clip = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
            if (clip != null)
                clip.setPrimaryClip(ClipData.newPlainText("YouTube GTA IND", url));
            Toast.makeText(this, "Tidak ada aplikasi untuk membuka link. Link disalin ke clipboard.",
                    Toast.LENGTH_LONG).show();
        }
    }

    /**
     * Donate Me: the QRIS card on a white rounded panel on the left (about 68% of the screen's height, never cut),
     * a title, a note and Simpan QRIS / Tutup on the right. Fits a 1280x720 to 2400x1080 landscape screen whole.
     */
    private void showQrisDialog() {
        final byte[] qris = LauncherVault.getDonateQris(this);
        if (qris == null) {
            Toast.makeText(this, "Verifikasi APK gagal — gunakan APK resmi", Toast.LENGTH_LONG).show();
            return;
        }
        android.graphics.Bitmap bitmap = android.graphics.BitmapFactory.decodeByteArray(qris, 0, qris.length);
        if (bitmap == null) {
            Toast.makeText(this, "Verifikasi APK gagal — gunakan APK resmi", Toast.LENGTH_LONG).show();
            return;
        }
        dismissDialog();
        int[] box = qrisLayout(nativeWidth, nativeHeight, bitmap.getWidth(), bitmap.getHeight(), ui.sdp(18),
                ui.sdp(260));

        LinearLayout card = new LinearLayout(this);
        card.setOrientation(LinearLayout.HORIZONTAL);
        card.setGravity(Gravity.CENTER_VERTICAL);
        card.setBackground(LauncherUi.round(LauncherUi.CARD, ui.sdp(16), LauncherUi.BORDER, Math.max(1, ui.dp(1))));
        card.setPadding(ui.sdp(18), ui.sdp(18), ui.sdp(18), ui.sdp(18));

        FrameLayout panel = new FrameLayout(this);
        panel.setBackground(LauncherUi.round(0xFFFFFFFF, ui.sdp(12), 0, 0));
        int pad = ui.sdp(8);
        panel.setPadding(pad, pad, pad, pad);
        ImageView image = new ImageView(this);
        image.setScaleType(ImageView.ScaleType.FIT_CENTER);
        image.setImageBitmap(bitmap);
        panel.addView(image, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
        card.addView(panel, new LinearLayout.LayoutParams(box[0] + 2 * pad, box[1] + 2 * pad));

        LinearLayout side = new LinearLayout(this);
        side.setOrientation(LinearLayout.VERTICAL);
        side.setPadding(ui.sdp(20), 0, 0, 0);
        side.addView(ui.text("Donate Me • Support Dev", 18f, LauncherUi.TEXT, true));
        TextView note = ui.text("Scan QRIS atau simpan ke HP untuk bayar lewat GoPay, DANA, OVO, ShopeePay & "
                + "m-Banking.", 12.5f, LauncherUi.TEXT_DIM, false);
        note.setPadding(0, ui.sdp(8), 0, ui.sdp(16));
        note.setLineSpacing(ui.sdp(2), 1f);
        side.addView(note);
        TextView save = ui.button("Simpan QRIS", LauncherUi.BUTTON_PRIMARY);
        save.setOnClickListener(v -> saveQris(qris));
        side.addView(save, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ui.sdp(42)));
        side.addView(ui.gap(ui.sdp(10), false));
        TextView close = ui.button("Tutup", LauncherUi.BUTTON_SECONDARY);
        close.setOnClickListener(v -> dismissDialog());
        side.addView(close, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ui.sdp(42)));
        card.addView(side, new LinearLayout.LayoutParams(box[2], ViewGroup.LayoutParams.WRAP_CONTENT));

        dialog = new AlertDialog.Builder(this).setView(card).create();
        dialog.setOnShowListener(d -> {
            if (dialog.getWindow() != null) {
                dialog.getWindow().setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(0));
                dialog.getWindow().setLayout(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            }
        });
        dialog.show();
    }

    /**
     * The QRIS modal's sizes for a w x h screen and an imgW x imgH image: {image width, image height, side column
     * width}. The image's height is 68% of the screen's, smaller if the row (image, padding, a side column of at
     * least sideMin) would not fit in 92% of the width.
     */
    static int[] qrisLayout(int w, int h, int imgW, int imgH, int padding, int sideMin) {
        int ih = Math.round(h * 0.68f);
        int iw = Math.round(ih * (float) imgW / imgH);
        int maxRow = Math.round(w * 0.92f);
        int fixed = padding * 4 + sideMin;
        if (iw + fixed > maxRow) {
            iw = Math.max(1, maxRow - fixed);
            ih = Math.round(iw * (float) imgH / imgW);
        }
        int side = Math.max(sideMin, Math.min(Math.round(w * 0.30f), maxRow - iw - padding * 4));
        return new int[]{iw, ih, side};
    }

    /** Simpan QRIS: the vault's bytes, unchanged, as Download/QRIS_GTAIND.jpg. */
    private void saveQris(byte[] qris) {
        String name = "QRIS_GTAIND.jpg";
        try {
            if (Build.VERSION.SDK_INT >= 29) {
                android.content.ContentValues values = new android.content.ContentValues();
                values.put(android.provider.MediaStore.MediaColumns.DISPLAY_NAME, name);
                values.put(android.provider.MediaStore.MediaColumns.MIME_TYPE, "image/jpeg");
                values.put(android.provider.MediaStore.MediaColumns.RELATIVE_PATH, Environment.DIRECTORY_DOWNLOADS);
                Uri uri = getContentResolver().insert(android.provider.MediaStore.Downloads.EXTERNAL_CONTENT_URI,
                        values);
                if (uri == null)
                    throw new IOException("MediaStore refused the file");
                OutputStream out = getContentResolver().openOutputStream(uri);
                if (out == null)
                    throw new IOException("no stream");
                try {
                    out.write(qris);
                } finally {
                    out.close();
                }
            } else {
                File dir = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS);
                if (!dir.isDirectory() && !dir.mkdirs())
                    throw new IOException("no Download folder");
                FileOutputStream out = new FileOutputStream(new File(dir, name));
                try {
                    out.write(qris);
                } finally {
                    out.close();
                }
            }
            Toast.makeText(this, "QRIS disimpan ke Download/" + name, Toast.LENGTH_LONG).show();
        } catch (IOException | SecurityException e) {
            Toast.makeText(this, "Gagal menyimpan QRIS: " + e.getMessage(), Toast.LENGTH_LONG).show();
        }
    }

    private void showTab(int tab) {
        activeTab = tab;
        for (int i = 0; i < TAB_NAMES.length; i++) {
            boolean on = i == tab;
            tabLabels[i].setTextColor(on ? LauncherUi.TEXT : LauncherUi.TEXT_DIM);
            tabMarks[i].setBackgroundColor(on ? LauncherUi.AMBER : 0x00000000);
            ((View) tabLabels[i].getParent()).setBackgroundColor(on ? 0x14E8A234 : 0x00000000);
            tabPanes[i].setVisibility(on ? View.VISIBLE : View.GONE);
        }
        if (tab == TAB_MODS)
            rebuildModList();
        if (paneScroll != null)
            paneScroll.scrollTo(0, 0);
    }

    private void openSettings(int tab) {
        loadControls();
        settingsShown = true;
        homeView.setVisibility(View.GONE);
        settingsView.setVisibility(View.VISIBLE);
        showTab(tab);
        updateStatus();
    }

    private void closeSettings() {
        settingsShown = false;
        settingsView.setVisibility(View.GONE);
        homeView.setVisibility(View.VISIBLE);
        updateStatus();
    }

    /** BACK: unsaved changes are offered for saving first. */
    private void leaveSettings() {
        if (!isDirty()) {
            closeSettings();
            return;
        }
        dismissDialog();
        dialog = new AlertDialog.Builder(this)
                .setTitle("Save the changes?")
                .setMessage("Some settings changed and are not saved yet.")
                .setPositiveButton("Save", (d, w) -> {
                    dialog = null;
                    if (applySettings(false))
                        closeSettings();
                })
                .setNegativeButton("Discard", (d, w) -> {
                    dialog = null;
                    cancelSettings();
                    closeSettings();
                })
                .setNeutralButton("Keep editing", (d, w) -> dialog = null)
                .show();
    }

    private void cancelSettings() {
        pendingMods.clear();
        loadControls();
        rebuildModList();
        updateStatus();
        Toast.makeText(this, "Changes discarded", Toast.LENGTH_SHORT).show();
    }

    /** The settings back to the launcher's defaults, staged until APPLY & SAVE; the folder and the packs stay. */
    private void restoreDefaults() {
        fpsSwitch.setChecked(true);
        soundSwitch.setChecked(true);
        fullscreenSwitch.setChecked(true);
        widescreenSwitch.setChecked(true);
        imfxSwitch.setChecked(true);
        radarRectSwitch.setChecked(true);
        driverViewSwitch.setChecked(true);
        missionRetrySwitch.setChecked(false);
        controlsSwitch.setChecked(true);
        toolbarSwitch.setChecked(true);
        style.selectValue(LauncherSettings.MOBILE);
        steering.selectValue(LauncherSettings.ANALOG);
        keyboardButtonSwitch.setChecked(true);
        invertXSwitch.setChecked(false);
        invertYSwitch.setChecked(false);
        scaleRow.set(100);
        opacityRow.set(55);
        lookRow.set(100);
        radarRow.set(RadarScale.DEFAULT_PERCENT);
        gamepadSwitch.setChecked(true);
        imfxSwitch.setChecked(true);
        atcSwitch.setChecked(true);
        resyncSwitch.setChecked(true);
        gfxPresetChips.selectValue(LauncherSettings.GFX_BALANCED);
        applyGraphicsPreset(LauncherSettings.GFX_BALANCED);
        streamingChips.selectValue(deviceStreamingMemory());
        paintStreaming();
        Toast.makeText(this, "Defaults restored — APPLY & SAVE to keep them", Toast.LENGTH_SHORT).show();
    }

    /**
     * APPLY &amp; SAVE: the prefs (commit), then the files the game reads at start, modloader.ini and
     * limit_adjuster.ini, when the folder can be written. False when something could not be saved.
     */
    private boolean applySettings(boolean toast) {
        saveSettings();
        boolean ok = true;
        File dir = currentDir();
        if (hasStorageAccess() && gameFilesPresent(dir)) {
            for (Map.Entry<String, Boolean> entry : pendingMods.entrySet()) {
                try {
                    if (GameFolder.isModEnabled(dir, entry.getKey()) != entry.getValue())
                        GameFolder.setModEnabled(dir, entry.getKey(), entry.getValue());
                } catch (IOException e) {
                    ok = false;
                    Toast.makeText(this, "Could not write modloader.ini: " + e.getMessage(), Toast.LENGTH_LONG)
                            .show();
                    break;
                }
            }
            GameFolder.ensureLayout(dir);
            ok &= applyStreaming(dir);
        }
        pendingMods.clear();
        loadedSnapshot = snapshot();
        rebuildModList();
        updateStatus();
        if (toast)
            Toast.makeText(this, ok ? "Settings saved" : "Settings saved; a game file could not be written",
                    Toast.LENGTH_SHORT).show();
        return ok;
    }

    /** Every setting as one string: a change shows as a different string (isDirty). */
    private String snapshot() {
        StringBuilder s = new StringBuilder();
        s.append(dirField.getText().toString().trim()).append('|');
        for (Switch t : new Switch[]{fpsSwitch, soundSwitch, fullscreenSwitch, widescreenSwitch, imfxSwitch,
                radarRectSwitch, driverViewSwitch, missionRetrySwitch, controlsSwitch, toolbarSwitch, invertXSwitch,
                invertYSwitch, gamepadSwitch, keyboardButtonSwitch, autoAimSwitch})
            s.append(t.isChecked() ? '1' : '0');
        s.append('|').append(style.value()).append('|').append(steering.value()).append('|')
                .append(kbModeChips.value());
        s.append('|').append(scaleRow.get()).append('|').append(opacityRow.get()).append('|').append(lookRow.get())
                .append('|').append(radarRow.get());
        s.append('|').append(shadowChips.value()).append('|').append(resolutionChips.value());
        s.append('|').append(drawDistChips.value()).append('|').append(texCapChips.value()).append('|')
                .append(trafficChips.value()).append('|').append(postFxSwitch.isChecked()).append(plantsSwitch.isChecked())
                .append(reflectionsSwitch.isChecked()).append(atcSwitch.isChecked()).append(resyncSwitch.isChecked());
        s.append('|').append(selectedStreaming()).append('|').append(selectedHudStyle());
        s.append('|').append(selectedCoopMode()).append('|').append(coopNameField.getText()).append('|')
                .append(coopAddrField.getText()).append('|').append(coopPortField.getText()).append('|')
                .append(coopRoomField.getText());
        return s.toString();
    }

    private boolean isDirty() {
        return dirField != null && (!pendingMods.isEmpty() || !snapshot().equals(loadedSnapshot));
    }

    /** The settings screen's controls from the prefs (CANCEL, and each time it opens). */
    private void loadControls() {
        dirField.setText(prefs.getString(LauncherSettings.KEY_DIR, LauncherSettings.DEFAULT_DIR));
        fpsSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_FPS, true));
        soundSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_AUDIO, true));
        fullscreenSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_FULLSCREEN, true));
        widescreenSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_WIDESCREEN, true));
        imfxSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_IMFX, true));
        radarRectSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_RADAR_RECT, true));
        driverViewSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_DRIVER_VIEW, true));
        missionRetrySwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_MISSION_RETRY, false));
        style.selectValue(prefs.getString(LauncherSettings.STYLE, LauncherSettings.MOBILE));
        steering.selectValue(prefs.getString(LauncherSettings.STEER, LauncherSettings.ANALOG));
        controlsSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_CONTROLS, true));
        toolbarSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_MOD_TOOLBAR, true));
        keyboardButtonSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_KEYBOARD_BUTTON, true));
        kbModeChips.selectValue(ModToolbar.keyboardModeOf(prefs.getString(LauncherSettings.KEY_KB_MODE,
                ModToolbar.KB_COMPACT)));
        radarRow.set(RadarScale.clampPercent(prefs.getInt(RadarScale.KEY, RadarScale.DEFAULT_PERCENT)));
        autoAimSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_AUTO_AIM, true));
        invertXSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_LOOK_INVERT_X, false));
        invertYSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_LOOK_INVERT_Y, false));
        scaleRow.set(prefs.getInt(LauncherSettings.KEY_CONTROL_SCALE, 100));
        opacityRow.set(prefs.getInt(LauncherSettings.KEY_CONTROL_OPACITY, 55));
        lookRow.set(prefs.getInt(LauncherSettings.KEY_LOOK_SENSITIVITY, 100));
        shadowChips.selectValue(shadowsValue(prefs.getString(LauncherSettings.KEY_SHADOWS,
                LauncherSettings.DEFAULT_SHADOWS)));
        LauncherSettings.Graphics def = presetGraphics(LauncherSettings.GFX_BALANCED);
        applyingGfx = true;
        int savedDistance = prefs.getInt(LauncherSettings.KEY_DRAW_DIST, def.drawDist);
        int distance = LauncherSettings.migrateDistance(prefs.getString(LauncherSettings.KEY_GFX_PRESET, ""),
                savedDistance, prefs.getBoolean(LauncherSettings.MIGRATED, false));
        if (!prefs.getBoolean(LauncherSettings.MIGRATED, false))
            prefs.edit().putBoolean(LauncherSettings.MIGRATED, true)
                    .putInt(LauncherSettings.KEY_DRAW_DIST, distance).apply();
        drawDistChips.selectValue(LauncherSettings.NATIVE_DRAW_DIST);
        texCapChips.selectValue(LauncherSettings.texCapValue(prefs.getInt(LauncherSettings.KEY_TEX_CAP, def.texCap)));
        hudStyleChips.selectValue(LauncherSettings.HUD_ANDROID.equals(prefs.getString(LauncherSettings.KEY_HUD_STYLE,
                LauncherSettings.HUD_PC)) ? LauncherSettings.HUD_ANDROID : LauncherSettings.HUD_PC);
        trafficChips.selectValue("low".equals(prefs.getString(LauncherSettings.KEY_TRAFFIC, def.traffic)) ? "low"
                : "normal");
        postFxSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_POSTFX, def.postFx));
        plantsSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_PLANTS, def.plants));
        reflectionsSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_REFLECTIONS, def.reflections));
        applyingGfx = false;
        atcSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_ATC, true));
        resyncSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_FADE_RESYNC, true));
        gamepadSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_GAMEPAD_AUTOHIDE, true));
        buildResolutionChips();
        migratePresetResolution();
        graphicsChanged();
        coopModeSpinner.setSelection(coopModeIndex(prefs.getString(LauncherSettings.KEY_COOP_MODE,
                LauncherSettings.DEFAULT_COOP_MODE)));
        coopNameField.setText(prefs.getString(LauncherSettings.KEY_COOP_NAME, LauncherSettings.DEFAULT_COOP_NAME));
        coopAddrField.setText(prefs.getString(LauncherSettings.KEY_COOP_ADDR, ""));
        coopPortField.setText(String.valueOf(prefs.getInt(LauncherSettings.KEY_COOP_PORT,
                LauncherSettings.DEFAULT_COOP_PORT)));
        coopRoomField.setText(prefs.getString(LauncherSettings.KEY_COOP_ROOM, ""));
        streamingDir = null;  // the chips are read again from the folder
        refreshStreaming(currentDir());
        loadedSnapshot = snapshot();
    }

    // ---- GRAPHICS: resolution and streaming ----------------------------------

    /**
     * The scale chips: each a share of the screen's own size, as an even width and height the game takes as its
     * mode. A height under MIN_HEIGHT is raised to it, and scales that come out the same are
     * shown once. A saved size that is none of them (an older launcher's pick) gets its own chip.
     */
    private void buildResolutionChips() {
        resolutionChips.view.removeAllViews();
        resolutionChips.chips.clear();
        resolutionChips.values.clear();
        resolutionChips.selected = -1;
        List<String> seen = new ArrayList<String>();
        for (int percent : RESOLUTION_SCALES) {
            int[] size = scaledResolution(nativeWidth, nativeHeight, percent);
            String value = size[0] + "x" + size[1];
            if (seen.contains(value))
                continue;
            seen.add(value);
            resolutionChips.add(percent + "%", size[0] + "×" + size[1], value);
        }
        String saved = prefs.getString(LauncherSettings.KEY_RESOLUTION, "");
        if (saved.isEmpty())
            saved = resolutionFor(presetGraphics(LauncherSettings.GFX_BALANCED).resolutionPercent);
        if (!resolutionChips.selectValue(saved)) {
            int[] parsed = parseResolution(saved);
            if (parsed != null && parsed[0] <= nativeWidth && parsed[1] <= nativeHeight) {
                resolutionChips.add("CUSTOM", parsed[0] + "×" + parsed[1], saved);
                resolutionChips.selectValue(saved);
            } else {
                resolutionChips.selectValue(nativeWidth + "x" + nativeHeight);
            }
        }
        paintResolution();
    }

    /** The smallest height a resolution chip offers: 400 lines keep the HUD's text readable. */
    static final int MIN_HEIGHT = 400;

    /** The chip value of percent of this screen. */
    private String resolutionFor(int percent) {
        int[] size = scaledResolution(nativeWidth, nativeHeight, percent);
        return size[0] + "x" + size[1];
    }

    /** The first scale chip giving percent's size here (two shares can raise to the same MIN_HEIGHT). */
    private int canonicalPercent(int percent) {
        String size = resolutionFor(percent);
        for (int p : RESOLUTION_SCALES) {
            if (resolutionFor(p).equals(size))
                return p;
        }
        return percent;
    }

    /** A preset's knobs on this screen (Phase 7E: its resolution capped in lines, LauncherSettings.presetPercent). */
    private LauncherSettings.Graphics presetGraphics(String name) {
        LauncherSettings.Graphics g = LauncherSettings.preset(name, nativeHeight);
        int percent = canonicalPercent(g.resolutionPercent);
        return new LauncherSettings.Graphics(percent, g.shadows, g.drawDist, g.texCap, g.postFx, g.plants,
                g.reflections, g.traffic, g.imfx);
    }

    /** The preset the knobs now are, or custom. */
    private String presetOfCurrent() {
        LauncherSettings.Graphics now = currentGraphics();
        for (String name : new String[]{LauncherSettings.GFX_POTATO, LauncherSettings.GFX_BALANCED,
                LauncherSettings.GFX_HIGH}) {
            if (presetGraphics(name).equals(now))
                return name;
        }
        return LauncherSettings.GFX_CUSTOM;
    }

    /**
     * Phase 7E: a KENTANG or SEIMBANG saved by 7D at its share of the screen (50% / 75%) moves to the preset's capped
     * resolution, so a 1080p phone that was at 75% (810 lines) gets SEIMBANG's 648 without being picked again.
     */
    private void migratePresetResolution() {
        String saved = prefs.getString(LauncherSettings.KEY_GFX_PRESET, "");
        if (!LauncherSettings.GFX_POTATO.equals(saved) && !LauncherSettings.GFX_BALANCED.equals(saved))
            return;
        LauncherSettings.Graphics now = currentGraphics();
        if (canonicalPercent(LauncherSettings.legacyPercent(saved)) != now.resolutionPercent)
            return;
        applyingGfx = true;
        resolutionChips.selectValue(resolutionFor(presetGraphics(saved).resolutionPercent));
        applyingGfx = false;
        paintResolution();
    }

    // ---- GRAPHICS: the performance preset -------------------------------------

    /** A preset chip: every knob below it takes the preset's value. */
    private void applyGraphicsPreset(String name) {
        if (name == null || resolutionChips == null)
            return;
        LauncherSettings.Graphics g = presetGraphics(name);
        applyingGfx = true;
        resolutionChips.selectValue(resolutionFor(g.resolutionPercent));
        shadowChips.selectValue(g.shadows);
        drawDistChips.selectValue(g.drawDist);
        texCapChips.selectValue(g.texCap);
        trafficChips.selectValue(g.traffic);
        postFxSwitch.setChecked(g.postFx);
        plantsSwitch.setChecked(g.plants);
        reflectionsSwitch.setChecked(g.reflections);
        imfxSwitch.setChecked(g.imfx);
        applyingGfx = false;
        paintResolution();
        graphicsChanged();
    }

    /** A knob moved: the preset chip shows the preset the knobs now are, or none (custom). */
    private void graphicsChanged() {
        if (applyingGfx || gfxPresetChips == null || drawDistChips == null)
            return;
        String name = presetOfCurrent();
        if (!gfxPresetChips.selectValue(name))
            gfxPresetChips.select(-1);
        gfxPresetNote.setText(LauncherSettings.GFX_POTATO.equals(name)
                ? "Lowest load for Adreno 6xx / Mali-G5x: at most 480 lines, no shadows, post-FX, grass, "
                + "reflections or MSAA, 55% draw distance, 512 textures, light traffic."
                : LauncherSettings.GFX_HIGH.equals(name)
                ? "Everything on at full resolution: for a fast GPU."
                : LauncherSettings.GFX_BALANCED.equals(name)
                ? "At most 648 lines, low shadows, no post-FX or MSAA (the colour grade stays), 55% draw "
                + "distance; 512 textures on Mali / PowerVR."
                : "Custom: your own mix of the options below.");
    }

    /** The knobs as they are now, with the resolution as the nearest scale chip. */
    private LauncherSettings.Graphics currentGraphics() {
        int percent = 100;
        Object res = resolutionChips != null ? resolutionChips.value() : null;
        for (int p : RESOLUTION_SCALES) {
            if (resolutionFor(p).equals(res)) {
                percent = p;
                break;
            }
        }
        return new LauncherSettings.Graphics(percent, selectedShadows(), selectedDrawDist(), selectedTexCap(),
                postFxSwitch != null && postFxSwitch.isChecked(), plantsSwitch == null || plantsSwitch.isChecked(),
                reflectionsSwitch == null || reflectionsSwitch.isChecked(), selectedTraffic(),
                imfxSwitch == null || imfxSwitch.isChecked());
    }

    static int drawDistValue(int saved) {
        int best = LauncherSettings.DRAW_DISTANCES[0];
        for (int d : LauncherSettings.DRAW_DISTANCES) {
            if (Math.abs(d - saved) < Math.abs(best - saved))
                best = d;
        }
        return best;
    }

    /** Phase 7H: the one draw distance, whatever an older version saved. */
    private int selectedDrawDist() {
        return LauncherSettings.NATIVE_DRAW_DIST;
    }

    private int selectedTexCap() {
        Object v = texCapChips != null ? texCapChips.value() : null;
        return v instanceof Integer ? (Integer) v : 0;
    }

    private String selectedHudStyle() {
        Object v = hudStyleChips != null ? hudStyleChips.value() : null;
        return LauncherSettings.HUD_ANDROID.equals(v) ? LauncherSettings.HUD_ANDROID : LauncherSettings.HUD_PC;
    }

    private String selectedTraffic() {
        Object v = trafficChips != null ? trafficChips.value() : null;
        return v != null ? (String) v : "normal";
    }

    /** percent of w x h, even sizes, the height at least MIN_HEIGHT (and the width with it), never past the screen. */
    static int[] scaledResolution(int w, int h, int percent) {
        if (w <= 0 || h <= 0)
            return new int[]{1280, 720};
        double f = percent / 100.0;
        if (h * f < MIN_HEIGHT)
            f = Math.min(1.0, (double) MIN_HEIGHT / h);
        int sw = (int) Math.round(w * f) & ~1;
        int sh = (int) Math.round(h * f) & ~1;
        return new int[]{Math.min(sw, w), Math.min(sh, h)};
    }

    static int[] parseResolution(String value) {
        if (value == null)
            return null;
        int x = value.indexOf('x');
        if (x <= 0)
            return null;
        try {
            int w = Integer.parseInt(value.substring(0, x).trim());
            int h = Integer.parseInt(value.substring(x + 1).trim());
            return w > 0 && h > 0 ? new int[]{w, h} : null;
        } catch (NumberFormatException e) {
            return null;
        }
    }

    private void paintResolution() {
        int[] size = selectedResolution();
        resolutionNote.setText("The game draws at " + size[0] + " × " + size[1] + " and the screen ("
                + nativeWidth + " × " + nativeHeight + ") scales it up. Lower is faster on a weak GPU.");
    }

    private int[] selectedResolution() {
        int[] size = resolutionChips != null ? parseResolution((String) resolutionChips.value()) : null;
        return size != null ? size : new int[]{nativeWidth, nativeHeight};
    }

    private static String shadowsValue(String value) {
        return "off".equals(value) || "high".equals(value) ? value : "low";
    }

    private String selectedShadows() {
        Object value = shadowChips != null ? shadowChips.value() : null;
        return value != null ? (String) value : LauncherSettings.DEFAULT_SHADOWS;
    }

    /** This phone's RAM in bytes, as Android counts it (ActivityManager.MemoryInfo.totalMem). */
    private long deviceRamBytes() {
        android.app.ActivityManager manager =
                (android.app.ActivityManager) getSystemService(Context.ACTIVITY_SERVICE);
        if (manager == null)
            return 0;
        android.app.ActivityManager.MemoryInfo info = new android.app.ActivityManager.MemoryInfo();
        manager.getMemoryInfo(info);
        return info.totalMem;
    }

    static String gigabytes(long bytes) {
        return String.format(Locale.US, "%.1f GB", bytes / (1024.0 * 1024.0 * 1024.0));
    }

    /** v1.0.2 (v49): Android Go (ActivityManager.isLowRamDevice()), which gets the smallest budget. */
    private boolean lowRamDevice() {
        android.app.ActivityManager manager =
                (android.app.ActivityManager) getSystemService(Context.ACTIVITY_SERVICE);
        return manager != null && manager.isLowRamDevice();
    }

    private String memoryLine() {
        long ram = deviceRamBytes();
        return "Detected RAM " + (ram > 0 ? gigabytes(ram) : "unknown") + (lowRamDevice() ? " (Android Go)" : "")
                + "  →  recommended " + deviceStreamingMemory()
                + " MB (192 on Android Go, 256 up to 4 GB, 384 to 5 GB, 512 from 5 GB).";
    }

    /** This phone's default StreamingMemory (GameFolder.defaultStreamingMemory, v1.0.2: with Android Go). */
    private int deviceStreamingMemory() {
        return GameFolder.defaultStreamingMemory(deviceRamBytes(), lowRamDevice());
    }

    /** The player's own pick, or -1 if they never changed it. */
    private int userStreaming() {
        return prefs != null ? prefs.getInt(LauncherSettings.KEY_STREAMING_USER, -1) : -1;
    }

    /** What the launcher wrote last, or -1 (GameFolder.followsDevice). */
    private int launcherStreaming() {
        return prefs != null ? prefs.getInt(LauncherSettings.KEY_STREAMING_LAUNCHER, -1) : -1;
    }

    /**
     * A budget the launcher chose, not the player, that is under this phone's default (an old 192 MB, or 320 MB
     * written on less memory): PLAY raises it (GameFolder.followsDevice).
     */
    private boolean oldStreamingBudget(int mb) {
        // v1.0.2 (v49): up or down: Android Go and 4 GB phones lower a budget the launcher chose (320 MB)
        return GameFolder.launcherBudgetMoves(mb, deviceStreamingMemory(), userStreaming(), launcherStreaming());
    }

    /**
     * Fills the streaming chips from the folder's limit_adjuster.ini (or this phone's default when it has none yet).
     * A value the player typed into the file that is not a choice gets its own chip. An old budget shows this
     * phone's default selected, which APPLY or PLAY writes.
     */
    private void refreshStreaming(File dir) {
        if (streamingChips == null)
            return;
        int device = deviceStreamingMemory();
        int file = hasStorageAccess() ? GameFolder.readStreamingMemory(dir) : -1;
        boolean oldSeed = oldStreamingBudget(file);
        int current = file < 0 || oldSeed ? device : file;
        if (dir.equals(streamingDir) && current == streamingShown && file == streamingFile)
            return;
        Object picked = streamingDir != null && dir.equals(streamingDir) ? streamingChips.value() : null;
        streamingDir = dir;
        streamingShown = current;
        streamingFile = file;
        List<Integer> values = new ArrayList<Integer>();
        for (int choice : GameFolder.STREAMING_CHOICES)
            values.add(choice);
        if (!values.contains(current)) {
            values.add(current);
            Collections.sort(values);
        }
        streamingChips.view.removeAllViews();
        streamingChips.chips.clear();
        streamingChips.values.clear();
        streamingChips.selected = -1;
        for (int mb : values)
            streamingChips.add(mb + " MB", mb == device ? "recommended" : (mb == file ? "in file" : " "), mb);
        if (picked == null || !streamingChips.selectValue(picked))
            streamingChips.selectValue(current);
        paintStreaming();
    }

    private void paintStreaming() {
        if (streamingMeter == null)
            return;
        int chosen = selectedStreaming();
        int device = deviceStreamingMemory();
        streamingMeter.set(chosen / (float) GameFolder.STREAMING_MAX, device / (float) GameFolder.STREAMING_MAX);
        boolean oldSeed = oldStreamingBudget(streamingFile);
        String text = "How much of the HD models and textures stay loaded (limit_adjuster.ini). Under 320 MB walls "
                + "lose their textures for a moment; 512 MB only with 6 GB of RAM or more. Android Go and 4 GB "
                + "phones get less (192 / 256 MB): more is killed by Android without a crash log.";
        if (streamingFile < 0)
            text += " The folder has no value yet: " + chosen + " MB is written on APPLY or PLAY.";
        else if (oldSeed)
            text += " The folder has " + streamingFile + " MB, which the launcher chose (not you): it becomes "
                    + device + " MB. Pick a value to keep your own.";
        else if (chosen > device && device <= GameFolder.STREAMING_LOW_TIER_MAX)
            text += " " + chosen + " MB is over this phone's " + device + " MB: Android may close the game.";
        else if (chosen != streamingFile)
            text += " The folder has " + streamingFile + " MB; " + chosen + " MB is written on APPLY.";
        streamingNote.setText(text);
        streamingNote.setTextColor(oldSeed || (chosen > 384 && device < 512)
                || (chosen > device && device <= GameFolder.STREAMING_LOW_TIER_MAX) ? LauncherUi.AMBER
                : LauncherUi.TEXT_FAINT);
    }

    private int selectedStreaming() {
        Object value = streamingChips != null ? streamingChips.value() : null;
        return value instanceof Integer ? (Integer) value : -1;
    }

    // ---- MODS & ENGINE: the pack list ------------------------------------------

    /** One switch per modloader/ folder, staged in pendingMods until APPLY & SAVE. */
    private void rebuildModList() {
        if (modList == null)
            return;
        modList.removeAllViews();
        final File dir = currentDir();
        if (!hasStorageAccess() || !gameFilesPresent(dir)) {
            TextView none = ui.text(hasStorageAccess() ? "No game files in " + dir.getAbsolutePath()
                    + ". Set the folder in GENERAL." : "Grant storage access in GENERAL to see the packs.",
                    12.5f, LauncherUi.AMBER, false);
            none.setPadding(0, ui.sdp(6), 0, ui.sdp(6));
            modList.addView(none);
            return;
        }
        List<String> packs = GameFolder.packNames(dir);
        modList.addView(ui.check("MoonLoader • " + GameFolder.moonScripts(dir) + " skrip Lua", 0));
        if (packs.isEmpty()) {
            modList.addView(ui.text("No mod folders in " + GameFolder.child(dir, "modloader").getAbsolutePath(),
                    12.5f, LauncherUi.TEXT_DIM, false));
            return;
        }
        int[] scripts = GameFolder.modScripts(dir);
        for (final String pack : packs) {
            final boolean inFile = GameFolder.isModEnabled(dir, pack);
            Boolean staged = pendingMods.get(pack);
            final Switch toggle = ui.toggle(staged != null ? staged : inFile);
            toggle.setOnCheckedChangeListener((view, checked) -> {
                if (checked == inFile)
                    pendingMods.remove(pack);
                else
                    pendingMods.put(pack, checked);
            });
            modList.addView(ui.switchRow(pack, staged != null ? "changed — APPLY & SAVE to write it" : null,
                    toggle));
        }
        TextView count = ui.text(scripts[0] + " of " + scripts[1] + " CLEO scripts in modloader/ are in enabled "
                + "packs (as the file is now).", 11f, LauncherUi.TEXT_FAINT, false);
        count.setPadding(0, ui.sdp(6), 0, 0);
        modList.addView(count);
    }

    // ---- game files and access -------------------------------------------

    private File currentDir() {
        String path = dirField != null ? dirField.getText().toString().trim() : "";
        if (path.isEmpty())
            path = LauncherSettings.DEFAULT_DIR;
        return new File(path);
    }

    private boolean gameFilesPresent(File dir) {
        // v1.0.1: without case, as the game opens them (win32.cpp's ResolvePath): a stock PC or clean folder copied
        // from Windows may have MODELS/GTA3.IMG and DATA/GTA.DAT
        return GameFolder.resolve(dir, "models/gta3.img").isFile()
                && GameFolder.resolve(dir, "data/gta.dat").isFile();
    }

    private boolean hasStorageAccess() {
        return StorageAccess.granted(Build.VERSION.SDK_INT,
                Build.VERSION.SDK_INT >= 30 && Environment.isExternalStorageManager(),
                checkSelfPermission(Manifest.permission.READ_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED,
                checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED);
    }

    /** Android 10 without legacy storage (an update that dropped it): the folder can be read but not written. */
    private void warnScopedStorage() {
        if (Build.VERSION.SDK_INT == 29 && !Environment.isExternalStorageLegacy() && !scopedWarned) {
            scopedWarned = true;
            Toast.makeText(this, "Android 10: penyimpanan terbatas (scoped storage) aktif. File game bisa dibaca, "
                    + "tetapi limit_adjuster.ini tidak bisa ditulis; launcher memakai pengaturan Streaming langsung.",
                    Toast.LENGTH_LONG).show();
        }
    }

    /** The home screen's status chip, PLAY, the cards and the GENERAL checklist, from what is on disk now. */
    private void updateStatus() {
        if (dirField == null || heroStatus == null)
            return;
        File dir = currentDir();
        boolean access = hasStorageAccess();
        boolean files = access && gameFilesPresent(dir);
        int device = deviceStreamingMemory();
        long ram = deviceRamBytes();
        refreshStreaming(dir);

        int[] packs = {0, 0};
        int[] modScripts = {0, 0};
        int cleo = 0;
        boolean dyom = false;
        int imfx = 0;
        int streaming = -1;
        if (files) {
            if (!GameFolder.ensureLayout(dir))
                Toast.makeText(this, "Could not create the mod folders in " + dir, Toast.LENGTH_SHORT).show();
            packs = GameFolder.modPacks(dir);
            modScripts = GameFolder.modScripts(dir);
            cleo = GameFolder.countScripts(dir, "CLEO");
            dyom = GameFolder.hasDyomScript(dir);
            imfx = GameFolder.imfxAssets(dir);
            streaming = GameFolder.readStreamingMemory(dir);
            updateToolbarNote(dir);
        }
        // the budget the game will run with, so a phone report says it at a glance
        int playMb = streaming < 0 || oldStreamingBudget(streaming) ? device : streaming;

        // home
        headerStorage.setText(access ? "STORAGE ✓" : "STORAGE ✕");
        headerStorage.setTextColor(access ? LauncherUi.GREEN : LauncherUi.AMBER);
        headerMemory.setText("RAM " + (ram > 0 ? gigabytes(ram) : "?") + "  ·  " + playMb + " MB");
        if (files) {
            heroStatus.setText("●  FILES READY");
            heroStatus.setTextColor(LauncherUi.GREEN);
            heroStatus.setBackground(LauncherUi.round(0xCC0A140E, ui.sdp(20), 0x885FCB7A, Math.max(1, ui.dp(1))));
        } else {
            heroStatus.setText(access ? "●  SETUP FOLDER" : "●  GRANT STORAGE ACCESS");
            heroStatus.setTextColor(access ? LauncherUi.AMBER : 0xFFE77A6E);
            heroStatus.setBackground(LauncherUi.round(0xCC140C0A, ui.sdp(20), access ? 0x88E8A234 : 0x88C83E32,
                    Math.max(1, ui.dp(1))));
        }
        modsStat.setText(LauncherText.modsCard(files, packs[0], packs[1], cleo + modScripts[0]));
        dyomStat.setText(LauncherText.settingsCard(files, dyom, files ? playMb : device));
        footerVersion.setText(LauncherText.footerVersion(versionName()));
        footerStatus.setText(LauncherText.footerStatus(access, files, cleo + modScripts[0], packs[0]));
        playButton.setText(LauncherText.playLabel(access, files));
        ui.styleButton(playButton, files ? LauncherUi.BUTTON_PRIMARY : LauncherUi.BUTTON_WAITING);

        // GENERAL's checklist
        checklist.removeAllViews();
        checklist.addView(ui.check(access ? "Storage access granted" : "Storage access needed (All files access)",
                access ? 0 : 2));
        checklist.addView(ui.check(files ? "Game files: models/gta3.img and data/gta.dat"
                : "Game files not found in " + dir.getAbsolutePath(), files ? 0 : 2));
        if (files) {
            checklist.addView(ui.check("MoonLoader • " + GameFolder.moonScripts(dir) + " skrip di moonloader/", 0));
            checklist.addView(ui.check("CLEO: " + cleo + " scripts in CLEO/, " + modScripts[0] + " of "
                    + modScripts[1] + " in enabled packs", cleo > 0 ? 0 : 1));
            checklist.addView(ui.check("ModLoader: " + packs[0] + " of " + packs[1] + " packs enabled",
                    packs[1] > 0 ? 0 : 1));
            checklist.addView(ui.check(dyom ? "DYOM: user/MPACK/MPACK5/scr.scm found, "
                    + GameFolder.dyomAudioFolders(dir) + " audio folders in user/SD"
                    : "DYOM: no user/MPACK/MPACK5/scr.scm", dyom ? 0 : 1));
            checklist.addView(ui.check(imfx > 0 ? "IMFX: " + imfx + " asset files" : "IMFX: imfx/ not found",
                    imfx > 0 ? 0 : 1));
        }
        accessButton.setVisibility(access ? View.GONE : View.VISIBLE);
        if (settingsShown && activeTab == TAB_MODS)
            rebuildModList();
    }

    /** What the status chip and the waiting PLAY open: access first, then the folder. */
    private void fixSetup() {
        if (!hasStorageAccess()) {
            showStorageDialog();
            return;
        }
        if (!gameFilesPresent(currentDir())) {
            openSettings(TAB_GENERAL);
            showFilesDialog(currentDir());
        }
    }

    private void startGame() {
        File dir = currentDir();
        if (!hasStorageAccess()) {
            showStorageDialog();
            return;
        }
        if (!gameFilesPresent(dir)) {
            fixSetup();
            return;
        }
        saveSettings();
        prepareGameFolder(dir);
        if (!writeLauncherConf(dir))
            return;
        startActivity(new Intent(this, GameActivity.class));
    }

    /**
     * limit_adjuster.ini's StreamingMemory from the chips: the player's pick when they changed it (kept from then
     * on), else the seed, or a raise of a budget the launcher chose earlier to this phone's default. True unless
     * the file could not be written.
     */
    private boolean applyStreaming(File dir) {
        int chosenNow = selectedStreaming();
        int deviceNow = deviceStreamingMemory();
        // launcher.conf carries the budget either way (limits.cpp): it is used as it is when limit_adjuster.ini has no
        // StreamingMemory, and over the file's when the file could not be written (streaming_override)
        streamingForGame = chosenNow > 0 ? chosenNow : deviceNow;
        streamingOverride = false;
        try {
            int chosen = chosenNow;
            int device = deviceNow;
            // the chips win only when the player changed them, so a value typed into the file stays
            boolean picked = chosen > 0 && chosen != streamingShown;
            if (GameFolder.seedLimitAdjuster(dir, picked ? chosen : device) && !picked)
                prefs.edit().putInt(LauncherSettings.KEY_STREAMING_LAUNCHER, device).commit();
            if (picked) {
                prefs.edit().putInt(LauncherSettings.KEY_STREAMING_USER, chosen)
                        .remove(LauncherSettings.KEY_STREAMING_LAUNCHER).commit();
                GameFolder.writeStreamingMemory(dir, chosen);
            } else {
                // a budget the launcher chose that is under this phone's default: an old 192 MB from any earlier
                // launcher or a copied folder, or 320 MB written when the device had less memory
                int old = GameFolder.upgradeStreamingMemory(dir, device, userStreaming(), launcherStreaming());
                if (old > 0) {
                    prefs.edit().putInt(LauncherSettings.KEY_STREAMING_LAUNCHER, device).commit();
                    Toast.makeText(this, "Streaming memory " + old + " → " + device + " MB",
                            Toast.LENGTH_SHORT).show();
                }
            }
            streamingDir = null;  // the chips follow the file as it is now
            refreshStreaming(dir);
            return true;
        } catch (IOException e) {
            // Phase 7E: Android 10's EACCES (READ without WRITE, or scoped storage) left the game at its stock
            // streaming budget, which drops the world's textures (the beta's grey roads). The game gets the chips'
            // budget from launcher.conf instead
            streamingOverride = true;
            Toast.makeText(this, "Could not write " + GameFolder.LIMITS_FILE + ": " + e.getMessage()
                    + "\nStreaming " + streamingForGame + " MB dipakai langsung dari launcher.", Toast.LENGTH_LONG).show();
            return false;
        }
    }

    /** The mod folders and a safe streaming budget; the game still starts if they fail. */
    private void prepareGameFolder(File dir) {
        GameFolder.ensureLayout(dir);
        applyStreaming(dir);
        try {
            GameFolder.seedControls(dir);
        } catch (IOException e) {
            Toast.makeText(this, "Could not write " + ModControls.FILE + ": " + e.getMessage(),
                    Toast.LENGTH_LONG).show();
        }
    }

    private void updateToolbarNote(File dir) {
        if (toolbarNote == null)
            return;
        toolbarNote.setText(gameFilesPresent(dir) && hasStorageAccess() ? GameFolder.controlsStatus(dir) : "");
    }

    private void saveSettings() {
        if (prefs == null || dirField == null)
            return;
        int[] size = selectedResolution();
        prefs.edit()
                .putString(LauncherSettings.KEY_DIR, dirField.getText().toString().trim())
                .putString(LauncherSettings.KEY_RESOLUTION, size[0] + "x" + size[1])
                .putBoolean(LauncherSettings.KEY_FULLSCREEN, fullscreenSwitch.isChecked())
                .putString(LauncherSettings.KEY_RENDERER, LauncherSettings.RENDERER)
                .putBoolean(LauncherSettings.KEY_FPS, fpsSwitch.isChecked())
                .putString(LauncherSettings.STYLE, (String) style.value())
                .putString(LauncherSettings.STEER, (String) steering.value())
                .putBoolean(LauncherSettings.KEY_CONTROLS, controlsSwitch.isChecked())
                .putBoolean(LauncherSettings.KEY_MOD_TOOLBAR, toolbarSwitch.isChecked())
                .putBoolean(LauncherSettings.KEY_KEYBOARD_BUTTON, keyboardButtonSwitch.isChecked())
                .putString(LauncherSettings.KEY_KB_MODE, (String) kbModeChips.value())
                .putBoolean(LauncherSettings.KEY_AUTO_AIM, autoAimSwitch.isChecked())
                .putBoolean(LauncherSettings.KEY_GAMEPAD_AUTOHIDE, gamepadSwitch.isChecked())
                .putBoolean(LauncherSettings.KEY_AUDIO, soundSwitch.isChecked())
                .putInt(LauncherSettings.KEY_CONTROL_SCALE, scaleRow.get())
                .putInt(LauncherSettings.KEY_CONTROL_OPACITY, opacityRow.get())
                .putInt(LauncherSettings.KEY_LOOK_SENSITIVITY, lookRow.get())
                .putInt(RadarScale.KEY, RadarScale.clampPercent(radarRow.get()))
                .putBoolean(LauncherSettings.KEY_LOOK_INVERT_X, invertXSwitch.isChecked())
                .putBoolean(LauncherSettings.KEY_LOOK_INVERT_Y, invertYSwitch.isChecked())
                .putString(LauncherSettings.KEY_SHADOWS, selectedShadows())
                .putBoolean(LauncherSettings.KEY_IMFX, imfxSwitch.isChecked())
                .putString(LauncherSettings.KEY_GFX_PRESET, presetOfCurrent())
                .putString(LauncherSettings.KEY_HUD_STYLE, selectedHudStyle())
                .putInt(LauncherSettings.KEY_DRAW_DIST, selectedDrawDist())
                .putInt(LauncherSettings.KEY_TEX_CAP, selectedTexCap())
                .putString(LauncherSettings.KEY_TRAFFIC, selectedTraffic())
                .putBoolean(LauncherSettings.KEY_POSTFX, postFxSwitch.isChecked())
                .putBoolean(LauncherSettings.KEY_PLANTS, plantsSwitch.isChecked())
                .putBoolean(LauncherSettings.KEY_REFLECTIONS, reflectionsSwitch.isChecked())
                .putBoolean(LauncherSettings.KEY_ATC, atcSwitch.isChecked())
                .putBoolean(LauncherSettings.KEY_FADE_RESYNC, resyncSwitch.isChecked())
                .putBoolean(LauncherSettings.KEY_RADAR_RECT, radarRectSwitch.isChecked())
                .putBoolean(LauncherSettings.KEY_DRIVER_VIEW, driverViewSwitch.isChecked())
                .putBoolean(LauncherSettings.KEY_WIDESCREEN, widescreenSwitch.isChecked())
                .putBoolean(LauncherSettings.KEY_MISSION_RETRY, missionRetrySwitch.isChecked())
                .putString(LauncherSettings.KEY_COOP_MODE, selectedCoopMode())
                .putString(LauncherSettings.KEY_COOP_NAME, coopNameField.getText().toString().trim())
                .putString(LauncherSettings.KEY_COOP_ADDR, coopAddrField.getText().toString().trim())
                .putInt(LauncherSettings.KEY_COOP_PORT, coopPort())
                .putString(LauncherSettings.KEY_COOP_ROOM, coopRoomField.getText().toString().trim())
                // written now, not later: the game reads them in its own process (":game"), which loads the file
                // once when it starts, before an apply() might have reached the disk
                .commit();
        // v1.0.3: Ukuran Peta and the rest of the HUD, kept through an update (hud_layout.ini)
        HudLayoutManager.setRadarScale(RadarScale.factor(radarRow.get()));
        HudBackup.save(this);
    }

    private static int coopModeIndex(String value) {
        if ("host".equals(value))
            return 1;
        if ("join".equals(value))
            return 2;
        if ("host_online".equals(value))
            return 3;
        if ("join_online".equals(value))
            return 4;
        return 0;
    }

    private String selectedCoopMode() {
        int index = coopModeSpinner != null ? coopModeSpinner.getSelectedItemPosition() : 0;
        if (index == 1)
            return "host";
        if (index == 2)
            return "join";
        if (index == 3)
            return "host_online";
        if (index == 4)
            return "join_online";
        return "off";
    }

    private int coopPort() {
        try {
            int port = Integer.parseInt(coopPortField.getText().toString().trim());
            if (port > 0 && port < 65536)
                return port;
        } catch (NumberFormatException ignored) {
            // fall through to the default
        }
        return LauncherSettings.DEFAULT_COOP_PORT;
    }

    /** launcher.conf is line based: a break in a name or address would add a key. */
    private static String oneLine(String value) {
        return value.replace('\n', ' ').replace('\r', ' ');
    }

    /** The native entry point (main.c) reads these before starting the game. */
    private boolean writeLauncherConf(File dir) {
        int[] size = selectedResolution();
        StringBuilder out = new StringBuilder();
        out.append("datadir=").append(dir.getAbsolutePath()).append('\n');
        out.append("resolution=").append(size[0]).append('x').append(size[1]).append('\n');
        out.append("fullscreen=").append(fullscreenSwitch.isChecked() ? 1 : 0).append('\n');
        out.append("renderer=").append(LauncherSettings.RENDERER).append('\n');
        out.append("audio=").append(soundSwitch.isChecked() ? "on" : "off").append('\n');
        out.append("shadows=").append(selectedShadows()).append('\n');
        out.append("imfx=").append(imfxSwitch.isChecked() ? 1 : 0).append('\n');
        out.append("gfx_preset=").append(presetOfCurrent()).append('\n');
        out.append("hud_style=").append(selectedHudStyle()).append('\n');
        out.append("radar_scale=").append(RadarScale.confValue(radarRow.get())).append('\n');
        out.append("draw_dist=").append(selectedDrawDist()).append('\n');
        out.append("tex_cap=").append(selectedTexCap()).append('\n');
        out.append("traffic=").append(selectedTraffic()).append('\n');
        out.append("postfx=").append(postFxSwitch.isChecked() ? 1 : 0).append('\n');
        out.append("plants=").append(plantsSwitch.isChecked() ? 1 : 0).append('\n');
        out.append("reflections=").append(reflectionsSwitch.isChecked() ? 1 : 0).append('\n');
        out.append("atc=").append(atcSwitch.isChecked() ? 1 : 0).append('\n');
        out.append("fade_resync=").append(resyncSwitch.isChecked() ? 1 : 0).append('\n');
        out.append("radarrect=").append(radarRectSwitch.isChecked() ? 1 : 0).append('\n');
        out.append("driverview=").append(driverViewSwitch.isChecked() ? 1 : 0).append('\n');
        out.append("widescreen=").append(widescreenSwitch.isChecked() ? 1 : 0).append('\n');
        out.append("auto_aim=").append(autoAimSwitch.isChecked() ? 1 : 0).append('\n');
        out.append("mission_retry=").append(missionRetrySwitch.isChecked() ? "on" : "off").append('\n');
        // the RAM tier the launcher used, for the game's [limits] line beside the RAM it reads itself
        out.append("device_tier=").append(deviceStreamingMemory()).append('\n');
        // v1.0.2 (v49): Android Go, for the game's memory watch (limits.cpp, osw_linux.cpp)
        out.append("low_ram=").append(lowRamDevice() ? 1 : 0).append('\n');
        // Phase 7E: the streaming budget for the game itself (limits.cpp), as GTASA_PORT_STREAMING_MB
        out.append("streaming_mb=").append(streamingForGame > 0 ? streamingForGame : deviceStreamingMemory())
                .append('\n');
        out.append("streaming_override=").append(streamingOverride ? 1 : 0).append('\n');
        String coopMode = selectedCoopMode();
        boolean coopOnline = coopMode.endsWith("_online");
        String coopRole = coopOnline ? coopMode.substring(0, coopMode.length() - "_online".length()) : coopMode;
        out.append("coop=").append(coopRole).append('\n');
        out.append("coop_online=").append(coopOnline ? 1 : 0).append('\n');
        out.append("coop_name=").append(oneLine(coopNameField.getText().toString().trim())).append('\n');
        out.append("coop_addr=").append(oneLine(coopAddrField.getText().toString().trim())).append('\n');
        out.append("coop_room=").append(oneLine(coopRoomField.getText().toString().trim())).append('\n');
        out.append("coop_port=").append(coopPort()).append('\n');
        try {
            FileWriter writer = new FileWriter(new File(getFilesDir(), "launcher.conf"));
            writer.write(out.toString());
            writer.close();
            return true;
        } catch (IOException e) {
            Toast.makeText(this, "Could not write the launcher settings: " + e.getMessage(),
                    Toast.LENGTH_LONG).show();
            return false;
        }
    }

    // ---- the installed build ------------------------------------------------

    private String versionName() {
        try {
            return getPackageManager().getPackageInfo(getPackageName(), 0).versionName;
        } catch (Exception e) {
            return "?";
        }
    }

    private int dp(float value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    private TextView text(String value, float size, int color, boolean bold) {
        TextView view = new TextView(this);
        view.setText(value);
        view.setTextSize(size);
        view.setTextColor(color);
        if (bold)
            view.setTypeface(view.getTypeface(), Typeface.BOLD);
        return view;
    }

    private LinearLayout.LayoutParams matchWrap() {
        return new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
    }

    // ---- folders ------------------------------------------------------------

    /** The user folder: <game folder>/user (main.c creates and uses the same one). */
    private File userFolder() {
        return new File(currentDir(), "user");
    }

    // ---- music (the PC's User Track Player) ---------------------------------

    /** The player's music folder: <game folder>/user/User Tracks (InitUserDirectories makes it too). */
    private File musicFolder() {
        return new File(userFolder(), "User Tracks");
    }

    private void addMusic() {
        if (!hasStorageAccess()) {
            showStorageDialog();
            return;
        }
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("audio/*");
        intent.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
        intent.putExtra(Intent.EXTRA_MIME_TYPES, new String[]{
                "audio/mpeg", "audio/mp3", "audio/ogg", "application/ogg",
                "audio/wav", "audio/wave", "audio/x-wav"});
        try {
            startActivityForResult(intent, REQUEST_ADD_MUSIC);
        } catch (ActivityNotFoundException e) {
            Toast.makeText(this, "No file picker found on this device", Toast.LENGTH_LONG).show();
        }
    }

    private void showMusicFolder() {
        final String path = musicFolder().getAbsolutePath();
        new AlertDialog.Builder(this)
                .setTitle("User tracks")
                .setMessage(path + "\n\n"
                        + "Put MP3, OGG or WAV files here (or tap Add music). In the game, choose "
                        + "the User Track Player radio station. The list is rebuilt every time the "
                        + "game starts.")
                .setPositiveButton("Copy path", new DialogInterface.OnClickListener() {
                    @Override
                    public void onClick(DialogInterface dialog, int which) {
                        ClipboardManager clipboard =
                                (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
                        clipboard.setPrimaryClip(ClipData.newPlainText("GTA Extreme Indonesia user tracks", path));
                        Toast.makeText(GateActivity.this, "Music folder path copied",
                                Toast.LENGTH_SHORT).show();
                    }
                })
                .setNegativeButton("Close", null)
                .show();
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != REQUEST_ADD_MUSIC || resultCode != RESULT_OK || data == null)
            return;
        List<Uri> uris = new ArrayList<Uri>();
        ClipData clip = data.getClipData();
        if (clip != null) {
            for (int i = 0; i < clip.getItemCount(); i++)
                uris.add(clip.getItemAt(i).getUri());
        } else if (data.getData() != null) {
            uris.add(data.getData());
        }
        int[] copied = copyMusic(uris);
        String text = copied[0] == 0 ? "No music added"
                : "Added " + copied[0] + " track" + (copied[0] == 1 ? "" : "s");
        if (copied[1] > 0)
            text += " \u00b7 skipped " + copied[1] + " file"
                    + (copied[1] == 1 ? "" : "s") + " (only MP3, OGG and WAV play)";
        Toast.makeText(this, text, Toast.LENGTH_LONG).show();
    }

    /** Copies picked audio files into User Tracks: {added, skipped}. */
    private int[] copyMusic(List<Uri> uris) {
        File folder = musicFolder();
        if (!folder.isDirectory() && !folder.mkdirs()) {
            Toast.makeText(this, "Could not create " + folder.getAbsolutePath()
                    + ". Grant storage access.", Toast.LENGTH_LONG).show();
            return new int[]{0, uris.size()};
        }
        int copied = 0;
        int skipped = 0;
        for (Uri uri : uris) {
            String name = displayName(uri);
            if (!isMusicFile(name)) {
                skipped++;
                continue;
            }
            // the scan writes backslash-separated paths, so a backslash in the name would break it
            String clean = new File(name).getName().replace('\\', '_');
            if (clean.isEmpty() || clean.equals(".") || clean.equals(".."))
                clean = "track" + (copied + 1) + ".mp3";
            File target = uniqueMusicFile(folder, clean);
            InputStream in = null;
            OutputStream out = null;
            try {
                in = getContentResolver().openInputStream(uri);
                if (in == null)
                    throw new IOException("no stream");
                out = new FileOutputStream(target);
                byte[] buffer = new byte[16384];
                int count;
                while ((count = in.read(buffer)) > 0)
                    out.write(buffer, 0, count);
                copied++;
            } catch (IOException e) {
                skipped++;
                if (target.isFile())
                    target.delete();
                Toast.makeText(this, "Could not read " + name + ": " + e.getMessage(),
                        Toast.LENGTH_LONG).show();
            } finally {
                closeQuietly(in);
                closeQuietly(out);
            }
        }
        return new int[]{copied, skipped};
    }

    private static boolean isMusicFile(String name) {
        if (name == null)
            return false;
        String lower = name.toLowerCase(java.util.Locale.US);
        return lower.endsWith(".mp3") || lower.endsWith(".ogg") || lower.endsWith(".wav");
    }

    /** "song.mp3", then "song (2).mp3" if it is already there. */
    private static File uniqueMusicFile(File folder, String name) {
        File target = new File(folder, name);
        if (!target.exists())
            return target;
        int dot = name.lastIndexOf('.');
        String base = dot > 0 ? name.substring(0, dot) : name;
        String extension = dot > 0 ? name.substring(dot) : "";
        for (int i = 2; i < 1000; i++) {
            target = new File(folder, base + " (" + i + ")" + extension);
            if (!target.exists())
                return target;
        }
        return new File(folder, base + " (new)" + extension);
    }

    private String displayName(Uri uri) {
        String name = null;
        android.database.Cursor cursor = null;
        try {
            cursor = getContentResolver().query(uri, null, null, null, null);
            if (cursor != null && cursor.moveToFirst()) {
                int column = cursor.getColumnIndex(android.provider.OpenableColumns.DISPLAY_NAME);
                if (column >= 0)
                    name = cursor.getString(column);
            }
        } catch (Exception e) {
            // fall through to the URI's own name
        } finally {
            if (cursor != null)
                cursor.close();
        }
        return name != null ? name : uri.getLastPathSegment();
    }

    private static void closeQuietly(java.io.Closeable stream) {
        if (stream != null) {
            try {
                stream.close();
            } catch (IOException e) {
                // nothing to do
            }
        }
    }

    // ---- the installed build and the log ----------------------------------

    private String installedVersion() {
        try {
            PackageInfo info = getPackageManager().getPackageInfo(getPackageName(), 0);
            return info.versionName + " (" + info.versionCode + ")";
        } catch (Exception e) {
            return "unknown";
        }
    }

    /** The log the native entry point writes: in the game folder, or the default one. */
    private File logFile() {
        File inGame = new File(currentDir(), "port.log");
        File fallback = new File(LauncherSettings.DEFAULT_DIR, "port.log");
        if (inGame.isFile() && (!fallback.isFile() || inGame.length() >= fallback.length()))
            return inGame;
        return fallback.isFile() ? fallback : inGame;
    }

    /**
     * v1.0.0: port.log to the developer (LogReporter: Telegram, through the vault), with the player's words. A failure
     * says what to do and offers COPY LOG instead.
     */
    private void sendLog() {
        File file = logFile();
        if (!file.isFile() || file.length() == 0) {
            Toast.makeText(this, LogPayload.ERR_NO_LOG, Toast.LENGTH_LONG).show();
            return;
        }
        GtaDialog ask = new GtaDialog(this, "Kirim port.log");
        ask.message("Ceritakan singkat masalahnya (opsional), lalu ketuk KIRIM. Yang terkirim: 512 KB terakhir "
                + "port.log dan info perangkat (model, Android, RAM).");
        final android.widget.EditText words = ask.input("Contoh: crash saat ganti skin",
                android.text.InputType.TYPE_CLASS_TEXT | android.text.InputType.TYPE_TEXT_FLAG_CAP_SENTENCES);
        ask.button("Batal", false, null);
        ask.button("Kirim", true, () -> {
            Toast.makeText(this, "Mengirim port.log\u2026", Toast.LENGTH_SHORT).show();
            LogReporter.send(this, file, words.getText().toString(), (ok, message) -> {
                if (isFinishing() || isDestroyed())
                    return;
                if (ok) {
                    Toast.makeText(this, message, Toast.LENGTH_LONG).show();
                    return;
                }
                GtaDialog failed = new GtaDialog(this, "Log Belum Terkirim").message(message);
                failed.button("Tutup", false, null);
                failed.button("Salin Log", true, this::copyLog);
                failed.show(false);
            });
        });
        ask.show(false);
    }

    private void copyLog() {
        File file = logFile();
        if (!file.isFile() || file.length() == 0) {
            Toast.makeText(this, "No log yet. Start the game once, then copy it.", Toast.LENGTH_LONG).show();
            return;
        }
        StringBuilder out = new StringBuilder();
        try (BufferedReader reader = new BufferedReader(new FileReader(file))) {
            char[] buffer = new char[8192];
            int n;
            while ((n = reader.read(buffer)) > 0)
                out.append(buffer, 0, n);
        } catch (IOException e) {
            Toast.makeText(this, "Could not read " + file + ": " + e.getMessage(), Toast.LENGTH_LONG).show();
            return;
        }
        // the end is what matters, and the clipboard has a size limit
        if (out.length() > 200000)
            out.delete(0, out.length() - 200000);
        ClipboardManager clipboard = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
        clipboard.setPrimaryClip(ClipData.newPlainText("GTA Extreme Indonesia log", out.toString()));
        Toast.makeText(this, "Log copied (" + out.length() + " chars) from " + file.getAbsolutePath(),
                Toast.LENGTH_LONG).show();
    }

    // ---- storage access --------------------------------------------------

    private void requestStorageAccess() {
        if (Build.VERSION.SDK_INT >= 30) {
            Intent intent = new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION);
            intent.setData(Uri.parse("package:" + getPackageName()));
            try {
                startActivity(intent);
            } catch (Exception e) {
                startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
            }
        } else {
            // Android 7-10: reading and writing the game folder (limit_adjuster.ini, modloader.ini) need both
            requestPermissions(StorageAccess.requested(Build.VERSION.SDK_INT), REQUEST_STORAGE);
        }
    }

    private void showStorageDialog() {
        dismissDialog();
        dialog = new AlertDialog.Builder(this)
                .setTitle("Storage access")
                .setMessage("GTA Extreme Indonesia reads your own game files from:\n\n" + currentDir().getAbsolutePath()
                        + (Build.VERSION.SDK_INT >= 30 ? "\n\nAndroid needs \"All files access\" for that folder."
                        : "\n\nAndroid needs storage read and write access for that folder."))
                .setPositiveButton("Grant", (d, w) -> {
                    dialog = null;
                    requestStorageAccess();
                })
                .setNegativeButton("Not now", (d, w) -> dialog = null)
                .setCancelable(true)
                .show();
    }

    private void showFilesDialog(File dir) {
        dismissDialog();
        dialog = new AlertDialog.Builder(this)
                .setTitle("Game files needed")
                .setMessage("The APK does not include the game.\n\n"
                        + "Copy your own GTA Extreme Indonesia v7.1 folder (GTA San Andreas PC v1.0) anywhere you like, "
                        + "then point the port at it. The default is:\n\n"
                        + dir.getAbsolutePath()
                        + "\n\nThe folder must contain models/, data/, audio/, anim/, text/ and movies/ "
                        + "(at least models/gta3.img and data/gta.dat, in any letter case: MODELS/GTA3.IMG is fine).\n\n"
                        + "Use a USB cable from a PC or a file manager to copy them, then tap Recheck. "
                        + "If you already put them somewhere else, tap Choose folder.")
                .setPositiveButton("Recheck", (d, w) -> {
                    dialog = null;
                    updateStatus();
                })
                .setNeutralButton("Choose folder", (d, w) -> {
                    dialog = null;
                    showFolderPicker();
                })
                .setNegativeButton("Close", (d, w) -> dialog = null)
                .setCancelable(true)
                .show();
    }

    private void dismissDialog() {
        if (dialog != null) {
            dialog.dismiss();
            dialog = null;
        }
    }

    // ---- choosing the game folder ----------------------------------------

    /** Where the picker opens: the current folder, its nearest existing parent, or storage. */
    private File pickerStart() {
        File dir = currentDir();
        while (dir != null && !dir.isDirectory())
            dir = dir.getParentFile();
        if (dir == null)
            dir = Environment.getExternalStorageDirectory();
        return dir;
    }

    private void showFolderPicker() {
        dismissDialog();
        new FolderPicker().show(pickerStart());
    }

    /**
     * The game folder if it is already somewhere obvious, so a player who
     * extracted the files into Download or made "GTA San Andreas" does not have
     * to type the path. Looks at the usual names first, then one level deep.
     */
    private File findGameFolder() {
        File ext = Environment.getExternalStorageDirectory();
        String[] names = {"GTA-SA", "GTA SA", "GTA San Andreas", "GTASA", "gta-sa",
                "gta sa", "GTA_SA", "San Andreas", "GTA", "gtasa"};
        // GTA IND's own folder names win over a stock game
        String[] preferred = {"gtaind", "GTAIND", "GTA-IND", "GTA Extreme Indonesia"};
        List<File> candidates = new ArrayList<File>();
        for (String parent : new String[]{"", "Download", "Documents", "Games"}) {
            File dir = parent.isEmpty() ? ext : new File(ext, parent);
            for (String name : preferred)
                candidates.add(new File(dir, name));
        }
        candidates.add(ext);
        for (String name : names)
            candidates.add(new File(ext, name));
        for (String parent : new String[]{"Download", "Documents", "Games", "GTA"}) {
            File dir = new File(ext, parent);
            candidates.add(dir);
            for (String name : names)
                candidates.add(new File(dir, name));
        }
        for (File dir : candidates) {
            if (dir.isDirectory() && gameFilesPresent(dir))
                return dir;
        }
        int[] budget = {300};
        for (String parent : new String[]{"", "Download", "Documents"}) {
            File found = scanForGameFolder(parent.isEmpty() ? ext : new File(ext, parent), 1, budget);
            if (found != null)
                return found;
        }
        return null;
    }

    private static boolean skipWhenScanning(String name) {
        return name.startsWith(".") || name.equals("Android") || name.equals("DCIM")
                || name.equals("Music") || name.equals("Movies") || name.equals("Pictures")
                || name.equals("Podcasts") || name.equals("Ringtones") || name.equals("Alarms")
                || name.equals("Notifications") || name.equals("Recordings");
    }

    private File scanForGameFolder(File dir, int depth, int[] budget) {
        File[] entries = dir.listFiles();
        if (entries == null)
            return null;
        for (File entry : entries) {
            if (budget[0]-- <= 0)
                return null;
            String name = entry.getName();
            if (!entry.isDirectory() || skipWhenScanning(name))
                continue;
            if (gameFilesPresent(entry))
                return entry;
            if (depth > 0) {
                File found = scanForGameFolder(entry, depth - 1, budget);
                if (found != null)
                    return found;
            }
        }
        return null;
    }

    /** Prefills the field when the saved folder is wrong but the files are somewhere obvious. */
    private boolean autoDetectGameFolder() {
        if (dirField == null)
            return false;
        if (gameFilesPresent(currentDir()))
            return true;
        File found = findGameFolder();
        if (found == null)
            return false;
        dirField.setText(found.getAbsolutePath());
        Toast.makeText(this, "Found the game files in " + found.getAbsolutePath(),
                Toast.LENGTH_LONG).show();
        return true;
    }

    /** A simple in-app folder browser, so nobody has to type a path by hand. */
    private final class FolderPicker {
        private final File[] dir = new File[1];
        private final List<File> children = new ArrayList<File>();
        private TextView pathView;
        private TextView stateView;
        private ArrayAdapter<String> adapter;

        void show(File start) {
            dir[0] = start;

            LinearLayout layout = new LinearLayout(GateActivity.this);
            layout.setOrientation(LinearLayout.VERTICAL);
            layout.setPadding(dp(20), dp(10), dp(20), dp(0));

            pathView = text("", 14, 0xFFE8ECEE, true);
            stateView = text("", 12, 0xFF9AA4AA, false);
            stateView.setPadding(0, dp(2), 0, dp(8));

            LinearLayout nav = new LinearLayout(GateActivity.this);
            nav.setOrientation(LinearLayout.HORIZONTAL);
            Button up = new Button(GateActivity.this);
            up.setText("Up");
            up.setOnClickListener(new View.OnClickListener() {
                @Override
                public void onClick(View v) {
                    File parent = dir[0].getParentFile();
                    if (parent != null) {
                        dir[0] = parent;
                        refresh();
                    }
                }
            });
            Button newFolder = new Button(GateActivity.this);
            newFolder.setText("New folder");
            newFolder.setOnClickListener(new View.OnClickListener() {
                @Override
                public void onClick(View v) {
                    newFolderDialog();
                }
            });
            LinearLayout.LayoutParams half = new LinearLayout.LayoutParams(0,
                    ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
            half.setMargins(0, 0, dp(8), 0);
            nav.addView(up, half);
            nav.addView(newFolder, new LinearLayout.LayoutParams(0,
                    ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

            adapter = new ArrayAdapter<String>(GateActivity.this,
                    android.R.layout.simple_list_item_1);
            ListView list = new ListView(GateActivity.this);
            list.setAdapter(adapter);
            list.setOnItemClickListener((parent, view, position, id) -> {
                if (position >= 0 && position < children.size()) {
                    dir[0] = children.get(position);
                    refresh();
                }
            });

            layout.addView(pathView, matchWrap());
            layout.addView(stateView, matchWrap());
            layout.addView(nav, matchWrap());
            layout.addView(list, new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, dp(250)));

            dialog = new AlertDialog.Builder(GateActivity.this)
                    .setTitle("Choose the game folder")
                    .setView(layout)
                    .setPositiveButton("Use this folder", (d, w) -> {
                        dialog = null;
                        dirField.setText(dir[0].getAbsolutePath());
                        updateStatus();
                    })
                    .setNegativeButton("Cancel", (d, w) -> dialog = null)
                    .setCancelable(true)
                    .create();
            dialog.show();
            refresh();
        }

        void refresh() {
            pathView.setText(dir[0].getAbsolutePath());
            boolean valid = gameFilesPresent(dir[0]);
            stateView.setText(valid
                    ? "Game files found here \u2713"
                    : "No models/gta3.img and data/gta.dat here yet");
            stateView.setTextColor(valid ? 0xFF9BE59B : 0xFF9AA4AA);

            children.clear();
            adapter.clear();
            File[] entries = dir[0].listFiles();
            if (entries == null) {
                adapter.add("Cannot read this folder \u2014 grant storage access first");
                adapter.notifyDataSetChanged();
                return;
            }
            List<File> dirs = new ArrayList<File>();
            for (File entry : entries) {
                if (entry.isDirectory() && !entry.getName().startsWith("."))
                    dirs.add(entry);
            }
            Collections.sort(dirs, new Comparator<File>() {
                @Override
                public int compare(File a, File b) {
                    return a.getName().compareToIgnoreCase(b.getName());
                }
            });
            if (dirs.size() > 300)
                dirs = dirs.subList(0, 300);
            children.addAll(dirs);
            for (File d : children) {
                adapter.add(d.getName()
                        + (gameFilesPresent(d) ? "    \u2713 game files" : ""));
            }
            adapter.notifyDataSetChanged();
        }

        void newFolderDialog() {
            final EditText input = new EditText(GateActivity.this);
            input.setSingleLine(true);
            input.setHint("Folder name, e.g. GTA-SA");
            new AlertDialog.Builder(GateActivity.this)
                    .setTitle("New folder in " + dir[0].getName())
                    .setView(input)
                    .setPositiveButton("Create", (d, w) -> {
                        String name = input.getText().toString().trim();
                        if (name.isEmpty())
                            return;
                        File created = new File(dir[0], name);
                        if (created.isDirectory() || created.mkdir()) {
                            dir[0] = created;
                            refresh();
                        } else {
                            Toast.makeText(GateActivity.this,
                                    "Could not create the folder here. Grant storage access "
                                            + "or pick another place.",
                                    Toast.LENGTH_LONG).show();
                        }
                    })
                    .setNegativeButton("Cancel", null)
                    .show();
        }
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] results) {
        super.onRequestPermissionsResult(requestCode, permissions, results);
        if (requestCode == REQUEST_STORAGE) {
            warnScopedStorage();
            updateStatus();
        }
    }
}
