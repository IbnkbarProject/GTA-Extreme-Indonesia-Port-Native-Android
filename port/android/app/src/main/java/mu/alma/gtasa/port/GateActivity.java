package mu.alma.gtasa.port;

import android.Manifest;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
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
    // v1.1.0 (55) P06: the archive the player picks for INSTALL MOD (Storage Access Framework)
    private static final int REQUEST_INSTALL_ARCHIVE = 2;
    // v1.1.0 (55) P07: a profile exported to / imported from a file the player picks
    private static final int REQUEST_EXPORT_PROFILE = 3;
    // v1.1.0 (55) P08: the Save Manager's ZIPs and the diagnostic log
    private static final int REQUEST_EXPORT_BACKUP = 5;
    private static final int REQUEST_IMPORT_BACKUP = 6;
    private static final int REQUEST_EXPORT_DIAGNOSTIC = 7;
    private static final int REQUEST_IMPORT_PROFILE = 4;
    // EOL (65) P02: optional offline GGUF model import & lazy Android 13+ notification permission
    private static final int REQUEST_IMPORT_AI_MODEL = 8;
    private static final int REQUEST_POST_NOTIFICATIONS = 9;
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
    // v1.1.0 (55) P04: the Game Library (installations.json) and the settings' sub-pages (shown instead of a tab)
    private GameInstallationRegistry library;
    private LinearLayout subPage;
    private Runnable subPageRefresh;
    private TextView librarySummary;
    private final java.util.concurrent.ExecutorService libraryWork =
            java.util.concurrent.Executors.newSingleThreadExecutor();
    private final android.util.LruCache<String, android.graphics.Bitmap> covers =
            new android.util.LruCache<String, android.graphics.Bitmap>(4 << 20) {
                @Override
                protected int sizeOf(String key, android.graphics.Bitmap value) {
                    return value.getByteCount();
                }
            };
    static final String KEY_LAUNCH_STARTED = "launch_started_at";
    static final String KEY_LAUNCH_INSTALLATION = "launch_installation";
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
    // v1.0.0: the keyboard panel's layout (v1.1.0: QWERTY / NUM/FN) and Auto Aim
    private LauncherUi.Chips kbModeChips;
    private Switch autoAimSwitch;
    private Switch sniperToggleSwitch;  // v1.0.4 (v54)
    private LauncherUi.Chips gfxPresetChips, drawDistChips, texCapChips, trafficChips, hudStyleChips;
    private Switch postFxSwitch, plantsSwitch, reflectionsSwitch, atcSwitch, resyncSwitch;
    private TextView gfxPresetNote;
    private boolean applyingGfx;          // a preset is setting the knobs: they do not re-mark the preset
    // v1.1.0 (55) P02: AUTO is the choice (the knobs are its pick's); its pick for the current game folder, cached
    private boolean gfxAuto;
    private LauncherSettings.AutoPick autoPick;
    private String autoPickDir;
    private Switch adaptiveSwitch, dynamicScale, nativeHud;
    private LauncherUi.Chips upscaleMode, scaleFps, gameAspect;
    private LauncherUi.Slider scaleSharpness;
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
    private Switch driverViewSwitch, missionRetrySwitch;
    // v1.1.0 (56) P08: BENTUK MINIMAP (RadarShapeSetting), per installation, in place of v55's Rectangular radar
    private LauncherUi.Chips radarShapeChips;
    private TextView radarShapeStatus;
    // v1.1.0 (56) P11B: KECERAHAN (GameBrightness): the game's own brightness in the installation's gta_sa.set
    private LauncherUi.Chips brightnessChips;
    private LauncherUi.Slider brightnessRow;
    private LauncherUi.Slider worldWidthRow, carFillRow;
    private TextView brightnessStatus;
    private boolean brightnessChanged;  // moved since the file was read: written on APPLY & SAVE, never otherwise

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
        // v1.1.0 (55) P04: the Game Library; v1.0.4's single game folder becomes its first installation
        library = GameInstallationRegistry.load(getFilesDir(),
                prefs.getString(LauncherSettings.KEY_DIR, LauncherSettings.DEFAULT_DIR),
                GameInstallationRegistry.RANDOM_IDS);
        if (library.loaded != GameInstallationRegistry.Loaded.FILE)
            saveLibrary();
        if (library.loaded == GameInstallationRegistry.Loaded.BACKUP)
            Toast.makeText(this, "Game Library dipulihkan dari cadangan (installations.json.bak)",
                    Toast.LENGTH_LONG).show();
        migrateRadarShape();
        GameInstallationRegistry.Installation activeAtStart = library.active();
        if (activeAtStart != null)
            prefs.edit().putString(LauncherSettings.KEY_DIR, activeAtStart.path).commit();
        setContentView(buildScreens());
        // the automatic search only fills in a first folder: a library's active folder that went missing is the
        // player's to fix (PLAY shows the recovery dialog), never silently swapped for another
        boolean firstRun = library.loaded != GameInstallationRegistry.Loaded.FILE
                && library.loaded != GameInstallationRegistry.Loaded.BACKUP;
        if (firstRun && autoDetectGameFolder()) {
            prefs.edit().putString(LauncherSettings.KEY_DIR, dirField.getText().toString().trim()).commit();
            adoptFieldIntoLibrary();
        }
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
        UpdateChecker.check(prefs, versionName() + "+" + installedVersionCode(), manual, new UpdateChecker.Listener() {
            @Override
            public void done(final UpdateChecker.Release release) {
                handler.post(new Runnable() {
                    @Override
                    public void run() {
                        if (isFinishing() || isDestroyed())
                            return;
                        if (manual && updateNote != null)
                            updateNote.setText(release != null ? "Versi baru: " + release.version.label()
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
        notePlayTime();
        immersive();
        updateStatus();
        registerAsiDownloadReceiver();
        handler.removeCallbacks(heroRotate);
        handler.postDelayed(heroRotate, HERO_ROTATE_MS);
    }

    @Override
    protected void onPause() {
        super.onPause();
        handler.removeCallbacks(heroRotate);
        unregisterAsiDownloadReceiver();
        // staged settings wait for APPLY & SAVE; outside the settings screen the controls already match the prefs
        if (!settingsShown || !isDirty())
            saveSettings();
        dismissDialog();
    }

    @Override
    protected void onDestroy() {
        playReleaseGate.markDestroyed();
        unregisterAsiDownloadReceiver();
        if (asiAiClient != null) {
            asiAiClient.releaseBeforePlay(null);
            asiAiClient = null;
        }
        super.onDestroy();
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
        subPage = pane();
        subPage.setVisibility(View.GONE);
        tabPanes[TAB_GENERAL] = buildGeneral();
        tabPanes[TAB_GRAPHICS] = buildGraphics();
        tabPanes[TAB_MODS] = buildMods();
        tabPanes[TAB_CONTROLS] = buildControls();
        tabPanes[TAB_ABOUT] = buildAbout();
        for (View pane : tabPanes)
            panes.addView(pane, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.WRAP_CONTENT));
        panes.addView(subPage, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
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

    // Standalone actions have no buttonRow to give them a touch target.
    private void addFullWidthAction(LinearLayout parent, TextView button) {
        LinearLayout.LayoutParams params = ui.matchWrap();
        params.topMargin = ui.sdp(8);
        params.bottomMargin = ui.sdp(2);
        parent.addView(button, params);
    }

    private LinearLayout buttonRow(TextView... buttons) {
        LinearLayout row = new LinearLayout(this);
        row.setPadding(0, ui.sdp(8), 0, ui.sdp(2));
        for (int i = 0; i < buttons.length; i++) {
            LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(0, ui.dp(48), 1f);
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

        // v1.1.0 (55) P04: the Game Library: the active installation and the way to the list
        LinearLayout gameCard = ui.card();
        ui.cardTitle(gameCard, "GAME", "Game Library: several game folders (GTA Extreme Indonesia, a clean GTA SA, "
                + "...), each with its own mods, saves and HUD.");
        librarySummary = ui.text("", 12f, LauncherUi.TEXT_DIM, false);
        librarySummary.setPadding(0, ui.sdp(6), 0, 0);
        gameCard.addView(librarySummary);
        TextView openLibrary = ui.button("GAME LIBRARY", LauncherUi.BUTTON_PRIMARY);
        openLibrary.setOnClickListener(v -> openGameLibrary());
        // v1.1.0 (55) P08: the saves, DYOM, HUD and profiles of the active installation, and how its sessions ended
        TextView openSaves = ui.button("SAVE MANAGER", LauncherUi.BUTTON_SECONDARY);
        openSaves.setOnClickListener(v -> openSaveManager());
        TextView openRecovery = ui.button("CRASH RECOVERY", LauncherUi.BUTTON_SECONDARY);
        openRecovery.setOnClickListener(v -> openCrashRecovery());
        gameCard.addView(buttonRow(openLibrary, openSaves, openRecovery), ui.matchWrap());
        addCard(pane, gameCard);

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
        folder.addView(recheck, ui.matchWrap());
        addCard(pane, folder);

        LinearLayout game = ui.card();
        ui.cardTitle(game, "IN GAME", null);
        fpsSwitch = ui.toggle(true);
        game.addView(ui.switchRow("Show FPS counter", "A small counter in the top-left corner.", fpsSwitch));
        soundSwitch = ui.toggle(true);
        game.addView(ui.switchRow("Sound", "Turn off only if the game freezes while a cutscene or the radio "
                + "loads: the audio engine then runs silently.", soundSwitch));
        addCard(pane, game);

        // v1.1.0 (55) P03: the MUSIC & LOG card is gone. The log goes to the developer from ABOUT (Lapor Bug ke
        // Developer, with COPY LOG as its fallback); the player's own music stays in <game folder>/user/User Tracks,
        // which the game itself makes and reads (nothing there is touched)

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
        gfxPresetChips.add("AUTO", "by this phone", LauncherSettings.GFX_AUTO);
        gfxPresetChips.add("KENTANG (FPS)", "low-end, 40+ fps", LauncherSettings.GFX_POTATO);
        gfxPresetChips.add("SEIMBANG", "default", LauncherSettings.GFX_BALANCED);
        gfxPresetChips.add("TINGGI", "PC look", LauncherSettings.GFX_HIGH);
        gfxPresetChips.add("CUSTOM", "your mix", LauncherSettings.GFX_CUSTOM);
        gfxPresetChips.onChange = () -> applyGraphicsPreset((String) gfxPresetChips.value());
        perf.addView(gfxPresetChips.view, ui.matchWrap());
        gfxPresetNote = ui.text("", 11f, LauncherUi.TEXT_FAINT, false);
        gfxPresetNote.setPadding(0, ui.sdp(4), 0, 0);
        perf.addView(gfxPresetNote);
        // v1.1.0 (55) P02: EXPERIMENTAL, off for every preset (AUTO included): separate from AUTO's one-time pick
        perf.addView(ui.divider());
        adaptiveSwitch = ui.toggle(false);
        perf.addView(ui.switchRow("Adaptive quality (EXPERIMENTAL)", "While playing, lowers the draw distance and "
                + "grass a step when the frame rate stays low for 10 s (and back when it recovers), at most once in "
                + "30 s; never in cutscenes, menus or DYOM. Off by default.", adaptiveSwitch));
        addCard(pane, perf);

        // v1.1.0 (55) P09: the Performance Monitor (off by default; the FPS counter stays as it is)
        LinearLayout monitor = ui.card();
        ui.cardTitle(monitor, "PERFORMANCE MONITOR", "Overlay ringan dari pengukuran game: FPS, waktu frame, P95/P99, "
                + "RAM, streaming, CLEO/Lua, pool. Yang tidak terukur tertulis N/A (tidak ada angka GPU/VRAM/suhu). "
                + "MATI = tidak ada kerja sama sekali. Bisa diubah langsung di PENGATURAN dalam game.");
        monitor.addView(perfChips(PerfMonitor.MODE_LABELS, LauncherSettings.KEY_PERF_MODE, PerfMonitor.OFF, null),
                ui.matchWrap());
        monitor.addView(ui.caps("POSISI", 10.5f, LauncherUi.TEXT_FAINT));
        monitor.addView(perfChips(PerfMonitor.CORNER_LABELS, LauncherSettings.KEY_PERF_CORNER, 0, null),
                ui.matchWrap());
        monitor.addView(ui.caps("UKURAN \u00b7 OPASITAS \u00b7 INTERVAL", 10.5f, LauncherUi.TEXT_FAINT));
        monitor.addView(perfChips(PerfMonitor.SIZE_LABELS, LauncherSettings.KEY_PERF_SIZE, 0, null), ui.matchWrap());
        monitor.addView(perfChips(new String[]{"50%", "75%", "100%"}, LauncherSettings.KEY_PERF_OPACITY, 1, null),
                ui.matchWrap());
        monitor.addView(perfChips(new String[]{"0,5 s", "1 s", "2 s"}, LauncherSettings.KEY_PERF_INTERVAL, 1000,
                PerfMonitor.INTERVALS_MS), ui.matchWrap());
        TextView report = ui.button("SALIN LAPORAN TERAKHIR", LauncherUi.BUTTON_SECONDARY);
        report.setOnClickListener(v -> copyPerfReport());
        monitor.addView(buttonRow(report), ui.matchWrap());
        addCard(pane, monitor);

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
        display.addView(ui.caps("UPSCALING 3D", 11f, LauncherUi.TEXT_FAINT));
        upscaleMode = new LauncherUi.Chips(ui);
        upscaleMode.add("OFF", "klasik", "0");
        upscaleMode.add("BILINEAR", "ringan", "1");
        upscaleMode.add("SHARP", "bilinear", "2");
        upscaleMode.add("FSR 1.0", "GPU kuat", "3");
        upscaleMode.onChange = this::paintResolution;
        display.addView(upscaleMode.view, ui.matchWrap());
        scaleSharpness = ui.slider(display, "Ketajaman Sharp / FSR", 0, 100, 5, 35);
        nativeHud = ui.toggle(true);
        display.addView(ui.switchRow("HUD resolusi asli", "Saat upscaling aktif, gambar peta dan teks setelah 3D diperbesar.", nativeHud));
        dynamicScale = ui.toggle(false);
        display.addView(ui.switchRow("Resolusi dinamis", "Perlu upscaling. Sesuaikan skala 3D antara 40% dan pilihan di atas mengikuti waktu frame. Sesuaikan target dengan batas FPS.", dynamicScale));
        scaleFps = new LauncherUi.Chips(ui);
        for (String fps : new String[]{"30", "45", "60", "90"}) scaleFps.add(fps, "FPS", fps);
        display.addView(scaleFps.view, ui.matchWrap());
        display.addView(ui.divider());
        display.addView(ui.caps("SHADOWS", 10.5f, LauncherUi.TEXT_FAINT));
        shadowChips = new LauncherUi.Chips(ui);
        shadowChips.add("LOW", "contact", "low");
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
        buildBrightness(display);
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
        display.addView(ui.caps("RASIO ASPEK GAME", 11f, LauncherUi.TEXT_FAINT));
        gameAspect = new LauncherUi.Chips(ui);
        for (int i=0; i<LauncherSettings.ASPECTS.length; i++)
            gameAspect.add(i==0 ? "AUTO" : LauncherSettings.RATIOS[i], "", LauncherSettings.ASPECTS[i]);
        display.addView(gameAspect.view, ui.matchWrap());
        worldWidthRow = ui.slider(display, "Lebar tampilan 3D", 80, 135, 1, 100);
        display.addView(ui.text("100% normal. Geser ke kanan agar objek lebih lebar dan gepeng. "
                + "Aktif saat Widescreen fix menyala.", 12, LauncherUi.TEXT_FAINT, false));
        widescreenSwitch.setOnCheckedChangeListener((button, on) -> worldWidthRow.bar.setEnabled(on));
        carFillRow = ui.slider(display, "Cahaya cat kendaraan", 0, 100, 5, 100);
        display.addView(ui.text("0% seperti v56, 100% memakai tambahan cahaya versi PC. "
                + "Aktif pada material mengilap saat Reflections menyala.", 12, LauncherUi.TEXT_FAINT, false));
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
        // v1.1.0 (55) P05: KELOLA MOD: the Plugin Manager (later phases add the installer, profiles, ...)
        LinearLayout manage = ui.card();
        ui.cardTitle(manage, "KELOLA MOD", "Plugin, skrip CLEO dan Lua yang ada di folder game: status, izin, "
                + "aktif/nonaktif dan laporan kompatibilitas. Tidak ada file yang dijalankan saat dipindai.");
        TextView plugins = ui.button("PLUGIN & KOMPATIBILITAS", LauncherUi.BUTTON_PRIMARY);
        plugins.setOnClickListener(v -> openPluginManager());
        manage.addView(buttonRow(plugins), ui.matchWrap());
        // v1.1.0 (55) P06: the installer (ZIP / RAR / 7Z) and what it installed
        TextView install = ui.button("INSTALL MOD (ZIP/RAR/7Z)", LauncherUi.BUTTON_PRIMARY);
        install.setOnClickListener(v -> pickModArchive());
        TextView installedMods = ui.button("MOD TERPASANG", LauncherUi.BUTTON_SECONDARY);
        installedMods.setOnClickListener(v -> openInstalledMods());
        manage.addView(buttonRow(install, installedMods), ui.matchWrap());
        // v1.1.0 (55) P07: profiles (modloader.ini) and what the packs of one fight over
        TextView profiles = ui.button("PROFIL & KONFLIK", LauncherUi.BUTTON_SECONDARY);
        profiles.setOnClickListener(v -> openProfiles());
        // v1.1.0 (55) P10: the MoonLoader scripts (static analysis, switches, the last session's state)
        TextView lua = ui.button("MOONLOADER (LUA)", LauncherUi.BUTTON_SECONDARY);
        lua.setOnClickListener(v -> openLuaManager());
        manage.addView(buttonRow(profiles, lua), ui.matchWrap());
        // v1.1.0 (55) P11: the native plugins (.so/.asi): the inspector's report and the PoC plugin's switch
        TextView asi = ui.button("ASI (EKSPERIMENTAL)", LauncherUi.BUTTON_SECONDARY);
        asi.setOnClickListener(v -> openAsiManager());
        // EOL (65) P11: optional offline AI Native ASI Porter (never blocks PLAY, default Mode 1: Tanpa AI)
        TextView aiPorter = ui.button("AI NATIVE ASI PORTER", LauncherUi.BUTTON_PRIMARY);
        aiPorter.setOnClickListener(v -> openAsiPorter());
        manage.addView(buttonRow(asi, aiPorter), ui.matchWrap());
        addFullWidthAction(manage, doctorButton("DIAGNOSIS & PERBAIKAN MOD", this::openModDoctor));
        addCard(pane, manage);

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
        // v1.1.0 (56) P08: where v55's Rectangular radar switch was: OTOMATIS (by the hud.txd the game opens),
        // BULAT or KOTAK, for the active installation
        engine.addView(ui.caps("BENTUK MINIMAP", 10.5f, LauncherUi.TEXT_FAINT));
        radarShapeChips = new LauncherUi.Chips(ui);
        radarShapeChips.add("OTOMATIS", "sesuai HUD game", RadarShapeSetting.AUTO);
        radarShapeChips.add("BULAT", "original", RadarShapeSetting.ROUND);
        radarShapeChips.add("KOTAK", "rectangular", RadarShapeSetting.SQUARE);
        radarShapeChips.onChange = this::refreshRadarShapeStatus;
        engine.addView(radarShapeChips.view, ui.matchWrap());
        radarShapeStatus = ui.text("", 11.5f, LauncherUi.TEXT_DIM, false);
        engine.addView(radarShapeStatus, ui.matchWrap());
        driverViewSwitch = ui.toggle(true);
        engine.addView(ui.switchRow("Driver view (1st person)", "One more step of the camera button in a car; "
                + "drag to look around.", driverViewSwitch));
        missionRetrySwitch = ui.toggle(false);
        engine.addView(ui.switchRow("Mission retry popup", "Offers to restart a failed story mission (never "
                + "the intro or DYOM). Off keeps free roam and CLEO uninterrupted.", missionRetrySwitch));
        engine.addView(ui.divider());
        ui.cardTitle(engine, "Patch PC Bawaan Aktif", "SilentPatch • Widescreen Fix + Hor+ • Flickr Fix (12K) • "
                + "Limit Adjuster • High-FPS Physics Guard. Sesuai pengaturan • IMFX, Bentuk Minimap, DriverView.");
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
                .putExtra("radar_shape", RadarShapeSetting.preview(selectedRadarShape(), radarShapeCache(),
                        radarRectAsiThere()))
                .putExtra("scale", scaleRow.get() / 100f)
                .putExtra("keyboard", keyboardButtonSwitch.isChecked())
                .putExtra("toolbar", toolbarSwitch.isChecked())));
        addFullWidthAction(touch, edit);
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
        sniperToggleSwitch = ui.toggle(false);
        camera.addView(ui.switchRowWithState("Toggle Scope Sniper", "Ketuk tombol bidik sekali untuk mempertahankan "
                + "scope sniper. Ketuk lagi untuk keluar.", sniperToggleSwitch));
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
                + "trademarks of Take-Two Interactive; this project is not affiliated with them.\n\n"
                // v1.1.0 (55) P06: the installer's archive reader, built from the pinned upstream releases
                + "INSTALL MOD reads archives with libarchive 3.8.11 (BSD-2-Clause, Tim Kientzle and contributors) "
                + "and liblzma from XZ Utils 5.8.5 (0BSD); their licence texts are in the APK "
                + "(assets/libarchive-license.txt, assets/xz-license.txt).", 12f,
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
        LinearLayout updateRow = aboutRow("Cek Update", "Versi terpasang " + ("EOL".equals(versionName())
                ? "EOL (End of Life)" : "v" + versionName()) + " \u2022 GitHub Releases",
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
        row.addView(button, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ui.dp(48)));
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
        if (subPage != null) {
            subPage.setVisibility(View.GONE);
            subPageRefresh = null;
        }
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
        gameAspect.selectValue("full");
        worldWidthRow.set(100);
        carFillRow.set(100);
        upscaleMode.selectValue("0");
        nativeHud.setChecked(true);
        dynamicScale.setChecked(false);
        scaleSharpness.set(35);
        scaleFps.selectValue("30");
        imfxSwitch.setChecked(true);
        radarShapeChips.selectValue(RadarShapeSetting.AUTO);
        refreshRadarShapeStatus();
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
                driverViewSwitch, missionRetrySwitch, controlsSwitch, toolbarSwitch, invertXSwitch,
                invertYSwitch, gamepadSwitch, keyboardButtonSwitch, autoAimSwitch, sniperToggleSwitch})
            s.append(t.isChecked() ? '1' : '0');
        s.append('|').append(style.value()).append('|').append(steering.value()).append('|')
                .append(kbModeChips.value()).append('|').append(radarShapeChips.value());
        s.append('|').append(brightnessRow.get());
        s.append('|').append(gameAspect.value()).append('|').append(worldWidthRow.get()).append('|').append(carFillRow.get());
        s.append('|').append(scaleRow.get()).append('|').append(opacityRow.get()).append('|').append(lookRow.get())
                .append('|').append(radarRow.get());
        s.append('|').append(shadowChips.value()).append('|').append(resolutionChips.value());
        s.append('|').append(drawDistChips.value()).append('|').append(texCapChips.value()).append('|')
                .append(trafficChips.value()).append('|').append(postFxSwitch.isChecked()).append(plantsSwitch.isChecked())
                .append(reflectionsSwitch.isChecked()).append(atcSwitch.isChecked()).append(resyncSwitch.isChecked());
        s.append('|').append(selectedStreaming()).append('|').append(selectedHudStyle());
        s.append('|').append(upscaleMode.value()).append('|').append(scaleFps.value())
                .append('|').append(scaleSharpness.get()).append(dynamicScale.isChecked()).append(nativeHud.isChecked());
        s.append('|').append(gfxAuto).append(adaptiveSwitch.isChecked());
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
        gameAspect.selectValue(prefs.getString(LauncherSettings.ASPECT, "full"));
        worldWidthRow.set(prefs.getInt(LauncherSettings.KEY_WORLD_WIDTH, 100));
        worldWidthRow.bar.setEnabled(widescreenSwitch.isChecked());
        upscaleMode.selectValue(prefs.getString("upscale_mode", "0"));
        scaleFps.selectValue(prefs.getString("upscale_fps", "30"));
        scaleSharpness.set(prefs.getInt("upscale_sharpness", 35));
        dynamicScale.setChecked(prefs.getBoolean("upscale_dynamic", false));
        nativeHud.setChecked(prefs.getBoolean("upscale_hud", true));
        carFillRow.set(prefs.getInt(LauncherSettings.KEY_CAR_FILL, 100));
        imfxSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_IMFX, true));
        loadRadarShape();
        loadBrightness();
        driverViewSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_DRIVER_VIEW, true));
        missionRetrySwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_MISSION_RETRY, false));
        style.selectValue(prefs.getString(LauncherSettings.STYLE, LauncherSettings.MOBILE));
        steering.selectValue(prefs.getString(LauncherSettings.STEER, LauncherSettings.ANALOG));
        controlsSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_CONTROLS, true));
        toolbarSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_MOD_TOOLBAR, true));
        keyboardButtonSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_KEYBOARD_BUTTON, true));
        // v1.1.0 (55) P03: RINGKAS is gone: a saved "compact" (or nothing, or anything unknown) is QWERTY, written
        // back once; the keyboard's place, the HUD and the shortcuts are not touched
        String savedKbMode = prefs.getString(LauncherSettings.KEY_KB_MODE, null);
        if (KeyboardModes.needsRewrite(savedKbMode))
            prefs.edit().putString(LauncherSettings.KEY_KB_MODE, KeyboardModes.normalize(savedKbMode)).apply();
        kbModeChips.selectValue(KeyboardModes.normalize(savedKbMode));
        radarRow.set(RadarScale.clampPercent(prefs.getInt(RadarScale.KEY, RadarScale.DEFAULT_PERCENT)));
        autoAimSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_AUTO_AIM, true));
        sniperToggleSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_TOGGLE_SNIPER_SCOPE, false));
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
        // v1.1.0 (55) P02: a fresh install (no preset saved) starts on AUTO; a saved AUTO is picked again for this
        // phone (the GPU is known after a first session) unless its knobs were changed since; any other saved choice
        // stays as it is
        boolean freshGraphics = !prefs.contains(LauncherSettings.KEY_GFX_PRESET);
        gfxAuto = prefs.getBoolean(LauncherSettings.KEY_GFX_AUTO, freshGraphics);
        adaptiveSwitch.setChecked(prefs.getBoolean(LauncherSettings.KEY_ADAPTIVE, false));
        if (gfxAuto && (freshGraphics || !LauncherSettings.GFX_CUSTOM.equals(presetOfCurrent())))
            applyGraphicsPreset(LauncherSettings.GFX_AUTO);
        else
            gfxAuto = false;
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
        refreshLibrarySummary();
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

    /** v1.1.0 (55) P02: AUTO's pick for this phone and the game folder's last session's GPU (cached per folder). */
    private LauncherSettings.AutoPick autoPick() {
        String dir = currentDir().getAbsolutePath();
        if (autoPick == null || !dir.equals(autoPickDir)) {
            autoPickDir = dir;
            autoPick = LauncherSettings.autoPreset(deviceRamBytes(), lowRamDevice(), nativeWidth, nativeHeight,
                    LauncherSettings.lastRenderer(readLogTail(new File(dir, "port.log"), 256 * 1024)));
        }
        return autoPick;
    }

    /** The last `limit` bytes of a file as text, or null (the renderer line is near each session's start). */
    private static String readLogTail(File file, int limit) {
        if (!file.isFile())
            return null;
        try (java.io.RandomAccessFile in = new java.io.RandomAccessFile(file, "r")) {
            long length = in.length();
            int size = (int) Math.min(length, limit);
            byte[] bytes = new byte[size];
            in.seek(length - size);
            in.readFully(bytes);
            return new String(bytes, java.nio.charset.StandardCharsets.ISO_8859_1);
        } catch (IOException | RuntimeException e) {
            return null;
        }
    }

    /** A preset chip: every knob below it takes the preset's value. */
    private void applyGraphicsPreset(String name) {
        if (name == null || resolutionChips == null)
            return;
        // v1.1.0 (55) P02: AUTO applies its pick; CUSTOM keeps the knobs as they are
        if (LauncherSettings.GFX_CUSTOM.equals(name)) {
            gfxAuto = false;
            graphicsChanged();
            return;
        }
        gfxAuto = LauncherSettings.GFX_AUTO.equals(name);
        if (gfxAuto)
            name = autoPick().preset;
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
        // v1.1.0 (55) P02: AUTO stays the choice while the knobs are its pick's; a knob moved makes it a plain choice
        if (gfxAuto && !name.equals(autoPick().preset))
            gfxAuto = false;
        if (!gfxPresetChips.selectValue(gfxAuto ? LauncherSettings.GFX_AUTO : name))
            gfxPresetChips.select(-1);
        String autoLine = gfxAuto ? "AUTO for this phone (" + autoPick().reason + "). " : "";
        gfxPresetNote.setText(autoLine + (LauncherSettings.GFX_POTATO.equals(name)
                ? "Lowest load for Adreno 6xx / Mali-G5x: at most 480 lines, no shadows, post-FX, grass, "
                + "reflections or MSAA, 55% draw distance, 512 textures, light traffic."
                : LauncherSettings.GFX_HIGH.equals(name)
                ? "Everything on at full resolution: for a fast GPU."
                : LauncherSettings.GFX_BALANCED.equals(name)
                ? "At most 648 lines, low shadows, no post-FX or MSAA (the colour grade stays), 55% draw "
                + "distance; 512 textures on Mali / PowerVR."
                : "Custom: your own mix of the options below."));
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
        if (upscaleMode != null && !"0".equals(upscaleMode.value())) {
            resolutionNote.setText("3D maks. " + size[0] + " x " + size[1] + " ke layar " + nativeWidth + " x " + nativeHeight
                    + ". HP ringan: pilih Bilinear, 60-75%, 30 FPS. HUD asli perlu RAM ekstra. Pada 100% tidak ada pembesaran.");
            return;
        }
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
            checklist.addView(ui.check("MoonLoader • " + GameFolder.moonScripts(dir) + " skrip Lua di moonloader/ dan pack aktif", 0));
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
        // v1.1.0 (55) P04: the active installation's folder gone: the recovery dialog, never another folder silently
        if (!dir.isDirectory()) {
            showMissingFolder(library != null ? library.active() : null);
            return;
        }
        GameInstallationRegistry.Installation active = adoptFieldIntoLibrary();
        if (!gameFilesPresent(dir)) {
            fixSetup();
            return;
        }
        saveSettings();
        prepareGameFolder(dir);
        // v1.1.0 (55) P05: plugins and scripts never approved are shown first (off the UI thread), then launchNow
        checkPluginsThenLaunch(dir, active);
    }

    /** v1.1.0 (55) P04/P05: the launch itself, once the folder and the plugins are settled. */
    private void launchNow(File dir, GameInstallationRegistry.Installation active) {
        long now = System.currentTimeMillis();
        launch = LaunchConfiguration.create(active != null ? active.id : "", dir.getAbsolutePath(),
                active != null ? active.profile : "", safeModeOnce, installedVersionCode(), now);
        safeModeOnce = false;  // v1.1.0 (55) P08: Safe Mode is for one session only
        noAsiProfilesOnce = false;  // EOL (65) P14: one-session bypass flag reset after writing launcher.conf
        if (!writeLauncherConf(dir))
            return;
        // v1.1.0 (55) P08: the profile this session starts with, the last known good one if it ends well (a Safe
        // Mode session runs no mod code: it proves nothing of the profile)
        if (launch.safeMode)
            SessionTracker.forgetLaunchProfile(dir);
        else
            SessionTracker.rememberLaunchProfile(dir, launch.sessionId);
        if (!AtomicText.write(new File(getFilesDir(), LaunchConfiguration.FILE), launch.toJson()))
            android.util.Log.w("GateActivity", "launch.json not written: the game reads the Intent's copy");
        if (active != null) {
            library.markLaunched(active.id, now);
            saveLibrary();
            prefs.edit().putLong(KEY_LAUNCH_STARTED, now).putString(KEY_LAUNCH_INSTALLATION, active.id).commit();
        }
        startActivity(new Intent(this, GameActivity.class).putExtra(LaunchConfiguration.EXTRA, launch.toJson()));
    }

    /** v1.1.0 (55) P04: the launch PLAY is preparing (writeLauncherConf passes its ids to the game). */
    private LaunchConfiguration launch;

    @SuppressWarnings("deprecation")
    private int installedVersionCode() {
        try {
            return getPackageManager().getPackageInfo(getPackageName(), 0).versionCode;
        } catch (android.content.pm.PackageManager.NameNotFoundException e) {
            return 0;
        }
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
                .putBoolean(LauncherSettings.KEY_TOGGLE_SNIPER_SCOPE, sniperToggleSwitch.isChecked())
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
                .putBoolean(LauncherSettings.KEY_GFX_AUTO, gfxAuto)
                .putString("upscale_mode", (String) upscaleMode.value())
                .putString("upscale_fps", (String) scaleFps.value())
                .putInt("upscale_sharpness", scaleSharpness.get())
                .putBoolean("upscale_dynamic", dynamicScale.isChecked())
                .putBoolean("upscale_hud", nativeHud.isChecked())
                .putBoolean(LauncherSettings.KEY_ADAPTIVE, adaptiveSwitch.isChecked())
                .putString(LauncherSettings.KEY_HUD_STYLE, selectedHudStyle())
                .putInt(LauncherSettings.KEY_DRAW_DIST, selectedDrawDist())
                .putInt(LauncherSettings.KEY_TEX_CAP, selectedTexCap())
                .putString(LauncherSettings.KEY_TRAFFIC, selectedTraffic())
                .putBoolean(LauncherSettings.KEY_POSTFX, postFxSwitch.isChecked())
                .putBoolean(LauncherSettings.KEY_PLANTS, plantsSwitch.isChecked())
                .putBoolean(LauncherSettings.KEY_REFLECTIONS, reflectionsSwitch.isChecked())
                .putBoolean(LauncherSettings.KEY_ATC, atcSwitch.isChecked())
                .putBoolean(LauncherSettings.KEY_FADE_RESYNC, resyncSwitch.isChecked())
                .putString(RadarShapeSetting.key(activeInstallationId()), selectedRadarShape())
                .putBoolean(LauncherSettings.KEY_RADAR_RECT, RadarShapeSetting.legacyRect(selectedRadarShape()))
                .putBoolean(LauncherSettings.KEY_DRIVER_VIEW, driverViewSwitch.isChecked())
                .putBoolean(LauncherSettings.KEY_WIDESCREEN, widescreenSwitch.isChecked())
                .putString(LauncherSettings.ASPECT, (String) gameAspect.value())
                .putInt(LauncherSettings.KEY_WORLD_WIDTH, worldWidthRow.get())
                .putInt(LauncherSettings.KEY_CAR_FILL, carFillRow.get())
                .putBoolean(LauncherSettings.KEY_MISSION_RETRY, missionRetrySwitch.isChecked())
                .putString(LauncherSettings.KEY_COOP_MODE, selectedCoopMode())
                .putString(LauncherSettings.KEY_COOP_NAME, coopNameField.getText().toString().trim())
                .putString(LauncherSettings.KEY_COOP_ADDR, coopAddrField.getText().toString().trim())
                .putInt(LauncherSettings.KEY_COOP_PORT, coopPort())
                .putString(LauncherSettings.KEY_COOP_ROOM, coopRoomField.getText().toString().trim())
                // written now, not later: the game reads them in its own process (":game"), which loads the file
                // once when it starts, before an apply() might have reached the disk
                .commit();
        saveBrightness();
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
        // v1.1.0 (55) P04: this launch's ids, for the game's runtime status (P05) and its log
        if (launch != null) {
            out.append("session_id=").append(launch.sessionId).append('\n');
            out.append("installation_id=").append(launch.installationId).append('\n');
            if (launch.safeMode)
                out.append("safe_mode=1\n");  // v1.1.0 (55) P05: plugin_runtime.cpp runs nothing external
        }
        if (upscaleMode.value() != null && !"0".equals(upscaleMode.value()) && (launch == null || !launch.safeMode)
                && nativeWidth > 0 && nativeHeight > 0) {
            int percent = Math.max(40, Math.min(100, Math.round(100f * size[1] / nativeHeight)));
            out.append("upscale=").append(upscaleMode.value()).append(',').append(percent)
                    .append(',').append(scaleSharpness.get()).append(',').append(dynamicScale.isChecked() ? 1 : 0)
                    .append(',').append(scaleFps.value()).append(',').append(nativeHud.isChecked() ? 1 : 0).append('\n');
            size = new int[]{nativeWidth, nativeHeight};
        }
        size = LauncherSettings.frame((String)gameAspect.value(),size[0],size[1]);
        out.append("resolution=").append(size[0]).append('x').append(size[1]).append('\n');
        out.append("fullscreen=").append(fullscreenSwitch.isChecked() ? 1 : 0).append('\n');
        out.append("renderer=").append(LauncherSettings.RENDERER).append('\n');
        out.append("audio=").append(soundSwitch.isChecked() ? "on" : "off").append('\n');
        out.append("shadows=").append(selectedShadows()).append('\n');
        out.append("imfx=").append(imfxSwitch.isChecked() ? 1 : 0).append('\n');
        out.append("gfx_preset=").append(presetOfCurrent()).append('\n');
        out.append("adaptive_quality=").append(adaptiveSwitch.isChecked() ? 1 : 0).append('\n');
        // v1.1.0 (55) P09: the Performance Monitor (main.c: GTASA_PORT_PERF_MONITOR / _INTERVAL)
        out.append("perf_monitor=").append(PerfMonitor.mode(prefs.getInt(LauncherSettings.KEY_PERF_MODE,
                PerfMonitor.OFF))).append('\n');
        out.append("perf_interval=").append(PerfMonitor.interval(prefs.getInt(LauncherSettings.KEY_PERF_INTERVAL,
                1000))).append('\n');
        // v1.1.0 (55) P10: the EXPERIMENTAL Lua ImGui subset (main.c: GTASA_PORT_LUA_IMGUI), off unless switched on
        out.append("lua_imgui=").append(prefs.getBoolean(LauncherSettings.KEY_LUA_IMGUI, false) ? 1 : 0).append('\n');
        out.append("asi_poc=").append(prefs.getBoolean(LauncherSettings.KEY_ASI_POC, false) ? 1 : 0).append('\n');
        out.append("asi_bullet_time=").append(prefs.getBoolean(LauncherSettings.KEY_BULLET_TIME, false) ? 1 : 0).append('\n');
        // v1.1.0 (56) P04: the input trace (main.c: GTASA_PORT_INPUT_TRACE), off unless switched on
        out.append("input_trace=").append(prefs.getBoolean(LauncherSettings.KEY_INPUT_TRACE, false) ? 1 : 0)
                .append('\n');
        // v1.1.0 (56) P05: the [aerial] streaming trace (main.c: GTASA_PORT_AERIAL_TRACE), off unless switched on
        out.append("aerial_trace=").append(prefs.getBoolean(LauncherSettings.KEY_AERIAL_TRACE, false) ? 1 : 0)
                .append('\n');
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
        // v1.1.0 (56) P08: radarshape= (radar_shape.h), radarrect= for an older engine, install_id= for [radar]
        out.append(RadarShapeSetting.confLines(selectedRadarShape(), activeInstallationId()));
        // v1.1.0 (56) P11B: KECERAHAN only for a game with no loadable gta_sa.set (GameBrightness), once
        out.append(GameBrightness.confLine(prefs.getInt(GameBrightness.pendingKey(activeInstallationId()), -1)));
        // v1.1.0 (56) P10: the cacmods adapter: ON only for this installation's own matching cacmods.asi, not Safe Mode
        CacmodsSetting.Values cacmods = CacmodsSetting.read(prefs.getAll(), activeInstallationId());
        boolean cacmodsSafe = launch != null && launch.safeMode;
        if (!cacmodsSafe && activeInstallationId().equals(asiVisualInstallation))
            out.append(asiVisualConf);
        if (!cacmodsSafe && !asiProfileWirePath.isEmpty())
            out.append("asi_profiles=").append(asiProfileWirePath).append('\n');
        out.append(CacmodsSetting.confLines(cacmods, cacmods.enabled && !cacmodsSafe
                && CacmodsSetting.matching(dir, ModFiles::sha256) != null, cacmodsSafe));
        out.append("driverview=").append(driverViewSwitch.isChecked() ? 1 : 0).append('\n');
        out.append("widescreen=").append(widescreenSwitch.isChecked() ? 1 : 0).append('\n');
        out.append("world_width=").append(worldWidthRow.get()).append('\n');
        out.append("car_fill=").append(carFillRow.get()).append('\n');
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
    // v1.1.0 (55) P12: the active installation's port.log (the game writes it there since 55); the default folder's
    // only when the active one has none (an older build, or a folder the game could not write)
    private File logFile() {
        File inGame = new File(currentDir(), "port.log");
        File fallback = new File(LauncherSettings.DEFAULT_DIR, "port.log");
        if (inGame.isFile() && inGame.length() > 0)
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
    // ---- v1.1.0 (55) P04: the Game Library ---------------------------------------------------------------------

    private void saveLibrary() {
        if (library != null && !library.save(getFilesDir()))
            Toast.makeText(this, "Game Library gagal disimpan; daftar lama tetap utuh", Toast.LENGTH_LONG).show();
    }

    /** The game folder field is the active installation's: a folder set there joins the library and is active. */
    private GameInstallationRegistry.Installation adoptFieldIntoLibrary() {
        if (library == null)
            return null;
        String path = GameInstallationRegistry.canonical(currentDir().getAbsolutePath());
        GameInstallationRegistry.Installation active = library.active();
        if (active != null && active.path.equals(path))
            return active;
        GameInstallationRegistry.Installation in = library.add(path, null, GameInstallationRegistry.RANDOM_IDS,
                System.currentTimeMillis());
        if (in == null)
            return active;
        library.setActive(in.id);
        saveLibrary();
        refreshLibrarySummary();
        return in;
    }

    private void activateInstallation(GameInstallationRegistry.Installation in) {
        if (library == null || in == null || !library.setActive(in.id))
            return;
        saveLibrary();
        if (dirField != null)
            dirField.setText(in.path);
        prefs.edit().putString(LauncherSettings.KEY_DIR, in.path).commit();
        streamingDir = null;
        refreshStreaming(currentDir());
        updateStatus();
        refreshLibrarySummary();
        // v1.1.0 (56) P08: the shape is the installation's own: the newly active one's (staged edits elsewhere stay)
        if (radarShapeChips != null) {
            boolean clean = !isDirty();
            loadRadarShape();
            loadBrightness();  // v1.1.0 (56) P11B: the newly active installation's gta_sa.set
            if (clean)
                loadedSnapshot = snapshot();
        }
    }

    // ---- v1.1.0 (56) P11B: KECERAHAN -------------------------------------------------------------------------------

    private void buildBrightness(LinearLayout display) {
        display.addView(ui.caps("KECERAHAN", 10.5f, LauncherUi.TEXT_FAINT));
        brightnessChips = new LauncherUi.Chips(ui);
        brightnessChips.add("ORIGINAL PC", "default game (" + GameBrightness.DEFAULT + ")", GameBrightness.ORIGINAL);
        brightnessChips.add("CUSTOM", "atur sendiri", GameBrightness.CUSTOM);
        brightnessChips.onChange = () -> {
            if (GameBrightness.ORIGINAL.equals(brightnessChips.value()))
                brightnessRow.set(GameBrightness.DEFAULT);
            brightnessChanged = true;
            refreshBrightnessStatus();
        };
        display.addView(brightnessChips.view, ui.matchWrap());
        brightnessRow = ui.slider(display, "Kecerahan", GameBrightness.MIN, GameBrightness.MAX, GameBrightness.STEP,
                GameBrightness.DEFAULT);
        brightnessRow.unit = "";
        brightnessRow.set(GameBrightness.DEFAULT);
        brightnessRow.onChange = () -> {
            brightnessChips.selectValue(GameBrightness.mode(brightnessRow.get()));
            brightnessChanged = true;
            refreshBrightnessStatus();
        };
        TextView reset = ui.button("RESET KE DEFAULT GAME", LauncherUi.BUTTON_SECONDARY);
        reset.setOnClickListener(v -> {
            brightnessRow.set(GameBrightness.DEFAULT);
            brightnessChips.selectValue(GameBrightness.ORIGINAL);
            brightnessChanged = true;
            refreshBrightnessStatus();
        });
        display.addView(buttonRow(reset), ui.matchWrap());
        brightnessStatus = ui.text("", 11.5f, LauncherUi.TEXT_DIM, false);
        display.addView(brightnessStatus, ui.matchWrap());
        display.addView(ui.text("Nilai yang sama dengan menu game Display Setup › Brightness (gamma ramp PC), "
                + "disimpan per instalasi. Bukan kecerahan layar Android.", 11f, LauncherUi.TEXT_FAINT, false));
    }

    /** The active installation's value: its gta_sa.set, else what waits for it, else PC's default. */
    private void loadBrightness() {
        if (brightnessRow == null)
            return;
        String key = GameBrightness.pendingKey(activeInstallationId());
        int file = GameBrightness.readFile(currentDir());
        int pending = prefs.getInt(key, -1);
        if (file >= 0 && pending >= 0) {
            // the game has its own file now (it saved the value it was given, or the player's since): it decides
            prefs.edit().remove(key).commit();
            pending = -1;
        }
        int value = file >= 0 ? file : pending >= 0 ? pending : GameBrightness.DEFAULT;
        brightnessRow.set(value);
        brightnessChips.selectValue(GameBrightness.mode(value));
        brightnessChanged = false;
        refreshBrightnessStatus();
    }

    /** APPLY & SAVE: a moved value into the installation's gta_sa.set, or kept for the game when it has none yet. */
    private void saveBrightness() {
        if (brightnessRow == null || !brightnessChanged)
            return;
        int value = GameBrightness.clamp(brightnessRow.get());
        String key = GameBrightness.pendingKey(activeInstallationId());
        if (GameBrightness.writeFile(currentDir(), value))
            prefs.edit().remove(key).commit();
        else
            prefs.edit().putInt(key, value).commit();
        brightnessChanged = false;
        refreshBrightnessStatus();
    }

    private void refreshBrightnessStatus() {
        if (brightnessStatus == null)
            return;
        int file = GameBrightness.readFile(currentDir());
        int pending = prefs.getInt(GameBrightness.pendingKey(activeInstallationId()), -1);
        String text = GameBrightness.status(file, pending);
        if (brightnessChanged)
            text = "Belum disimpan: " + GameBrightness.describe(GameBrightness.clamp(brightnessRow.get()))
                    + " (APPLY & SAVE). " + text;
        brightnessStatus.setText(text);
    }

    // ---- v1.1.0 (56) P08: BENTUK MINIMAP ---------------------------------------------------------------------------

    private String activeInstallationId() {
        GameInstallationRegistry.Installation a = library != null ? library.active() : null;
        return a != null ? a.id : "";
    }

    private String selectedRadarShape() {
        Object v = radarShapeChips != null ? radarShapeChips.value() : null;
        return RadarShapeSetting.normalize(v instanceof String ? (String) v : null);
    }

    /** v55's global Rectangular radar into per-installation shapes, once (RadarShapeSetting.migrate). */
    private void migrateRadarShape() {
        List<String> ids = new ArrayList<String>();
        for (GameInstallationRegistry.Installation in : library.sorted())
            ids.add(in.id);
        if (ids.isEmpty())
            ids.add("");
        Map<String, Object> writes = RadarShapeSetting.migrate(prefs.getAll(), ids);
        if (writes.isEmpty())
            return;
        android.content.SharedPreferences.Editor e = prefs.edit();
        for (Map.Entry<String, Object> w : writes.entrySet()) {
            if (w.getValue() instanceof Boolean)
                e.putBoolean(w.getKey(), (Boolean) w.getValue());
            else
                e.putString(w.getKey(), String.valueOf(w.getValue()));
        }
        e.commit();
    }

    private void loadRadarShape() {
        radarShapeChips.selectValue(RadarShapeSetting.configured(prefs.getAll(), activeInstallationId()));
        refreshRadarShapeStatus();
    }

    /** The game's last answer for this installation (user/radar_shape.txt), or null. */
    private Map<String, String> radarShapeCache() {
        File note = new File(new File(currentDir(), "user"), RadarShapeSetting.CACHE_FILE);
        String text = Api24FileUtil.readBoundedUtf8(note, 4096);
        if (text == null || text.isEmpty())
            return null;
        try {
            return RadarShapeSetting.parseCache(text);
        } catch (RuntimeException e) {
            return null;
        }
    }

    private boolean radarRectAsiThere() {
        return new File(currentDir(), "radarrect.asi").isFile();
    }

    private void refreshRadarShapeStatus() {
        if (radarShapeStatus != null)
            radarShapeStatus.setText(RadarShapeSetting.status(selectedRadarShape(), radarShapeCache(),
                    radarRectAsiThere()));
    }

    /** The time since PLAY, once the game's process is gone, onto the installation that was played. */
    private void notePlayTime() {
        long started = prefs.getLong(KEY_LAUNCH_STARTED, 0);
        if (started <= 0 || library == null || gameProcessRunning())
            return;
        String id = prefs.getString(KEY_LAUNCH_INSTALLATION, "");
        prefs.edit().remove(KEY_LAUNCH_STARTED).remove(KEY_LAUNCH_INSTALLATION).apply();
        library.addPlayTime(id, System.currentTimeMillis() - started);
        saveLibrary();
    }

    private void refreshLibrarySummary() {
        if (librarySummary == null || library == null)
            return;
        GameInstallationRegistry.Installation a = library.active();
        if (a == null) {
            librarySummary.setText("Belum ada game di library. Buka GAME LIBRARY lalu tambah folder game.");
            return;
        }
        InstallationStatus st = InstallationStatus.check(new File(a.path), hasStorageAccess());
        librarySummary.setText("Aktif: " + a.name + "\n" + a.path + "\n" + InstallationStatus.label(st.kind)
                + " \u00b7 " + library.installations.size() + " game di library");
    }

    /** A settings sub-page in place of the tab's pane: KEMBALI (back to the tab), a title and its content. */
    private void openSubPage(String title, Runnable fill) {
        if (subPage == null)
            return;
        for (View pane : tabPanes)
            pane.setVisibility(View.GONE);
        subPageRefresh = () -> {
            subPage.removeAllViews();
            LinearLayout head = new LinearLayout(this);
            head.setGravity(Gravity.CENTER_VERTICAL);
            TextView back = ui.button("\u2039  KEMBALI", LauncherUi.BUTTON_SECONDARY);
            back.setOnClickListener(v -> showTab(activeTab));
            head.addView(back, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ui.dp(48)));
            head.addView(ui.gap(ui.sdp(10), true));
            head.addView(ui.caps(TAB_NAMES[activeTab] + "  /  " + title, 12f, LauncherUi.AMBER));
            LinearLayout.LayoutParams hp = ui.matchWrap();
            hp.bottomMargin = ui.sdp(10);
            subPage.addView(head, hp);
            fill.run();
        };
        subPageRefresh.run();
        subPage.setVisibility(View.VISIBLE);
        if (paneScroll != null)
            paneScroll.scrollTo(0, 0);
    }

    private void refreshSubPage() {
        if (subPageRefresh != null && subPage != null && subPage.getVisibility() == View.VISIBLE)
            subPageRefresh.run();
    }

    private void openGameLibrary() {
        openSubPage("GAME LIBRARY", this::fillGameLibrary);
    }

    private void fillGameLibrary() {
        LinearLayout actions = ui.card();
        ui.cardTitle(actions, "TAMBAH GAME", "Folder dengan models/gta3.img dan data/gta.dat (file PC milik "
                + "sendiri). Menghapus dari library tidak menghapus file apa pun.");
        TextView add = ui.button("ADD GAME", LauncherUi.BUTTON_PRIMARY);
        add.setOnClickListener(v -> {
            if (!hasStorageAccess()) {
                showStorageDialog();
                return;
            }
            FolderPicker picker = new FolderPicker();
            picker.chosen = this::addInstallationFolder;
            picker.show(pickerStart());
        });
        TextView detect = ui.button("AUTO DETECT", LauncherUi.BUTTON_SECONDARY);
        detect.setOnClickListener(v -> autoDetectAll());
        actions.addView(buttonRow(add, detect), ui.matchWrap());
        addCard(subPage, actions);
        boolean readable = hasStorageAccess();
        for (GameInstallationRegistry.Installation in : library.sorted())
            addCard(subPage, installationCard(in, readable));
    }

    private void addInstallationFolder(File folder) {
        if (!gameFilesPresent(folder)) {
            Toast.makeText(this, "Bukan folder game: tidak ada models/gta3.img dan data/gta.dat", Toast.LENGTH_LONG)
                    .show();
            return;
        }
        GameInstallationRegistry.Installation in = library.add(folder.getAbsolutePath(), null,
                GameInstallationRegistry.RANDOM_IDS, System.currentTimeMillis());
        if (in == null) {
            Toast.makeText(this, "Library penuh (" + GameInstallationRegistry.MAX_INSTALLATIONS + ")",
                    Toast.LENGTH_LONG).show();
            return;
        }
        saveLibrary();
        refreshLibrarySummary();
        refreshSubPage();
    }

    /** Every game folder in the usual places (off the UI thread), added to the library. */
    private void autoDetectAll() {
        if (!hasStorageAccess()) {
            showStorageDialog();
            return;
        }
        Toast.makeText(this, "Mencari folder game\u2026", Toast.LENGTH_SHORT).show();
        libraryWork.execute(() -> {
            List<File> found = new ArrayList<File>();
            File ext = Environment.getExternalStorageDirectory();
            int[] budget = {600};
            for (String parent : new String[]{"", "Download", "Documents", "Games"})
                collectGameFolders(parent.isEmpty() ? ext : new File(ext, parent), 1, budget, found);
            handler.post(() -> {
                int added = 0;
                for (File f : found) {
                    int before = library.installations.size();
                    if (library.add(f.getAbsolutePath(), null, GameInstallationRegistry.RANDOM_IDS,
                            System.currentTimeMillis()) != null && library.installations.size() > before)
                        added++;
                }
                if (added > 0)
                    saveLibrary();
                Toast.makeText(this, found.isEmpty() ? "Tidak ada folder game ditemukan"
                        : added + " game baru ditambahkan (" + found.size() + " ditemukan)", Toast.LENGTH_LONG).show();
                refreshLibrarySummary();
                refreshSubPage();
            });
        });
    }

    private void collectGameFolders(File dir, int depth, int[] budget, List<File> out) {
        if (gameFilesPresent(dir)) {
            if (!out.contains(dir))
                out.add(dir);
            return;
        }
        File[] entries = dir.listFiles();
        if (entries == null)
            return;
        for (File entry : entries) {
            if (budget[0]-- <= 0 || out.size() >= GameInstallationRegistry.MAX_INSTALLATIONS)
                return;
            if (!entry.isDirectory() || skipWhenScanning(entry.getName()))
                continue;
            if (gameFilesPresent(entry)) {
                if (!out.contains(entry))
                    out.add(entry);
            } else if (depth > 0) {
                collectGameFolders(entry, depth - 1, budget, out);
            }
        }
    }

    private View installationCard(GameInstallationRegistry.Installation in, boolean readable) {
        LinearLayout card = ui.card();
        boolean isActive = in.id.equals(library.activeId);
        LinearLayout top = new LinearLayout(this);
        top.setGravity(Gravity.CENTER_VERTICAL);
        android.widget.ImageView cover = new android.widget.ImageView(this);
        cover.setScaleType(android.widget.ImageView.ScaleType.CENTER_CROP);
        cover.setBackground(LauncherUi.round(0xFF0F1216, ui.sdp(6), LauncherUi.BORDER, Math.max(1, ui.dp(1))));
        top.addView(cover, new LinearLayout.LayoutParams(ui.sdp(72), ui.sdp(48)));
        loadCover(in, cover);
        top.addView(ui.gap(ui.sdp(10), true));
        LinearLayout text = new LinearLayout(this);
        text.setOrientation(LinearLayout.VERTICAL);
        TextView name = ui.line((in.favorite ? "\u2605 " : "") + in.name + (isActive ? "   \u00b7 AKTIF" : ""), 14f,
                isActive ? LauncherUi.AMBER : LauncherUi.TEXT, true);
        name.setSingleLine(true);
        name.setEllipsize(android.text.TextUtils.TruncateAt.END);
        text.addView(name);
        TextView path = ui.text(in.path, 11f, LauncherUi.TEXT_FAINT, false);
        path.setSingleLine(true);
        path.setEllipsize(android.text.TextUtils.TruncateAt.MIDDLE);
        text.addView(path);
        InstallationStatus st = InstallationStatus.check(new File(in.path), readable);
        text.addView(ui.text(InstallationStatus.label(st.kind) + " \u00b7 " + st.detail, 11.5f,
                st.playable() ? (st.kind == InstallationStatus.Kind.COMPATIBLE ? LauncherUi.TEXT_DIM : LauncherUi.AMBER)
                        : LauncherUi.CRIMSON, false));
        TextView history = ui.text(historyLine(in) + " \u00b7 ukuran: menghitung\u2026", 11f, LauncherUi.TEXT_FAINT,
                false);
        text.addView(history);
        top.addView(text, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        card.addView(top, ui.matchWrap());
        folderSize(in, history);

        TextView play = ui.button("PLAY", LauncherUi.BUTTON_PRIMARY);
        play.setEnabled(st.playable());
        play.setAlpha(st.playable() ? 1f : 0.45f);
        play.setOnClickListener(v -> {
            activateInstallation(in);
            startGame();
        });
        TextView setActive = ui.button(isActive ? "AKTIF" : "SET AKTIF", LauncherUi.BUTTON_SECONDARY);
        setActive.setOnClickListener(v -> {
            activateInstallation(in);
            refreshSubPage();
        });
        TextView favorite = ui.button(in.favorite ? "\u2605 FAVORIT" : "\u2606 FAVORIT", LauncherUi.BUTTON_SECONDARY);
        favorite.setOnClickListener(v -> {
            in.favorite = !in.favorite;
            saveLibrary();
            refreshSubPage();
        });
        TextView rename = ui.button("UBAH NAMA", LauncherUi.BUTTON_SECONDARY);
        rename.setOnClickListener(v -> renameInstallation(in));
        card.addView(buttonRow(play, setActive, favorite, rename), ui.matchWrap());
        TextView locate = ui.button("LOCATE MISSING", LauncherUi.BUTTON_SECONDARY);
        locate.setEnabled(st.kind == InstallationStatus.Kind.FOLDER_NOT_FOUND);
        locate.setAlpha(locate.isEnabled() ? 1f : 0.45f);
        locate.setOnClickListener(v -> locateInstallation(in));
        TextView remove = ui.button("HAPUS DARI LIBRARY", LauncherUi.BUTTON_DANGER);
        remove.setOnClickListener(v -> new AlertDialog.Builder(this)
                .setTitle("Hapus dari library?")
                .setMessage(in.name + "\n" + in.path + "\n\nHanya dihapus dari daftar. Folder, save dan mod tidak "
                        + "disentuh.")
                .setPositiveButton("Hapus dari daftar", (d, w) -> {
                    boolean wasActive = in.id.equals(library.activeId);
                    library.remove(in.id);
                    saveLibrary();
                    if (wasActive && library.active() != null)
                        activateInstallation(library.active());
                    refreshLibrarySummary();
                    refreshSubPage();
                })
                .setNegativeButton("Batal", null)
                .show());
        card.addView(buttonRow(locate, remove), ui.matchWrap());
        return card;
    }

    private static String historyLine(GameInstallationRegistry.Installation in) {
        String last = in.lastPlayed > 0 ? new java.text.SimpleDateFormat("d MMM yyyy HH:mm", Locale.US)
                .format(new java.util.Date(in.lastPlayed)) : "belum pernah";
        long minutes = in.playTimeMs / 60000L;
        return "Terakhir main: " + last + " \u00b7 waktu main: " + (minutes / 60) + "j " + (minutes % 60) + "m";
    }

    /** The folder's size, counted off the UI thread (at most 200 000 files, then "lebih dari"). */
    private void folderSize(GameInstallationRegistry.Installation in, TextView into) {
        final String base = historyLine(in);
        libraryWork.execute(() -> {
            long[] total = Api24FileUtil.folderSize(new File(in.path), 200000, 24);
            String size = total[1] >= 200000 ? "lebih dari " + gigabytes(total[0]) : gigabytes(total[0]);
            handler.post(() -> into.setText(base + " \u00b7 ukuran: " + size));
        });
    }

    /** The cover: the entry's own image, else <game>/.gtaind/cover.(jpg|png); decoded small (inSampleSize). */
    private void loadCover(GameInstallationRegistry.Installation in, android.widget.ImageView into) {
        File file = null;
        for (String candidate : new String[]{in.cover, new File(in.path, ".gtaind/cover.jpg").getPath(),
                new File(in.path, ".gtaind/cover.png").getPath()}) {
            if (candidate != null && !candidate.isEmpty() && new File(candidate).isFile()) {
                file = new File(candidate);
                break;
            }
        }
        if (file == null)
            return;
        final String key = file.getAbsolutePath() + ":" + file.lastModified();
        android.graphics.Bitmap cached = covers.get(key);
        if (cached != null) {
            into.setImageBitmap(cached);
            return;
        }
        final File image = file;
        final int targetH = ui.sdp(48);
        libraryWork.execute(() -> {
            android.graphics.BitmapFactory.Options bounds = new android.graphics.BitmapFactory.Options();
            bounds.inJustDecodeBounds = true;
            android.graphics.BitmapFactory.decodeFile(image.getAbsolutePath(), bounds);
            if (bounds.outHeight <= 0)
                return;
            android.graphics.BitmapFactory.Options opts = new android.graphics.BitmapFactory.Options();
            opts.inSampleSize = 1;
            while (bounds.outHeight / (opts.inSampleSize * 2) >= targetH)
                opts.inSampleSize *= 2;
            android.graphics.Bitmap bmp = android.graphics.BitmapFactory.decodeFile(image.getAbsolutePath(), opts);
            if (bmp == null)
                return;
            covers.put(key, bmp);
            handler.post(() -> into.setImageBitmap(bmp));
        });
    }

    private void renameInstallation(GameInstallationRegistry.Installation in) {
        final EditText field = field(in.name, "Nama game", InputType.TYPE_CLASS_TEXT);
        new AlertDialog.Builder(this)
                .setTitle("Ubah nama")
                .setView(field)
                .setPositiveButton("Simpan", (d, w) -> {
                    in.name = GameInstallationRegistry.cleanName(field.getText().toString(), in.path);
                    saveLibrary();
                    refreshLibrarySummary();
                    refreshSubPage();
                })
                .setNegativeButton("Batal", null)
                .show();
    }

    private void locateInstallation(GameInstallationRegistry.Installation in) {
        if (!hasStorageAccess()) {
            showStorageDialog();
            return;
        }
        FolderPicker picker = new FolderPicker();
        picker.chosen = folder -> {
            if (!gameFilesPresent(folder)) {
                Toast.makeText(this, "Bukan folder game: tidak ada models/gta3.img dan data/gta.dat",
                        Toast.LENGTH_LONG).show();
                return;
            }
            if (!library.relocate(in.id, folder.getAbsolutePath())) {
                Toast.makeText(this, "Folder itu sudah ada di library sebagai game lain", Toast.LENGTH_LONG).show();
                return;
            }
            saveLibrary();
            if (in.id.equals(library.activeId))
                activateInstallation(in);
            refreshLibrarySummary();
            refreshSubPage();
        };
        picker.show(pickerStart());
    }

    /** PLAY with the active installation's folder gone: the choices, nothing chosen for the player. */
    private void showMissingFolder(GameInstallationRegistry.Installation active) {
        String name = active != null ? active.name : "Game aktif";
        new AlertDialog.Builder(this)
                .setTitle("Folder game tidak ditemukan")
                .setMessage(name + "\n" + currentDir().getAbsolutePath() + "\n\nFolder ini tidak ada (dipindah, "
                        + "dihapus atau kartu SD dilepas). Pilih lokasi barunya atau game lain di Game Library.")
                .setPositiveButton("Buka Game Library", (d, w) -> {
                    openSettings(TAB_GENERAL);
                    openGameLibrary();
                })
                .setNegativeButton("Batal", null)
                .show();
    }

    // ---- v1.1.0 (55) P05: the Plugin Manager ---------------------------------------------------------------------

    private boolean pluginCheckRunning;
    private String asiVisualConf = "", asiVisualInstallation = "";
    private String asiProfileWirePath = "";
    private boolean noAsiProfilesOnce;
    private AsiAiStorage asiAiStorage;
    private AsiCompatibilityCache asiCompatCache;
    private AsiAiClient asiAiClient;
    private final AsiAiLifecycle.LaunchReleaseGate playReleaseGate = new AsiAiLifecycle.LaunchReleaseGate();
    private AsiAiCatalog.ModelSpec pendingImportModelSpec;
    private AsiAiCatalog.ModelSpec pendingDownloadSpec;
    private boolean pendingDownloadMobileOk;
    private AsiModelDownloader.Snapshot asiLatestDownload;
    private android.content.BroadcastReceiver asiDownloadReceiver;
    private CompatibilityReport pluginReport;
    private File pluginReportDir;

    /** the game's libmain is this process's ABI (arm64-v8a or armeabi-v7a) */
    private static boolean gameAbi64() {
        return android.os.Process.is64Bit();
    }

    /** the sessionId of the launcher's last PLAY of this folder ("" when another folder was played last) */
    private String lastSessionFor(File dir) {
        LaunchConfiguration last = LaunchConfiguration.parse(
                AtomicText.read(new File(getFilesDir(), LaunchConfiguration.FILE)));
        if (last == null)
            return "";
        return GameInstallationRegistry.canonical(last.gameDir)
                .equals(GameInstallationRegistry.canonical(dir.getAbsolutePath())) ? last.sessionId : "";
    }

    /**
     * Before PLAY (off the UI thread): the first time, the files there now are approved as they are (v1.0.4's mods
     * keep running); later, a plugin or script never approved (or changed since) is shown to the player first.
     */
    private void checkPluginsThenLaunch(File dir, GameInstallationRegistry.Installation active) {
        // EOL (65) P04 / EOL (74) P04: never start :game while :asi_ai is running inference OR holding an
        // idle-resident mapped GGUF model in RAM; block double PLAY taps and guard against Activity destruction.
        if (asiAiClient == null) asiAiClient = AsiAiClient.shared(this);
        final boolean aiBusy = asiAiClient != null && asiAiClient.isBusy();
        final boolean aiNeedsRelease = asiAiClient != null && asiAiClient.needsReleaseBeforePlay();
        final AsiAiLifecycle.LaunchReleaseGate.Action playAction =
                playReleaseGate.decidePlay(pluginCheckRunning, aiBusy, aiNeedsRelease);
        if (playAction == AsiAiLifecycle.LaunchReleaseGate.Action.IGNORE_IN_FLIGHT)
            return;
        final Runnable stopAiThenPlay = () -> {
            if (!playReleaseGate.beginRelease()) return;
            asiAiClient.releaseBeforePlay(() -> {
                if (playReleaseGate.completeRelease() && !isFinishing() && !isDestroyed()) {
                    if (asiAiClient.confirmedForPlay())
                        checkPluginsThenLaunch(dir, active);
                    else
                        Toast.makeText(this, "AI masih melepas memori. Tunggu sebentar lalu tekan PLAY lagi.",
                                Toast.LENGTH_LONG).show();
                }
            });
        };
        if (playAction == AsiAiLifecycle.LaunchReleaseGate.Action.ASK_STOP_BUSY_AI) {
            dismissDialog();
            dialog = new AlertDialog.Builder(this)
                    .setTitle("Analisis AI sedang berjalan")
                    .setMessage("Hentikan analisis AI dan lepaskan memori model sebelum memulai GTA?")
                    .setPositiveButton("HENTIKAN & MAIN", (d, w) -> {
                        dialog = null;
                        stopAiThenPlay.run();
                    })
                    .setNegativeButton("BATAL", (d, w) -> dialog = null)
                    .show();
            return;
        }
        if (playAction == AsiAiLifecycle.LaunchReleaseGate.Action.WAIT_IDLE_AI_RELEASE) {
            stopAiThenPlay.run();
            return;
        }
        pluginCheckRunning = true;
        final boolean abi64 = gameAbi64();
        final boolean running = gameProcessRunning();
        final String installationId = active != null ? active.id : "";
        final boolean skipAsiProfiles = noAsiProfilesOnce || safeModeOnce;
        final AsiCompatibilityCache compatCache = ensureAsiCompatCache();
        final String autoMode = SaveManager.autoMode(prefs.getString(LauncherSettings.KEY_SAVE_AUTO, null));
        final int keep = SaveManager.keep(prefs.getInt(LauncherSettings.KEY_SAVE_KEEP, SaveManager.DEFAULT_KEEP));
        libraryWork.execute(() -> {
            // v1.1.0 (55) P08: how the last session ended (recorded once), then the automatic backup, before the game
            // can touch a save
            SessionTracker.Record verdict = recordLastSession(running);
            final boolean failing = verdict != null && verdict.installationId.equals(installationId)
                    && verdict.outcome.failure() && SessionTracker.repeatedFailures(dir, installationId, 2);
            final boolean lastGood = SessionTracker.hasLastGood(dir);
            List<String> backedUp = SaveManager.autoBackup(dir, installationId, autoMode, keep,
                    System.currentTimeMillis());
            if (!backedUp.isEmpty())
                android.util.Log.i("GateActivity", "auto backup: " + backedUp);
            List<PluginScanner.Item> items = PluginScanner.scan(dir, abi64, true);
            PluginPolicyFile policy = PluginPolicyFile.read(dir);
            final PluginPolicyFile launchPolicy = policy.present ? policy : PluginScanner.firstPolicy(items);
            final AsiVisuals visuals = AsiVisuals.resolve(dir, items, launchPolicy, safeModeOnce,
                    prefs.getBoolean(LauncherSettings.KEY_VHUD + installationId, false),
                    prefs.getBoolean(LauncherSettings.KEY_SHOULDER + installationId, false),
                    prefs.getString(LauncherSettings.KEY_PE_PROFILE + installationId, ""));
            final String wirePath = compatCache.writeActiveRuntimeWire(dir, installationId,
                    safeModeOnce, skipAsiProfiles, launchPolicy);
            List<PluginScanner.Item> pending = new ArrayList<PluginScanner.Item>();
            final boolean invalid = policy.present && !policy.valid;
            if (!policy.present) {
                if (launchPolicy.write(dir))
                    pending = PluginScanner.needingApproval(items, launchPolicy);
                else
                    android.util.Log.w("GateActivity", "plugins.conf not written: native pack plugins remain blocked");
            } else if (policy.valid) {
                pending = PluginScanner.needingApproval(items, policy);
            }
            final List<PluginScanner.Item> waiting = pending;
            // v1.1.0 (55) P07: the profile the game will load is modloader.ini's: the launch and the library say so
            String ini = ModProfiles.read(dir);
            final String profile = ini != null ? ModProfiles.active(ini) : null;
            handler.post(() -> {
                pluginCheckRunning = false;
                if (isFinishing())
                    return;
                asiProfileWirePath = wirePath;
                asiVisualConf = visuals.conf();
                asiVisualInstallation = installationId;
                if (!visuals.message.isEmpty() && !safeModeOnce)
                    Toast.makeText(this, visuals.message, Toast.LENGTH_LONG).show();
                if (active != null && profile != null && !profile.equals(active.profile)) {
                    active.profile = profile;
                    saveLibrary();
                }
                // v1.1.0 (55) P08: failures one after another: the player chooses how to go on (going on checks again:
                // the verdict is recorded by then, so the dialog does not come back for the same session)
                if (failing && !safeModeOnce) {
                    askRecovery(verdict, lastGood, () -> checkPluginsThenLaunch(dir, active));
                    return;
                }
                if (invalid)
                    askRewritePolicy(dir, active, items);
                else if (waiting.isEmpty())
                    launchNow(dir, active);
                else
                    askApproval(dir, active, launchPolicy, waiting);
            });
        });
    }

    private void askApproval(File dir, GameInstallationRegistry.Installation active, PluginPolicyFile policy,
                             List<PluginScanner.Item> pending) {
        StringBuilder list = new StringBuilder();
        int shown = 0;
        for (PluginScanner.Item it : pending) {
            if (shown++ == 12) {
                list.append("\u2026 dan ").append(pending.size() - 12).append(" lainnya\n");
                break;
            }
            list.append("\u2022 ").append(it.shown).append(policy.approved.containsKey(it.rel) ? "  (berubah)"
                    : "  (baru)").append('\n');
        }
        new AlertDialog.Builder(this)
                .setTitle("Plugin / skrip baru: izinkan?")
                .setMessage(pending.size() + " file akan dijalankan game, tetapi belum Anda izinkan:\n\n" + list
                        + "\nIzinkan hanya file dari sumber yang Anda percaya. File yang tidak diizinkan tidak "
                        + "dijalankan dan tidak dihapus; atur di MODS \u203a PLUGIN & KOMPATIBILITAS.")
                .setPositiveButton("Izinkan & Main", (d, w) -> libraryWork.execute(() -> {
                    for (PluginScanner.Item it : pending)
                        policy.approve(it.rel, PluginScanner.sha256(it.file));
                    boolean ok = policy.write(dir);
                    handler.post(() -> {
                        if (!ok)
                            Toast.makeText(this, "Izin gagal disimpan: file itu tidak dijalankan",
                                    Toast.LENGTH_LONG).show();
                        launchNow(dir, active);
                    });
                }))
                .setNeutralButton("Main tanpa itu", (d, w) -> launchNow(dir, active))
                .setNegativeButton("Batal", null)
                .show();
    }

    private void askRewritePolicy(File dir, GameInstallationRegistry.Installation active,
                                  List<PluginScanner.Item> items) {
        new AlertDialog.Builder(this)
                .setTitle("plugins.conf rusak")
                .setMessage(".gtaind/plugins.conf tidak bisa dibaca sebagai daftar izin, jadi game tidak menjalankan "
                        + "plugin, CLEO maupun Lua apa pun.\n\nTulis ulang: semua file yang ada sekarang diizinkan.")
                .setPositiveButton("Tulis ulang & Main", (d, w) -> libraryWork.execute(() -> {
                    boolean ok = PluginScanner.firstPolicy(items).write(dir);
                    handler.post(() -> {
                        if (!ok)
                            Toast.makeText(this, "plugins.conf gagal ditulis", Toast.LENGTH_LONG).show();
                        launchNow(dir, active);
                    });
                }))
                .setNeutralButton("Main tanpa plugin", (d, w) -> launchNow(dir, active))
                .setNegativeButton("Batal", null)
                .show();
    }

    // ---- v1.1.0 (55) P06: INSTALL MOD and MOD TERPASANG -------------------------------------------------------

    private final ModArchive modArchive = new ModArchive.Native();
    private boolean installBusy;
    private List<ModManifest> installedModList;
    private List<String> installedModProblems = new ArrayList<String>();
    private List<String> installHistory = new ArrayList<String>();

    private File installCache() {
        return new File(getCacheDir(), "install");
    }

    /** the cached archives are the launcher's own copies: removed file by file */
    private void clearInstallCache() {
        File[] old = installCache().listFiles();
        if (old != null)
            for (File f : old)
                if (f.isFile())
                    f.delete();
    }

    private void pickModArchive() {
        if (!hasStorageAccess()) {
            showStorageDialog();
            return;
        }
        if (installBusy) {
            Toast.makeText(this, "Instalasi lain masih berjalan", Toast.LENGTH_SHORT).show();
            return;
        }
        Intent pick = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        pick.addCategory(Intent.CATEGORY_OPENABLE);
        pick.setType("*/*");
        pick.putExtra(Intent.EXTRA_MIME_TYPES, new String[]{"application/zip", "application/x-zip-compressed",
                "application/vnd.rar", "application/x-rar-compressed", "application/x-7z-compressed",
                "application/octet-stream"});
        try {
            startActivityForResult(pick, REQUEST_INSTALL_ARCHIVE);
        } catch (ActivityNotFoundException e) {
            Toast.makeText(this, "Pemilih file tidak tersedia di perangkat ini", Toast.LENGTH_LONG).show();
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQUEST_INSTALL_ARCHIVE && resultCode == RESULT_OK && data != null && data.getData() != null)
            prepareInstall(data.getData());
        else if (requestCode == REQUEST_EXPORT_PROFILE && resultCode == RESULT_OK && data != null
                && data.getData() != null)
            writeProfileExport(data.getData());
        else if (requestCode == REQUEST_IMPORT_PROFILE && resultCode == RESULT_OK && data != null
                && data.getData() != null)
            readProfileImport(data.getData());
        else if (requestCode == REQUEST_EXPORT_BACKUP && resultCode == RESULT_OK && data != null
                && data.getData() != null)
            writeBackupExport(data.getData());
        else if (requestCode == REQUEST_IMPORT_BACKUP && resultCode == RESULT_OK && data != null
                && data.getData() != null)
            readBackupImport(data.getData());
        else if (requestCode == REQUEST_EXPORT_DIAGNOSTIC && resultCode == RESULT_OK && data != null
                && data.getData() != null)
            writeDiagnosticExport(data.getData());
        else if (requestCode == REQUEST_IMPORT_AI_MODEL && resultCode == RESULT_OK && data != null
                && data.getData() != null)
            handleOfflineModelImport(data.getData());
    }

    private String displayName(Uri uri) {
        try (android.database.Cursor c = getContentResolver().query(uri,
                new String[]{android.provider.OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (c != null && c.moveToFirst() && !c.isNull(0))
                return c.getString(0);
        } catch (RuntimeException ignored) {
        }
        String last = uri.getLastPathSegment();
        return last != null ? last.substring(last.lastIndexOf('/') + 1) : "mod.zip";
    }

    private AlertDialog busyDialog(String title, String message, Runnable cancel) {
        dismissDialog();
        AlertDialog.Builder b = new AlertDialog.Builder(this).setTitle(title).setMessage(message).setCancelable(false);
        if (cancel != null)
            b.setNegativeButton("BATAL", (d, w) -> cancel.run());
        dialog = b.show();
        return dialog;
    }

    private void showResult(String title, String message) {
        dismissDialog();
        dialog = new AlertDialog.Builder(this).setTitle(title).setMessage(message)
                .setPositiveButton("OK", (d, w) -> dialog = null).setCancelable(true).show();
    }

    /** copy the picked archive into the cache (libarchive reads a file), plan, and show what would happen */
    private void prepareInstall(Uri uri) {
        final File dir = currentDir();
        final String name = displayName(uri);
        installBusy = true;
        busyDialog("INSTALL MOD", "Menyalin dan memeriksa " + name + "\u2026", null);
        libraryWork.execute(() -> {
            String error = null;
            File copy = null;
            ModInstallPlanner.Plan plan = null;
            StringBuilder cleo = new StringBuilder();
            List<String> recovered = ModInstaller.recover(dir);
            try {
                clearInstallCache();
                File cache = installCache();
                if (!cache.isDirectory() && !cache.mkdirs())
                    throw new java.io.IOException("cache");
                String lower = name.toLowerCase(java.util.Locale.ROOT);
                String ext = lower.endsWith(".rar") ? ".rar" : lower.endsWith(".7z") ? ".7z" : ".zip";
                copy = new File(cache, "archive" + ext);
                long copied = 0;
                try (java.io.InputStream in = getContentResolver().openInputStream(uri);
                     java.io.OutputStream out = new java.io.FileOutputStream(copy)) {
                    if (in == null)
                        throw new java.io.IOException("no stream");
                    byte[] buffer = new byte[65536];
                    int n;
                    while ((n = in.read(buffer)) > 0) {
                        copied += n;
                        if (copied > ModInstallPlanner.MAX_TOTAL)
                            throw new java.io.IOException("arsip melebihi 4 GiB");
                        out.write(buffer, 0, n);
                    }
                }
                ModArchive.Listing listing = modArchive.list(copy);
                plan = ModInstallPlanner.plan(name, copy.length(), listing, dir, ModManifest.readAll(dir, null),
                        dir.getUsableSpace());
                // the CLEO dependency scan of every script in the archive, before anything is installed
                if (plan.blocked == null) {
                    CleoDependencyScanner scanner = cleoScanner;
                    if (scanner == null) {
                        try {
                            scanner = CleoDependencyScanner.fromStreams(
                                    getAssets().open(CleoDependencyScanner.TABLE_ASSET),
                                    getAssets().open(CleoDependencyScanner.REGISTRY_ASSET));
                            cleoScanner = scanner;
                        } catch (java.io.IOException | RuntimeException e) {
                            scanner = null;
                        }
                    }
                    for (ModInstallPlanner.Item it : plan.items) {
                        String e = ModInstallPlanner.ext(it.source);
                        if (scanner == null || !it.installs() || !(e.equals(".cs") || e.equals(".csa")
                                || e.equals(".csi")))
                            continue;
                        byte[] bytes = modArchive.read(copy, it.entry.index, 4 << 20);
                        cleo.append(ModInstallPlanner.base(it.dest)).append(": ").append(bytes == null
                                ? "tidak terbaca untuk dipindai" : scanner.analyse(bytes).line()).append('\n');
                    }
                }
            } catch (java.io.IOException | RuntimeException e) {
                error = "Arsip tidak bisa disalin: " + e.getMessage();
            }
            final String failed = error;
            final File archive = copy;
            final ModInstallPlanner.Plan planned = plan;
            final String deps = cleo.toString();
            handler.post(() -> {
                installBusy = false;
                if (isFinishing())
                    return;
                if (failed != null || planned == null) {
                    clearInstallCache();
                    showResult("INSTALL MOD", failed != null ? failed : "Arsip tidak bisa dibaca");
                    return;
                }
                showInstallPreview(dir, archive, name, planned, deps, recovered);
            });
        });
    }

    private void showInstallPreview(File dir, File archive, String name, ModInstallPlanner.Plan plan, String deps,
                                    List<String> recovered) {
        StringBuilder msg = new StringBuilder();
        for (String r : recovered)
            msg.append(r).append('\n');
        msg.append(ModInstallPlanner.describe(plan, 40));
        if (!deps.isEmpty())
            msg.append("\nDependensi CLEO (analisis statis, bukan bukti berjalan):\n").append(deps);
        msg.append("\nGame: ").append(dir.getAbsolutePath());
        dismissDialog();
        AlertDialog.Builder b = new AlertDialog.Builder(this).setTitle("PASANG " + name).setMessage(msg.toString())
                .setNegativeButton("BATAL", (d, w) -> {
                    dialog = null;
                    clearInstallCache();
                }).setCancelable(false);
        if (plan.blocked == null)
            b.setPositiveButton("PASANG", (d, w) -> {
                dialog = null;
                int replaced = plan.count(ModInstallPlanner.Action.OVERWRITE);
                if (replaced == 0) {
                    runInstall(dir, archive, plan, false);
                    return;
                }
                dialog = new AlertDialog.Builder(this).setTitle("TIMPA " + replaced + " FILE?")
                        .setMessage(replaced + " file yang sudah ada akan ditimpa. File lama dicadangkan di "
                                + ".gtaind/backups dan dikembalikan saat mod ini dicopot.")
                        .setPositiveButton("TIMPA & PASANG", (d2, w2) -> {
                            dialog = null;
                            runInstall(dir, archive, plan, true);
                        })
                        .setNegativeButton("BATAL", (d2, w2) -> {
                            dialog = null;
                            clearInstallCache();
                        }).setCancelable(false).show();
            });
        dialog = b.show();
    }

    private void runInstall(File dir, File archive, ModInstallPlanner.Plan plan, boolean overwrite) {
        installBusy = true;
        final AlertDialog progress = busyDialog("MEMASANG " + plan.modName, "Mengekstrak\u2026",
                () -> modArchive.cancel(true));
        final Runnable[] tick = new Runnable[1];
        tick[0] = () -> {
            if (!installBusy || dialog != progress)
                return;
            progress.setMessage("Mengekstrak\u2026 " + ModFiles.size(modArchive.progress()) + " dari "
                    + ModFiles.size(plan.bytes));
            handler.postDelayed(tick[0], 300);
        };
        handler.postDelayed(tick[0], 300);
        GameInstallationRegistry.Installation active = library != null ? library.active() : null;
        final String installationId = active != null ? active.id : "";
        final boolean abi64 = gameAbi64();
        libraryWork.execute(() -> {
            modArchive.cancel(false);
            ModInstaller.Outcome o = ModInstaller.install(dir, archive, modArchive, plan, overwrite, abi64,
                    installationId, System.currentTimeMillis());
            modArchive.cancel(false);
            handler.post(() -> {
                installBusy = false;
                clearInstallCache();
                if (isFinishing())
                    return;
                StringBuilder msg = new StringBuilder(o.ok ? "" : "GAGAL: " + o.error + "\n\n");
                for (String line : o.lines)
                    msg.append(line).append('\n');
                if (o.ok && plan.executables() > 0)
                    msg.append("\nSkrip/plugin baru belum jalan sampai diizinkan: tekan PLAY, lalu IZINKAN.");
                showResult(o.ok ? "MOD TERPASANG" : "INSTALL MOD GAGAL", msg.toString());
                rebuildModList();
                pluginReport = null;
                if (installedModList != null)
                    loadInstalledMods();
            });
        });
    }

    private void openInstalledMods() {
        installedModList = null;
        openSubPage("MOD TERPASANG", this::fillInstalledMods);
        loadInstalledMods();
    }

    private void loadInstalledMods() {
        final File dir = currentDir();
        libraryWork.execute(() -> {
            List<String> lines = ModInstaller.recover(dir);
            List<String> problems = new ArrayList<String>(lines);
            List<ModManifest> mods = ModManifest.readAll(dir, problems);
            List<String> history = ModInstaller.history(dir, 20);
            handler.post(() -> {
                installedModList = mods;
                installedModProblems = problems;
                installHistory = history;
                refreshSubPage();
            });
        });
    }

    private void fillInstalledMods() {
        List<ModManifest> mods = installedModList;
        LinearLayout head = ui.card();
        ui.cardTitle(head, "MOD TERPASANG", "Mod yang dipasang lewat INSTALL MOD di " + currentDir().getAbsolutePath()
                + ". COPOT hanya menghapus file milik mod itu yang belum diubah; file asli yang ditimpa "
                + "dikembalikan. Untuk memperbarui, pasang arsip versi baru (nama mod sama).");
        TextView install = ui.button("INSTALL MOD", LauncherUi.BUTTON_PRIMARY);
        install.setOnClickListener(v -> pickModArchive());
        head.addView(buttonRow(install), ui.matchWrap());
        addCard(subPage, head);
        if (mods == null) {
            LinearLayout wait = ui.card();
            ui.cardTitle(wait, "MEMBACA\u2026", "Membaca daftar mod terpasang.");
            addCard(subPage, wait);
            return;
        }
        if (mods.isEmpty()) {
            LinearLayout none = ui.card();
            ui.cardTitle(none, "BELUM ADA", "Belum ada mod yang dipasang lewat installer di game ini.");
            addCard(subPage, none);
        }
        java.text.DateFormat when = java.text.DateFormat.getDateTimeInstance();
        for (ModManifest m : mods) {
            LinearLayout card = ui.card();
            ui.cardTitle(card, m.name, m.files.size() + " file \u00b7 " + m.backups.size() + " file asli dicadangkan"
                    + " \u00b7 " + when.format(new java.util.Date(m.installedAt)) + "\nDari: " + m.source);
            TextView files = ui.button("LIHAT FILE", LauncherUi.BUTTON_SECONDARY);
            files.setOnClickListener(v -> {
                StringBuilder b = new StringBuilder();
                for (ModManifest.FileRec f : m.files)
                    b.append(f.path).append("  (").append(ModFiles.size(f.size)).append(")\n");
                for (ModManifest.Backup k : m.backups)
                    b.append("cadangan: ").append(k.path).append('\n');
                showResult(m.name, b.toString());
            });
            TextView remove = ui.button("COPOT", LauncherUi.BUTTON_SECONDARY);
            remove.setOnClickListener(v -> confirmUninstall(m));
            card.addView(buttonRow(files, remove), ui.matchWrap());
            addCard(subPage, card);
        }
        if (!installedModProblems.isEmpty()) {
            LinearLayout warn = ui.card();
            StringBuilder b = new StringBuilder();
            for (String p : installedModProblems)
                b.append(p).append('\n');
            ui.cardTitle(warn, "CATATAN", b.toString().trim());
            addCard(subPage, warn);
        }
        LinearLayout hist = ui.card();
        StringBuilder h = new StringBuilder();
        for (String line : installHistory) {
            String[] f = line.split("\t");
            if (f.length != 4)
                continue;
            long t;
            try {
                t = Long.parseLong(f[0]);
            } catch (NumberFormatException e) {
                continue;
            }
            String what = f[1].equals("install") ? "pasang" : f[1].equals("update") ? "perbarui"
                    : f[1].equals("uninstall") ? "copot" : f[1];
            h.append(when.format(new java.util.Date(t))).append("  ").append(what).append("  ").append(f[2])
                    .append(" (").append(f[3]).append(" file)\n");
        }
        ui.cardTitle(hist, "RIWAYAT", h.length() == 0 ? "Belum ada." : h.toString().trim());
        addCard(subPage, hist);
    }

    private void confirmUninstall(ModManifest m) {
        if (installBusy)
            return;
        dismissDialog();
        dialog = new AlertDialog.Builder(this).setTitle("COPOT " + m.name + "?")
                .setMessage(m.files.size() + " file milik mod ini dihapus bila belum diubah dan tidak dipakai mod "
                        + "lain. " + m.backups.size() + " file asli dikembalikan.")
                .setPositiveButton("COPOT", (d, w) -> {
                    dialog = null;
                    final File dir = currentDir();
                    installBusy = true;
                    busyDialog("COPOT " + m.name, "Menghapus\u2026", null);
                    libraryWork.execute(() -> {
                        ModInstaller.Outcome o = ModInstaller.uninstall(dir, m.id, System.currentTimeMillis());
                        handler.post(() -> {
                            installBusy = false;
                            if (isFinishing())
                                return;
                            StringBuilder b = new StringBuilder(o.ok ? "" : "GAGAL: " + o.error + "\n\n");
                            for (String line : o.lines)
                                b.append(line).append('\n');
                            showResult(o.ok ? "DICOPOT" : "GAGAL", b.toString());
                            rebuildModList();
                            pluginReport = null;
                            loadInstalledMods();
                        });
                    });
                })
                .setNegativeButton("BATAL", (d, w) -> dialog = null).show();
    }

    // ---- v1.1.0 (55) P09: PERFORMANCE MONITOR ------------------------------------------------------------------

    /** chips for one monitor setting, stored at once (values: the indexes, or the given numbers) */
    private LinearLayout perfChips(String[] labels, String key, int fallback, int[] values) {
        LauncherUi.Chips chips = new LauncherUi.Chips(ui);
        for (int i = 0; i < labels.length; i++)
            chips.add(labels[i], null, values != null ? values[i] : i);
        if (!chips.selectValue(prefs.getInt(key, fallback)))
            chips.selectValue(fallback);
        chips.onChange = () -> prefs.edit().putInt(key, (Integer) chips.value()).apply();
        return chips.view;
    }

    private void copyPerfReport() {
        final File report = new File(currentDir(), PerfMonitor.REPORT_FILE);
        libraryWork.execute(() -> {
            String text = AtomicText.read(report);
            handler.post(() -> {
                if (isFinishing())
                    return;
                if (text == null) {
                    Toast.makeText(this, "Belum ada laporan. Nyalakan monitor, main sebentar, lalu kembali ke "
                            + "launcher.", Toast.LENGTH_LONG).show();
                    return;
                }
                ClipboardManager clipboard = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
                clipboard.setPrimaryClip(ClipData.newPlainText("GTA IND performa", text));
                Toast.makeText(this, "Laporan performa disalin", Toast.LENGTH_SHORT).show();
            });
        });
    }

    // ---- v1.1.0 (55) P08: SAVE MANAGER & CRASH RECOVERY ----------------------------------------------------------

    private boolean safeModeOnce;          // the next launch only: nothing external runs (LaunchConfiguration)
    private List<SaveManager.Backup> saveBackups;  // null: being read
    private List<String[]> saveSlots = new ArrayList<String[]>();   // {path, line}
    private int[] saveCounts = new int[SaveManager.Category.values().length];
    private boolean saveBusy;
    private SaveManager.Backup saveExport;  // the backup waiting for the ZIP the player picks
    private List<SessionTracker.Record> recoveryHistory;  // null: being read
    private String recoveryCrash;
    private boolean recoveryLastGood;

    private String installationIdNow() {
        GameInstallationRegistry.Installation active = library != null ? library.active() : null;
        return active != null ? active.id : "";
    }

    private static String when(long ms) {
        return ms <= 0 ? "?" : java.text.DateFormat.getDateTimeInstance(java.text.DateFormat.SHORT,
                java.text.DateFormat.SHORT).format(new java.util.Date(ms));
    }

    /**
     * the verdict on the launch launch.json names, recorded once in its own game folder (another installation's
     * too); off the UI thread. null when there was nothing new to record.
     */
    private SessionTracker.Record recordLastSession(boolean running) {
        LaunchConfiguration last = LaunchConfiguration.parse(AtomicText.read(new File(getFilesDir(),
                LaunchConfiguration.FILE)));
        if (last == null)
            return null;
        File game = new File(last.gameDir);
        if (!game.isDirectory())
            return null;
        SessionTracker.Verdict v = SessionTracker.classify(last, AtomicText.read(new File(game,
                SessionTracker.SESSION)), AtomicText.read(new File(game, SessionTracker.MARKER)), running);
        return SessionTracker.record(game, last, v, System.currentTimeMillis());
    }

    /** failures one after another: go on, Safe Mode once, the last good profile back, the report or the log */
    private void askRecovery(SessionTracker.Record last, boolean lastGood, Runnable proceed) {
        dismissDialog();
        List<String> labels = new ArrayList<String>();
        List<Runnable> actions = new ArrayList<Runnable>();
        labels.add("JALANKAN LAGI");
        actions.add(proceed);
        labels.add("MAIN TANPA PROFIL ASI/AI (SEKALI INI)");
        actions.add(() -> {
            noAsiProfilesOnce = true;
            proceed.run();
        });
        List<String> sessionProfiles = AsiCompatibilityCache.readLastSessionProfiles(currentDir());
        if (!sessionProfiles.isEmpty()) {
            labels.add("NONAKTIFKAN PROFIL ASI TERAKHIR");
            actions.add(() -> {
                ensureAsiCompatCache().disableLastApprovedProfile(currentDir(), installationIdNow());
                Toast.makeText(this, "Profil ASI terakhir dinonaktifkan.", Toast.LENGTH_SHORT).show();
            });
        }
        labels.add("SAFE MODE (SEKALI INI: TANPA PLUGIN, CLEO, LUA)");
        actions.add(() -> {
            safeModeOnce = true;
            proceed.run();
        });
        if (lastGood) {
            labels.add("PULIHKAN PROFIL TERAKHIR YANG BERJALAN BAIK");
            actions.add(this::restoreLastGoodProfile);
        }
        labels.add("LIHAT LAPORAN CRASH");
        actions.add(this::showCrashReport);
        labels.add("EKSPOR LOG DIAGNOSTIK");
        actions.add(this::pickDiagnosticExport);
        dialog = new AlertDialog.Builder(this)
                .setTitle("Pemulihan game · " + last.outcome.label())
                .setItems(labels.toArray(new String[0]), (d, which) -> {
                    dialog = null;
                    actions.get(which).run();
                })
                .setNegativeButton("BATAL", (d, w) -> dialog = null)
                .show();
        Toast.makeText(this, "Sesi terakhir: " + last.outcome.label() + (last.stage.isEmpty() ? ""
                : " (tahap " + last.stage + ")") + ". Tidak ada file yang dihapus.", Toast.LENGTH_LONG).show();
    }

    private void restoreLastGoodProfile() {
        if (gameProcessRunning()) {
            showResult("PROFIL", "Game sedang berjalan. Tutup game dulu.");
            return;
        }
        final File dir = currentDir();
        libraryWork.execute(() -> {
            String error = SessionTracker.restoreLastGood(dir, System.currentTimeMillis());
            handler.post(() -> {
                if (isFinishing())
                    return;
                showResult("PROFIL", error == null ? "Profil yang terakhir berjalan baik dipulihkan (file sebelumnya "
                        + "disimpan di cadangan profil). Tekan PLAY untuk mencoba." : "Gagal: " + error);
                rebuildModList();
                refreshSubPage();
            });
        });
    }

    private void showCrashReport() {
        final File log = logFile();
        libraryWork.execute(() -> {
            byte[] tail = log.isFile() ? LogPayload.readTail(log, LogPayload.MAX_LOG_BYTES) : null;
            String report = SessionTracker.crashReport(tail == null ? null
                    : new String(tail, java.nio.charset.StandardCharsets.UTF_8));
            handler.post(() -> {
                if (isFinishing())
                    return;
                dismissDialog();
                final String text = report == null ? "port.log tidak memuat laporan crash. Crash yang tidak "
                        + "tertangkap (misalnya ditutup Android) tidak meninggalkan laporan." : report;
                dialog = new AlertDialog.Builder(this).setTitle("LAPORAN CRASH TERAKHIR").setMessage(text)
                        .setPositiveButton("SALIN", (d, w) -> {
                            dialog = null;
                            ClipboardManager clipboard = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
                            clipboard.setPrimaryClip(ClipData.newPlainText("GTA IND crash", text));
                            Toast.makeText(this, "Laporan crash disalin", Toast.LENGTH_SHORT).show();
                        })
                        .setNegativeButton("TUTUP", (d, w) -> dialog = null).show();
            });
        });
    }

    private void pickDiagnosticExport() {
        Intent create = new Intent(Intent.ACTION_CREATE_DOCUMENT);
        create.addCategory(Intent.CATEGORY_OPENABLE);
        create.setType("text/plain");
        create.putExtra(Intent.EXTRA_TITLE, "gtaind-diagnostik.txt");
        try {
            startActivityForResult(create, REQUEST_EXPORT_DIAGNOSTIC);
        } catch (ActivityNotFoundException e) {
            Toast.makeText(this, "Pemilih file tidak tersedia di perangkat ini", Toast.LENGTH_LONG).show();
        }
    }

    private void writeDiagnosticExport(Uri uri) {
        final File dir = currentDir(), log = logFile();
        final String installationId = installationIdNow();
        final android.content.Context app = getApplicationContext();
        libraryWork.execute(() -> {
            byte[] tail = log.isFile() ? LogPayload.readTail(log, LogPayload.MAX_LOG_BYTES) : null;
            String text = SessionTracker.diagnostic(LogPayload.header(LogReporter.deviceInfo(app, log)),
                    SessionTracker.history(dir), installationId,
                    tail == null ? null : new String(tail, java.nio.charset.StandardCharsets.UTF_8),
                    LogPayload.MAX_LOG_BYTES);
            boolean ok;
            try (java.io.OutputStream out = getContentResolver().openOutputStream(uri, "w")) {
                if (out == null)
                    throw new java.io.IOException("no stream");
                out.write(text.getBytes(java.nio.charset.StandardCharsets.UTF_8));
                ok = true;
            } catch (java.io.IOException | RuntimeException e) {
                ok = false;
            }
            final boolean done = ok;
            handler.post(() -> Toast.makeText(this, done ? "Log diagnostik diekspor" : "Ekspor gagal",
                    Toast.LENGTH_LONG).show());
        });
    }

    // the CRASH RECOVERY page

    private void openCrashRecovery() {
        recoveryHistory = null;
        openSubPage("CRASH RECOVERY", this::fillCrashRecovery);
        loadCrashRecovery();
    }

    private void loadCrashRecovery() {
        final File dir = currentDir(), log = logFile();
        final boolean running = gameProcessRunning();
        libraryWork.execute(() -> {
            recordLastSession(running);
            List<SessionTracker.Record> history = SessionTracker.history(dir);
            boolean lastGood = SessionTracker.hasLastGood(dir);
            byte[] tail = log.isFile() ? LogPayload.readTail(log, LogPayload.MAX_LOG_BYTES) : null;
            String crash = SessionTracker.crashReport(tail == null ? null
                    : new String(tail, java.nio.charset.StandardCharsets.UTF_8));
            handler.post(() -> {
                recoveryHistory = history;
                recoveryLastGood = lastGood;
                recoveryCrash = crash;
                refreshSubPage();
            });
        });
    }

    private void fillCrashRecovery() {
        List<SessionTracker.Record> history = recoveryHistory;
        if (history == null) {
            LinearLayout wait = ui.card();
            ui.cardTitle(wait, "MEMBACA\u2026", "Membaca riwayat sesi. Tidak ada yang diubah.");
            addCard(subPage, wait);
            return;
        }
        String id = installationIdNow();
        LinearLayout sessions = ui.card();
        ui.cardTitle(sessions, "SESI TERAKHIR", "Dari catatan launcher dan game (session.json, penanda crash). "
                + "\"Diduga crash\" berarti game berhenti tanpa laporan; bukan bukti pasti.");
        int shown = 0;
        for (int i = history.size() - 1; i >= 0 && shown < 10; i--) {
            SessionTracker.Record r = history.get(i);
            if (!r.installationId.equals(id))
                continue;
            TextView line = ui.text(when(r.time) + "  \u00b7  " + r.outcome.label()
                    + (r.stage.isEmpty() ? "" : "  (tahap " + r.stage + ")"), 12f,
                    r.outcome.failure() ? LauncherUi.AMBER : LauncherUi.TEXT_DIM, false);
            line.setPadding(0, ui.sdp(4), 0, 0);
            sessions.addView(line);
            shown++;
        }
        if (shown == 0)
            sessions.addView(ui.text("Belum ada sesi tercatat untuk instalasi ini.", 12f, LauncherUi.TEXT_DIM, false));
        addCard(subPage, sessions);

        LinearLayout tools = ui.card();
        ui.cardTitle(tools, "PEMULIHAN", "Tidak ada file yang dihapus. Safe Mode hanya untuk satu sesi: plugin, "
                + "skrip CLEO dan Lua instalasi tidak dijalankan.");
        TextView safe = ui.button("MAIN DENGAN SAFE MODE", LauncherUi.BUTTON_PRIMARY);
        safe.setOnClickListener(v -> {
            safeModeOnce = true;
            startGame();
        });
        TextView noAiProf = ui.button("MAIN TANPA PROFIL ASI/AI", LauncherUi.BUTTON_SECONDARY);
        noAiProf.setOnClickListener(v -> {
            noAsiProfilesOnce = true;
            startGame();
        });
        TextView good = ui.button("PULIHKAN PROFIL BAIK", LauncherUi.BUTTON_SECONDARY);
        good.setEnabled(recoveryLastGood);
        good.setAlpha(recoveryLastGood ? 1f : 0.4f);
        good.setOnClickListener(v -> restoreLastGoodProfile());
        TextView report = ui.button("LAPORAN CRASH", LauncherUi.BUTTON_SECONDARY);
        report.setOnClickListener(v -> showCrashReport());
        TextView export = ui.button("EKSPOR LOG DIAGNOSTIK", LauncherUi.BUTTON_SECONDARY);
        export.setOnClickListener(v -> pickDiagnosticExport());
        tools.addView(buttonRow(safe, noAiProf), ui.matchWrap());
        tools.addView(buttonRow(good, report), ui.matchWrap());
        tools.addView(buttonRow(export), ui.matchWrap());
        List<String> activeAsiProfs = AsiCompatibilityCache.readLastSessionProfiles(currentDir());
        if (!activeAsiProfs.isEmpty()) {
            tools.addView(ui.text("Profil ASI aktif pada sesi terakhir (informasi konteks, bukan bukti penyebab crash): "
                    + activeAsiProfs.size() + " profil.", 11f, LauncherUi.TEXT_FAINT, false));
            TextView disableLast = ui.button("NONAKTIFKAN PROFIL ASI TERAKHIR", LauncherUi.BUTTON_SECONDARY);
            disableLast.setOnClickListener(v -> {
                boolean off = ensureAsiCompatCache().disableLastApprovedProfile(currentDir(), installationIdNow());
                Toast.makeText(this, off ? "Profil ASI terakhir dinonaktifkan." : "Tidak ada profil aktif.",
                        Toast.LENGTH_SHORT).show();
                refreshSubPage();
            });
            tools.addView(buttonRow(disableLast), ui.matchWrap());
        }
        if (recoveryCrash != null) {
            String first = recoveryCrash.substring(0, Math.min(recoveryCrash.length(), 300));
            TextView crash = ui.text(first, 11f, LauncherUi.TEXT_FAINT, false);
            crash.setPadding(0, ui.sdp(6), 0, 0);
            tools.addView(crash);
        }
        addCard(subPage, tools);
    }

    // the SAVE MANAGER page

    private void openSaveManager() {
        saveBackups = null;
        openSubPage("SAVE MANAGER", this::fillSaveManager);
        loadSaveManager();
    }

    private void loadSaveManager() {
        final File dir = currentDir();
        final String id = installationIdNow();
        libraryWork.execute(() -> {
            List<SaveManager.Backup> backups = SaveManager.list(dir, id);
            int[] counts = new int[SaveManager.Category.values().length];
            for (SaveManager.Category c : SaveManager.Category.values())
                counts[c.ordinal()] = SaveManager.filesOf(dir, c).size();
            List<String[]> slots = new ArrayList<String[]>();
            for (String path : SaveManager.filesOf(dir, SaveManager.Category.SAVES))
                slots.add(new String[]{path, SaveManager.inspectSave(new File(dir, path)).line()});
            handler.post(() -> {
                saveBackups = backups;
                saveCounts = counts;
                saveSlots = slots;
                refreshSubPage();
            });
        });
    }

    /** one change of the Save Manager, off the UI thread; refused while the game runs (it writes these files) */
    private void saveWork(String title, java.util.function.Supplier<String> work) {
        if (saveBusy)
            return;
        if (gameProcessRunning()) {
            showResult(title, "Game sedang berjalan. Tutup game dulu (save bisa sedang ditulis).");
            return;
        }
        saveBusy = true;
        busyDialog(title, "Sedang bekerja\u2026", null);
        libraryWork.execute(() -> {
            String message = work.get();
            handler.post(() -> {
                saveBusy = false;
                if (isFinishing())
                    return;
                showResult(title, message);
                loadSaveManager();
            });
        });
    }

    private void fillSaveManager() {
        List<SaveManager.Backup> backups = saveBackups;
        if (backups == null) {
            LinearLayout wait = ui.card();
            ui.cardTitle(wait, "MEMBACA\u2026", "Membaca save dan cadangan. Tidak ada yang diubah.");
            addCard(subPage, wait);
            return;
        }
        final File dir = currentDir();
        final String id = installationIdNow();

        LinearLayout slots = ui.card();
        ui.cardTitle(slots, "SAVE GAME", "user/GTASAsf1-8.b, diperiksa seperti game memeriksanya (ukuran, tanda "
                + "BLOCK, checksum).");
        for (String[] s : saveSlots) {
            TextView line = ui.text(s[0].substring(s[0].lastIndexOf('/') + 1) + "  \u00b7  " + s[1], 12f,
                    LauncherUi.TEXT_DIM, false);
            line.setPadding(0, ui.sdp(4), 0, 0);
            slots.addView(line);
        }
        if (saveSlots.isEmpty())
            slots.addView(ui.text("Belum ada save di folder ini.", 12f, LauncherUi.TEXT_DIM, false));
        StringBuilder counts = new StringBuilder();
        for (SaveManager.Category c : SaveManager.Category.values())
            counts.append(counts.length() == 0 ? "" : "  \u00b7  ").append(c.label).append(": ")
                    .append(saveCounts[c.ordinal()]);
        TextView all = ui.text(counts.toString(), 11f, LauncherUi.TEXT_FAINT, false);
        all.setPadding(0, ui.sdp(6), 0, 0);
        slots.addView(all);
        TextView backupAll = ui.button("BACKUP SEMUA", LauncherUi.BUTTON_PRIMARY);
        backupAll.setOnClickListener(v -> saveWork("BACKUP", () -> {
            StringBuilder out = new StringBuilder();
            long now = System.currentTimeMillis();
            for (SaveManager.Category c : SaveManager.Category.values()) {
                SaveManager.Result r = SaveManager.backup(dir, id, c, "manual", false, now);
                if (r.error != null)
                    out.append(c.label).append(": gagal: ").append(r.error).append('\n');
                for (String l : r.lines)
                    out.append(l).append('\n');
            }
            return out.length() == 0 ? "Tidak ada file untuk dicadangkan." : out.toString();
        }));
        TextView backupOne = ui.button("BACKUP KATEGORI", LauncherUi.BUTTON_SECONDARY);
        backupOne.setOnClickListener(v -> chooseBackupCategory(dir, id));
        TextView importZip = ui.button("IMPOR ZIP", LauncherUi.BUTTON_SECONDARY);
        importZip.setOnClickListener(v -> pickBackupImport());
        slots.addView(buttonRow(backupAll, backupOne, importZip), ui.matchWrap());
        addCard(subPage, slots);

        LinearLayout auto = ui.card();
        final String mode = SaveManager.autoMode(prefs.getString(LauncherSettings.KEY_SAVE_AUTO, null));
        final int keep = SaveManager.keep(prefs.getInt(LauncherSettings.KEY_SAVE_KEEP, SaveManager.DEFAULT_KEEP));
        ui.cardTitle(auto, "BACKUP OTOMATIS", "Dibuat sebelum game dijalankan; kategori yang tidak berubah dilewati. "
                + "Hanya cadangan otomatis lama yang dihapus (di dalam folder cadangan), cadangan manual tetap.");
        String modeLabel = mode.equals(SaveManager.AUTO_OFF) ? "MATI" : mode.equals(SaveManager.AUTO_DAILY)
                ? "HARIAN" : "SETIAP MAIN";
        TextView modeButton = ui.button("OTOMATIS: " + modeLabel, LauncherUi.BUTTON_SECONDARY);
        modeButton.setOnClickListener(v -> {
            String next = mode.equals(SaveManager.AUTO_LAUNCH) ? SaveManager.AUTO_DAILY
                    : mode.equals(SaveManager.AUTO_DAILY) ? SaveManager.AUTO_OFF : SaveManager.AUTO_LAUNCH;
            prefs.edit().putString(LauncherSettings.KEY_SAVE_AUTO, next).apply();
            refreshSubPage();
        });
        TextView keepButton = ui.button("SIMPAN " + keep + " TERAKHIR", LauncherUi.BUTTON_SECONDARY);
        keepButton.setOnClickListener(v -> {
            int[] choices = SaveManager.KEEP_CHOICES;
            int next = choices[0];
            for (int i = 0; i < choices.length; i++)
                if (choices[i] == keep)
                    next = choices[(i + 1) % choices.length];
            prefs.edit().putInt(LauncherSettings.KEY_SAVE_KEEP, next).apply();
            refreshSubPage();
        });
        auto.addView(buttonRow(modeButton, keepButton), ui.matchWrap());
        addCard(subPage, auto);

        LinearLayout list = ui.card();
        ui.cardTitle(list, "CADANGAN", "Disimpan di .gtaind/backups/ instalasi ini. Memulihkan selalu mencadangkan "
                + "file yang akan ditimpa lebih dulu.");
        int shown = 0;
        for (SaveManager.Backup b : backups) {
            if (shown++ == 40) {
                list.addView(ui.text("\u2026 dan " + (backups.size() - 40) + " lainnya", 11f, LauncherUi.TEXT_FAINT,
                        false));
                break;
            }
            String label = b.usable() ? when(b.createdAt) + "  \u00b7  " + b.category.label + "  \u00b7  " + b.kind
                    + "  \u00b7  " + b.files.size() + " file" : b.dir.getName() + "  \u00b7  " + b.error;
            TextView row = ui.button(label, LauncherUi.BUTTON_GHOST);
            row.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
            row.setOnClickListener(v -> backupActions(b));
            list.addView(row, ui.matchWrap());
        }
        if (backups.isEmpty())
            list.addView(ui.text("Belum ada cadangan.", 12f, LauncherUi.TEXT_DIM, false));
        addCard(subPage, list);
    }

    private void chooseBackupCategory(File dir, String id) {
        dismissDialog();
        final SaveManager.Category[] all = SaveManager.Category.values();
        String[] labels = new String[all.length];
        for (int i = 0; i < all.length; i++)
            labels[i] = all[i].label + " (" + saveCounts[i] + " file)";
        dialog = new AlertDialog.Builder(this).setTitle("BACKUP KATEGORI")
                .setItems(labels, (d, which) -> {
                    dialog = null;
                    saveWork("BACKUP", () -> {
                        SaveManager.Result r = SaveManager.backup(dir, id, all[which], "manual", false,
                                System.currentTimeMillis());
                        if (r.error != null)
                            return "Gagal: " + r.error;
                        return r.backup == null ? "Tidak ada file untuk dicadangkan." : String.join("\n", r.lines);
                    });
                })
                .setNegativeButton("BATAL", (d, w) -> dialog = null).show();
    }

    private void backupActions(SaveManager.Backup b) {
        dismissDialog();
        final File dir = currentDir();
        final String id = installationIdNow();
        if (!b.usable()) {
            dialog = new AlertDialog.Builder(this).setTitle("CADANGAN TIDAK LENGKAP")
                    .setMessage(b.error + "\n\nCadangan ini tidak bisa dipulihkan.")
                    .setPositiveButton("HAPUS", (d, w) -> {
                        dialog = null;
                        confirmDeleteBackup(b);
                    })
                    .setNegativeButton("TUTUP", (d, w) -> dialog = null).show();
            return;
        }
        String[] actions = {"PULIHKAN", "PERIKSA INTEGRITAS", "EKSPOR ZIP", "HAPUS"};
        dialog = new AlertDialog.Builder(this).setTitle(b.category.label + " \u00b7 " + when(b.createdAt))
                .setItems(actions, (d, which) -> {
                    dialog = null;
                    if (which == 0)
                        chooseRestoreFiles(b, dir, id);
                    else if (which == 1)
                        saveWork("PERIKSA", () -> {
                            String bad = SaveManager.verify(b);
                            return bad == null ? "Semua " + b.files.size() + " file cocok dengan hash-nya." : bad;
                        });
                    else if (which == 2)
                        pickBackupExport(b);
                    else
                        confirmDeleteBackup(b);
                })
                .setNegativeButton("TUTUP", (d, w) -> dialog = null).show();
    }

    /** which files (a save slot, a mission, or all), then the restore, after a confirmation */
    private void chooseRestoreFiles(SaveManager.Backup b, File dir, String id) {
        final String[] names = new String[b.files.size()];
        final boolean[] chosen = new boolean[names.length];
        for (int i = 0; i < names.length; i++) {
            names[i] = b.files.get(i).path;
            chosen[i] = true;
        }
        final boolean foreign = !(b.fromInstallation.isEmpty() ? b.installationId : b.fromInstallation).equals(id);
        dialog = new AlertDialog.Builder(this).setTitle("PULIHKAN FILE")
                .setMultiChoiceItems(names, chosen, (d, which, on) -> chosen[which] = on)
                .setPositiveButton("PULIHKAN", (d, w) -> {
                    dialog = null;
                    List<String> only = new ArrayList<String>();
                    for (int i = 0; i < names.length; i++)
                        if (chosen[i])
                            only.add(names[i]);
                    if (only.isEmpty())
                        return;
                    dialog = new AlertDialog.Builder(this).setTitle("Timpa " + only.size() + " file?")
                            .setMessage((foreign ? "Cadangan ini dari INSTALASI LAIN. " : "")
                                    + "File saat ini dicadangkan dulu (pre-restore), lalu diganti. Bila ada yang "
                                    + "gagal, semua dikembalikan seperti semula.")
                            .setPositiveButton("YA, PULIHKAN", (d2, w2) -> {
                                dialog = null;
                                saveWork("PULIHKAN", () -> {
                                    SaveManager.Result r = SaveManager.restore(dir, b, id, foreign, only,
                                            System.currentTimeMillis());
                                    return (r.error != null ? "Gagal: " + r.error + "\n" : "")
                                            + String.join("\n", r.lines);
                                });
                            })
                            .setNegativeButton("BATAL", (d2, w2) -> dialog = null).show();
                })
                .setNegativeButton("BATAL", (d, w) -> dialog = null).show();
    }

    private void confirmDeleteBackup(SaveManager.Backup b) {
        final File dir = currentDir();
        dialog = new AlertDialog.Builder(this).setTitle("Hapus cadangan ini?")
                .setMessage(b.dir.getName() + "\nHanya folder cadangan ini yang dihapus; save di game tidak disentuh.")
                .setPositiveButton("HAPUS", (d, w) -> {
                    dialog = null;
                    saveWork("HAPUS", () -> {
                        String error = SaveManager.deleteBackup(dir, b);
                        return error == null ? "Cadangan dihapus." : "Gagal: " + error;
                    });
                })
                .setNegativeButton("BATAL", (d, w) -> dialog = null).show();
    }

    private void pickBackupExport(SaveManager.Backup b) {
        saveExport = b;
        Intent create = new Intent(Intent.ACTION_CREATE_DOCUMENT);
        create.addCategory(Intent.CATEGORY_OPENABLE);
        create.setType("application/zip");
        create.putExtra(Intent.EXTRA_TITLE, "gtaind-" + b.category.id + "-" + b.dir.getName() + ".zip");
        try {
            startActivityForResult(create, REQUEST_EXPORT_BACKUP);
        } catch (ActivityNotFoundException e) {
            Toast.makeText(this, "Pemilih file tidak tersedia di perangkat ini", Toast.LENGTH_LONG).show();
        }
    }

    private void writeBackupExport(Uri uri) {
        final SaveManager.Backup b = saveExport;
        saveExport = null;
        if (b == null)
            return;
        libraryWork.execute(() -> {
            String error;
            try (java.io.OutputStream out = getContentResolver().openOutputStream(uri, "w")) {
                error = out == null ? "tidak bisa menulis" : SaveManager.export(b, out);
            } catch (java.io.IOException | RuntimeException e) {
                error = "tidak bisa menulis";
            }
            final String failed = error;
            handler.post(() -> Toast.makeText(this, failed == null ? "Cadangan diekspor" : "Ekspor gagal: " + failed,
                    Toast.LENGTH_LONG).show());
        });
    }

    private void pickBackupImport() {
        Intent pick = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        pick.addCategory(Intent.CATEGORY_OPENABLE);
        pick.setType("*/*");
        try {
            startActivityForResult(pick, REQUEST_IMPORT_BACKUP);
        } catch (ActivityNotFoundException e) {
            Toast.makeText(this, "Pemilih file tidak tersedia di perangkat ini", Toast.LENGTH_LONG).show();
        }
    }

    /** an import only adds a backup (nothing of the game is replaced until the player restores it) */
    private void readBackupImport(Uri uri) {
        final File dir = currentDir();
        final String id = installationIdNow();
        saveWork("IMPOR", () -> {
            try (java.io.InputStream in = getContentResolver().openInputStream(uri)) {
                if (in == null)
                    return "Gagal: file tidak terbaca";
                SaveManager.Result r = SaveManager.importZip(dir, id, in, System.currentTimeMillis());
                return r.error != null ? "Gagal: " + r.error : String.join("\n", r.lines)
                        + "\nBelum ada file game yang diganti: pilih cadangan ini lalu PULIHKAN.";
            } catch (java.io.IOException | RuntimeException e) {
                return "Gagal: file tidak terbaca";
            }
        });
    }

    // ---- v1.1.0 (55) P07: PROFIL & KONFLIK ------------------------------------------------------------------------

    private String profileText;            // modloader.ini as last read (null: unreadable)
    private String profileView;            // the profile whose order and conflicts are shown (null: the active one)
    private List<ModProfiles.Pack> profileOrder;
    private ModConflicts.Report profileConflicts;
    private List<File> profileBackups = new ArrayList<File>();
    private boolean profileBusy;
    private String profileExport;          // the text waiting for the export file the player picks

    private void openProfiles() {
        profileText = null;
        profileConflicts = null;
        profileView = null;
        openSubPage("PROFIL & KONFLIK", this::fillProfiles);
        loadProfiles();
    }

    private void loadProfiles() {
        final File dir = currentDir();
        final String view = profileView;
        libraryWork.execute(() -> {
            String text = ModProfiles.read(dir);
            List<ModProfiles.Pack> order = null;
            ModConflicts.Report report = null;
            if (text != null) {
                String shown = view != null && ModProfiles.exists(text, view) ? view : null;
                order = ModProfiles.loadOrder(text, shown, GameFolder.packNames(dir));
                report = ModConflicts.scan(dir, text, shown);
            }
            List<File> backups = ModProfiles.backups(dir);
            final List<ModProfiles.Pack> o = order;
            final ModConflicts.Report r = report;
            handler.post(() -> {
                profileText = text == null ? "" : text;
                profileOrder = o;
                profileConflicts = r;
                profileBackups = backups;
                GameInstallationRegistry.Installation active = library != null ? library.active() : null;
                if (text != null && active != null && !ModProfiles.active(text).equals(active.profile)) {
                    active.profile = ModProfiles.active(text);
                    saveLibrary();
                }
                refreshSubPage();
            });
        });
    }

    /** one change of modloader.ini, off the UI thread; refused while the game runs (it reads the file) */
    private void changeProfiles(String done, java.util.function.Function<String, ModProfiles.Change> change) {
        if (profileBusy)
            return;
        if (gameProcessRunning()) {
            showResult("PROFIL", "Game sedang berjalan. Tutup game dulu, lalu ubah profil.");
            return;
        }
        final File dir = currentDir();
        profileBusy = true;
        libraryWork.execute(() -> {
            String error;
            String text = ModProfiles.read(dir);
            if (text == null) {
                error = "modloader.ini tidak terbaca";
            } else {
                ModProfiles.Change c = change.apply(text);
                error = c.error != null ? c.error : ModProfiles.write(dir, c.text, System.currentTimeMillis());
            }
            final String failed = error;
            handler.post(() -> {
                profileBusy = false;
                if (isFinishing())
                    return;
                Toast.makeText(this, failed == null ? done : "Gagal: " + failed, Toast.LENGTH_LONG).show();
                rebuildModList();
                pluginReport = null;
                loadProfiles();
            });
        });
    }

    private void askProfileName(String title, String initial, java.util.function.Consumer<String> then) {
        dismissDialog();
        final EditText input = new EditText(this);
        input.setSingleLine(true);
        input.setHint("Huruf, angka, spasi, _ atau - (maks. " + ModProfiles.MAX_NAME + ")");
        if (initial != null)
            input.setText(initial);
        dialog = new AlertDialog.Builder(this).setTitle(title).setView(input)
                .setPositiveButton("OK", (d, w) -> {
                    dialog = null;
                    String name = ModProfiles.validName(input.getText().toString());
                    if (name == null)
                        Toast.makeText(this, "Nama profil tidak valid", Toast.LENGTH_LONG).show();
                    else
                        then.accept(name);
                })
                .setNegativeButton("BATAL", (d, w) -> dialog = null).show();
    }

    private void fillProfiles() {
        String text = profileText;
        if (text == null) {
            LinearLayout wait = ui.card();
            ui.cardTitle(wait, "MEMBACA\u2026", "Membaca modloader.ini dan memeriksa konflik. Tidak ada yang diubah.");
            addCard(subPage, wait);
            return;
        }
        final String active = ModProfiles.active(text);
        final String view = profileView != null && ModProfiles.exists(text, profileView) ? profileView : active;
        LinearLayout card = ui.card();
        ui.cardTitle(card, "PROFIL MOD", "Aktif: " + active + "\nDisimpan di modloader/modloader.ini (dibaca game, "
                + "layar PENGATURAN MOD dan ModLoader PC). Tiap perubahan menyimpan salinan file lama dulu.");
        for (String name : ModProfiles.names(text)) {
            boolean isActive = name.equalsIgnoreCase(active);
            TextView row = ui.button((isActive ? "\u2713 " : "") + name + (name.equalsIgnoreCase(view) && !isActive
                    ? "  (dilihat)" : ""), isActive ? LauncherUi.BUTTON_PRIMARY : LauncherUi.BUTTON_SECONDARY);
            row.setOnClickListener(v -> profileActions(name, isActive));
            card.addView(row, ui.matchWrap());
        }
        TextView create = ui.button("BUAT PROFIL", LauncherUi.BUTTON_SECONDARY);
        create.setOnClickListener(v -> askProfileName("PROFIL BARU", null,
                name -> changeProfiles("Profil " + name + " dibuat", t -> ModProfiles.create(t, name))));
        TextView importButton = ui.button("IMPOR", LauncherUi.BUTTON_SECONDARY);
        importButton.setOnClickListener(v -> pickProfileImport());
        TextView restore = ui.button("PULIHKAN", LauncherUi.BUTTON_SECONDARY);
        restore.setOnClickListener(v -> chooseProfileBackup());
        card.addView(buttonRow(create, importButton, restore), ui.matchWrap());
        addCard(subPage, card);

        LinearLayout orderCard = ui.card();
        ui.cardTitle(orderCard, "URUTAN MUAT \u00b7 " + view, "Atas dimuat dulu, bawah belakangan: file yang sama "
                + "dari dua mod, yang bawah menang (prioritas 1\u2013100, lalu nama folder). Ketuk mod untuk "
                + "mengubah prioritasnya di profil ini.");
        List<ModProfiles.Pack> order = profileOrder;
        if (order == null || order.isEmpty()) {
            orderCard.addView(ui.text("Tidak ada pack di modloader/.", 12f, LauncherUi.TEXT_DIM, false));
        } else {
            int n = 1;
            for (ModProfiles.Pack k : order) {
                TextView row = ui.text((k.enabled ? (n++) + ". " : "\u2013 ") + k.name + "   " + (k.enabled
                        ? "prioritas " + k.priority : "mati"), 12.5f, k.enabled ? LauncherUi.TEXT : LauncherUi.TEXT_DIM,
                        false);
                row.setPadding(0, ui.sdp(6), 0, ui.sdp(6));
                if (k.enabled)
                    row.setOnClickListener(v -> askPriority(view, k));
                orderCard.addView(row, ui.matchWrap());
            }
        }
        addCard(subPage, orderCard);

        LinearLayout conflicts = ui.card();
        ModConflicts.Report r = profileConflicts;
        if (r == null) {
            ui.cardTitle(conflicts, "KONFLIK", "Memeriksa\u2026");
        } else {
            ui.cardTitle(conflicts, "KONFLIK \u00b7 " + r.profile, r.count(true) + " pasti, " + r.count(false)
                    + " mungkin, dari " + r.files + " file pack aktif" + (r.truncated ? " (dipotong: terlalu banyak "
                    + "file)" : "") + ". PASTI: aturan engine memastikan hanya satu yang dipakai (atau keduanya "
                    + "jalan). MUNGKIN: tergantung hal yang tidak diperiksa di sini.");
            StringBuilder b = new StringBuilder();
            int shown = 0;
            for (boolean confirmed : new boolean[]{true, false})
                for (ModConflicts.Conflict c : r.conflicts)
                    if (c.confirmed == confirmed && shown++ < 80)
                        b.append(c.line()).append('\n');
            if (shown > 80)
                b.append("\u2026 dan ").append(shown - 80).append(" lagi (SALIN untuk semua)");
            conflicts.addView(ui.text(b.length() == 0 ? "Tidak ada konflik." : b.toString().trim(), 12f,
                    LauncherUi.TEXT_DIM, false));
            TextView copy = ui.button("SALIN DAFTAR KONFLIK", LauncherUi.BUTTON_SECONDARY);
            copy.setOnClickListener(v -> {
                StringBuilder all = new StringBuilder("Konflik profil " + r.profile + "\n");
                for (ModConflicts.Conflict c : r.conflicts)
                    all.append(c.line()).append('\n');
                ClipboardManager clip = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
                if (clip != null)
                    clip.setPrimaryClip(ClipData.newPlainText("Konflik mod GTA IND", all.toString()));
                Toast.makeText(this, "Daftar konflik disalin", Toast.LENGTH_SHORT).show();
            });
            conflicts.addView(buttonRow(copy), ui.matchWrap());
        }
        addCard(subPage, conflicts);
    }

    private void profileActions(String name, boolean isActive) {
        dismissDialog();
        List<String> labels = new ArrayList<String>();
        List<Runnable> actions = new ArrayList<Runnable>();
        if (!isActive) {
            labels.add("Aktifkan");
            actions.add(() -> changeProfiles("Profil aktif: " + name, t -> ModProfiles.setActive(t, name)));
        }
        labels.add("Lihat urutan & konflik");
        actions.add(() -> {
            profileView = name;
            profileConflicts = null;
            refreshSubPage();
            loadProfiles();
        });
        labels.add("Duplikat");
        actions.add(() -> askProfileName("DUPLIKAT " + name, name + " 2",
                to -> changeProfiles("Profil " + to + " dibuat", t -> ModProfiles.duplicate(t, name, to))));
        labels.add("Ganti nama");
        actions.add(() -> askProfileName("GANTI NAMA " + name, name,
                to -> changeProfiles("Profil jadi " + to, t -> ModProfiles.rename(t, name, to))));
        labels.add("Ekspor ke file");
        actions.add(() -> pickProfileExport(name));
        if (!isActive) {
            labels.add("Hapus");
            actions.add(() -> {
                dismissDialog();
                dialog = new AlertDialog.Builder(this).setTitle("HAPUS PROFIL " + name + "?")
                        .setMessage("Bagian [Profiles." + name + ".*] dihapus dari modloader.ini. Mod dan filenya "
                                + "tidak disentuh. Salinan file lama disimpan (PULIHKAN).")
                        .setPositiveButton("HAPUS", (d, w) -> {
                            dialog = null;
                            changeProfiles("Profil " + name + " dihapus", t -> ModProfiles.delete(t, name));
                        })
                        .setNegativeButton("BATAL", (d, w) -> dialog = null).show();
            });
        }
        dialog = new AlertDialog.Builder(this).setTitle(name)
                .setItems(labels.toArray(new String[0]), (d, which) -> {
                    dialog = null;
                    actions.get(which).run();
                })
                .setNegativeButton("TUTUP", (d, w) -> dialog = null).show();
    }

    private void askPriority(String profile, ModProfiles.Pack pack) {
        dismissDialog();
        final EditText input = new EditText(this);
        input.setSingleLine(true);
        input.setInputType(InputType.TYPE_CLASS_NUMBER);
        input.setText(String.valueOf(pack.priority));
        dialog = new AlertDialog.Builder(this).setTitle("PRIORITAS " + pack.name)
                .setMessage("1\u2013100 di profil " + profile + ". Lebih tinggi = dimuat belakangan = menang. Bawaan 50.")
                .setView(input)
                .setPositiveButton("SIMPAN", (d, w) -> {
                    dialog = null;
                    int value;
                    try {
                        value = Integer.parseInt(input.getText().toString().trim());
                    } catch (NumberFormatException e) {
                        value = -1;
                    }
                    final int v = value;
                    changeProfiles("Prioritas " + pack.name + " = " + v,
                            t -> ModProfiles.setPriority(t, profile, pack.name, v));
                })
                .setNegativeButton("BATAL", (d, w) -> dialog = null).show();
    }

    private void pickProfileExport(String name) {
        String text = profileText;
        if (text == null)
            return;
        profileExport = ModProfiles.exportText(text, name);
        Intent create = new Intent(Intent.ACTION_CREATE_DOCUMENT);
        create.addCategory(Intent.CATEGORY_OPENABLE);
        create.setType("text/plain");
        create.putExtra(Intent.EXTRA_TITLE, "profil-" + name + ".ini");
        try {
            startActivityForResult(create, REQUEST_EXPORT_PROFILE);
        } catch (ActivityNotFoundException e) {
            Toast.makeText(this, "Pemilih file tidak tersedia di perangkat ini", Toast.LENGTH_LONG).show();
        }
    }

    private void writeProfileExport(Uri uri) {
        final String text = profileExport;
        profileExport = null;
        if (text == null)
            return;
        libraryWork.execute(() -> {
            boolean ok;
            try (java.io.OutputStream out = getContentResolver().openOutputStream(uri, "w")) {
                if (out == null)
                    throw new java.io.IOException("no stream");
                out.write(text.getBytes(java.nio.charset.StandardCharsets.ISO_8859_1));
                ok = true;
            } catch (java.io.IOException | RuntimeException e) {
                ok = false;
            }
            final boolean done = ok;
            handler.post(() -> Toast.makeText(this, done ? "Profil diekspor" : "Ekspor gagal", Toast.LENGTH_LONG)
                    .show());
        });
    }

    private void pickProfileImport() {
        if (gameProcessRunning()) {
            showResult("PROFIL", "Game sedang berjalan. Tutup game dulu, lalu ubah profil.");
            return;
        }
        Intent pick = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        pick.addCategory(Intent.CATEGORY_OPENABLE);
        pick.setType("*/*");
        try {
            startActivityForResult(pick, REQUEST_IMPORT_PROFILE);
        } catch (ActivityNotFoundException e) {
            Toast.makeText(this, "Pemilih file tidak tersedia di perangkat ini", Toast.LENGTH_LONG).show();
        }
    }

    private void readProfileImport(Uri uri) {
        libraryWork.execute(() -> {
            String text = null;
            try (java.io.InputStream in = getContentResolver().openInputStream(uri)) {
                if (in != null) {
                    java.io.ByteArrayOutputStream all = new java.io.ByteArrayOutputStream();
                    byte[] buffer = new byte[8192];
                    int n;
                    while ((n = in.read(buffer)) > 0 && all.size() <= ModProfiles.MAX_IMPORT)
                        all.write(buffer, 0, n);
                    if (all.size() <= ModProfiles.MAX_IMPORT)
                        text = new String(all.toByteArray(), java.nio.charset.StandardCharsets.ISO_8859_1);
                }
            } catch (java.io.IOException | RuntimeException ignored) {
                text = null;
            }
            final String imported = text;
            handler.post(() -> {
                if (isFinishing())
                    return;
                if (imported == null) {
                    showResult("IMPOR PROFIL", "File tidak terbaca atau lebih dari 256 KB.");
                    return;
                }
                String suggested = null;
                for (String line : imported.split("\r?\n"))
                    if (line.startsWith("; profile: "))
                        suggested = ModProfiles.validName(line.substring(11));
                askProfileName("NAMA PROFIL IMPOR", suggested, name -> changeProfiles("Profil " + name + " diimpor",
                        t -> ModProfiles.importText(t, imported, name)));
            });
        });
    }

    private void chooseProfileBackup() {
        final List<File> backups = profileBackups;
        if (backups == null || backups.isEmpty()) {
            showResult("PULIHKAN", "Belum ada salinan modloader.ini.");
            return;
        }
        java.text.DateFormat when = java.text.DateFormat.getDateTimeInstance();
        String[] labels = new String[backups.size()];
        for (int i = 0; i < labels.length; i++)
            labels[i] = when.format(new java.util.Date(ModProfiles.stampOf(backups.get(i))));
        dismissDialog();
        dialog = new AlertDialog.Builder(this).setTitle("PULIHKAN modloader.ini DARI")
                .setItems(labels, (d, which) -> {
                    dialog = null;
                    final File chosen = backups.get(which);
                    if (profileBusy)
                        return;
                    if (gameProcessRunning()) {
                        showResult("PROFIL", "Game sedang berjalan. Tutup game dulu, lalu ubah profil.");
                        return;
                    }
                    final File dir = currentDir();
                    profileBusy = true;
                    libraryWork.execute(() -> {
                        String error = ModProfiles.restore(dir, chosen, System.currentTimeMillis());
                        handler.post(() -> {
                            profileBusy = false;
                            Toast.makeText(this, error == null ? "modloader.ini dipulihkan" : "Gagal: " + error,
                                    Toast.LENGTH_LONG).show();
                            rebuildModList();
                            pluginReport = null;
                            loadProfiles();
                        });
                    });
                })
                .setNegativeButton("BATAL", (d, w) -> dialog = null).show();
    }

    private int reportGeneration, doctorPage;
    private String doctorFilter = "SEMUA";
    private List<ModDoctor.Case> doctorCases;
    private String doctorError;
    private TextView doctorScanText;

    private void doctorScanStep(int generation, String text) {
        handler.post(() -> {
            if (generation == reportGeneration && doctorScanText != null && doctorCases == null)
                doctorScanText.append("\n> " + text);
        });
    }

    private void openModDoctor() {
        doctorFilter = "SEMUA";
        doctorPage = 0;
        doctorCases = null;
        doctorError = null;
        openSubPage("DIAGNOSIS MOD", this::fillModDoctor);
        refreshPluginReport(true);
    }

    private TextView doctorButton(String label, Runnable action) {
        TextView b = ui.button(label, LauncherUi.BUTTON_SECONDARY);
        b.setOnClickListener(v -> action.run());
        return b;
    }

    private void doctorPage(String group, int page) {
        doctorFilter = group;
        doctorPage = page;
        refreshSubPage();
        if (paneScroll != null) paneScroll.scrollTo(0, 0);
    }

    private TextView doctorFilterButton(String group) {
        TextView b = doctorButton(group, () -> doctorPage(group, 0));
        if (doctorFilter.equals(group)) b.setTextColor(LauncherUi.AMBER);
        return b;
    }

    private void fillModDoctor() {
        LinearLayout top = ui.card();
        if (doctorCases == null) {
            ui.cardTitle(top, "DIAGNOSIS MOD", doctorError == null
                    ? "Memeriksa file dan laporan lokal\u2026" : doctorError);
            doctorScanText = ui.text("> Membaca instalasi aktif dan tabel CLEO", 12f, 0xff76e3b0, false);
            doctorScanText.setTypeface(android.graphics.Typeface.MONOSPACE);
            if (doctorError == null) top.addView(doctorScanText, ui.matchWrap());
            if (doctorError != null) addFullWidthAction(top, doctorButton("COBA LAGI", this::openModDoctor));
            addCard(subPage, top);
            return;
        }
        doctorScanText = null;
        List<ModDoctor.Case> selected = new java.util.ArrayList<>();
        for (ModDoctor.Case c : doctorCases)
            if ("SEMUA".equals(doctorFilter) || c.group.equals(doctorFilter)) selected.add(c);
        int start = doctorPage * 6, end = Math.min(start + 6, selected.size());
        ui.cardTitle(top, "ANALISIS LOKAL   /   " + selected.size() + " HASIL",
                "Urut dari kendala utama. Log menunjukkan sesi yang direkam dan bisa mendahului perubahan file. "
                + "AI opsional mengurutkan saran. File dan save tidak diubah.");
        top.addView(buttonRow(doctorFilterButton("SEMUA"), doctorFilterButton("CLEO"), doctorFilterButton("LUA")), ui.matchWrap());
        top.addView(buttonRow(doctorFilterButton("DYOM"), doctorFilterButton("ASI"), doctorFilterButton("PACK")), ui.matchWrap());
        top.addView(buttonRow(doctorButton("PINDAI ULANG", this::openModDoctor),
                doctorButton("MODEL AI", this::openAsiPorter)), ui.matchWrap());
        if (selected.isEmpty()) top.addView(ui.text("Tidak ada temuan di kategori ini. Periksa instalasi aktif dan folder mod.",
                12f, LauncherUi.TEXT_DIM, false));
        else top.addView(ui.text((start+1) + "\u2013" + end + " / " + selected.size(), 12f, LauncherUi.TEXT_DIM, false));
        addCard(subPage, top);
        for (int i=start; i<end; i++) {
            ModDoctor.Case c = selected.get(i);
            LinearLayout card = ui.card();
            String label = c.severity>=3 ? "BERHENTI" : c.severity==2 ? "KENDALA" : c.severity==1 ? "PERIKSA" : "INFO";
            ui.cardTitle(card, c.group + "  /  " + label + "   " + c.name,
                    android.text.TextUtils.join("\n", c.facts));
            card.addView(ui.text(c.fixes.get(0).text, 12f, LauncherUi.AMBER, false));
            card.addView(buttonRow(doctorButton("LANGKAH", () -> showResult(c.name, doctorAdvice(c))),
                    doctorButton("ANALISIS AI", () -> doctorAi(c))), ui.matchWrap());
            if (c.disabledRel != null)
                addFullWidthAction(card, doctorButton("AKTIFKAN KEMBALI", () -> confirmDoctorFix(c)));
            else if (c.fixes.contains(ModDoctor.Fix.IMGUI) && !prefs.getBoolean(LauncherSettings.KEY_LUA_IMGUI, false))
                addFullWidthAction(card, doctorButton("AKTIFKAN IMGUI", () -> confirmDoctorFix(c)));
            else if (c.fixes.contains(ModDoctor.Fix.CONFLICT))
                addFullWidthAction(card, doctorButton("TINJAU KONFLIK", this::openProfiles));
            addCard(subPage, card);
        }
        LinearLayout nav = ui.card();
        if (start>0 || end<selected.size()) {
            TextView prev = doctorButton("\u2039  SEBELUMNYA", () -> doctorPage(doctorFilter, doctorPage-1));
            TextView next = doctorButton("BERIKUTNYA  \u203a", () -> doctorPage(doctorFilter, doctorPage+1));
            prev.setEnabled(start>0);
            next.setEnabled(end<selected.size());
            if (!prev.isEnabled()) prev.setAlpha(0.4f);
            if (!next.isEnabled()) next.setAlpha(0.4f);
            nav.addView(buttonRow(prev, next), ui.matchWrap());
        }
        nav.addView(buttonRow(doctorButton("PLUGIN", this::openPluginManager), doctorButton("MOONLOADER", this::openLuaManager),
                doctorButton("PROFIL", this::openProfiles)), ui.matchWrap());
        addCard(subPage, nav);
    }

    // Repair choices come from the local scanner only. Never run model output or approve a file.
    private void confirmDoctorFix(ModDoctor.Case c) {
        final File dir = pluginReportDir;
        if (dir == null || !dir.equals(currentDir()) || doctorCases == null || !doctorCases.contains(c)) return;
        final int generation = reportGeneration;
        final boolean script = c.disabledRel != null;
        dismissDialog();
        dialog = new AlertDialog.Builder(this)
                .setTitle(script ? "Aktifkan kembali skrip?" : "Aktifkan ImGui eksperimental?")
                .setMessage(c.name + "\n\n" + (script
                        ? "Hanya status nonaktif skrip ini yang akan dihapus. Izin dan pemeriksaan file tetap berlaku."
                        : "Berlaku untuk semua skrip Lua pada PLAY berikutnya. Gunakan hanya dengan mod tepercaya."))
                .setNegativeButton("BATAL", null)
                .setPositiveButton("AKTIFKAN", (d,w) -> {
                    if (generation != reportGeneration || !dir.equals(currentDir())) return;
                    if (!script) {
                        prefs.edit().putBoolean(LauncherSettings.KEY_LUA_IMGUI, true).apply();
                        Toast.makeText(this, "ImGui aktif. Uji kembali saat PLAY berikutnya.", Toast.LENGTH_LONG).show();
                        refreshSubPage();
                        return;
                    }
                    libraryWork.execute(() -> {
                        PluginPolicyFile policy = PluginPolicyFile.read(dir);
                        boolean ok = false;
                        if (policy.present && policy.valid && !policy.safeMode
                                && policy.decide(c.disabledRel, "") == PluginPolicyFile.Decision.DISABLED) {
                            policy.setDisabled(c.disabledRel, false);
                            ok = policy.write(dir);
                        }
                        final boolean saved = ok;
                        handler.post(() -> {
                            if (generation != reportGeneration || !dir.equals(currentDir()) || isFinishing()) return;
                            Toast.makeText(this, saved ? "Status diperbarui. Periksa izin lalu uji saat PLAY berikutnya."
                                    : "Perubahan tidak disimpan. Periksa plugins.conf.", Toast.LENGTH_LONG).show();
                            refreshPluginReport(true);
                        });
                    });
                }).show();
    }

    private static String doctorAdvice(ModDoctor.Case c) {
        StringBuilder b = new StringBuilder();
        if (!c.evidence.isEmpty()) b.append(c.evidence.get(0)).append("\n\n");
        for (int i=0; i<c.fixes.size(); i++) b.append(i+1).append(". ").append(c.fixes.get(i).text).append("\n\n");
        return b.toString().trim();
    }

    private void doctorAi(ModDoctor.Case c) {
        if (asiAiClient != null && asiAiClient.isBusy()) {
            Toast.makeText(this, "AI masih bekerja.", Toast.LENGTH_SHORT).show();
            return;
        }
        String mode = AsiAiCatalog.normalizeMode(prefs.getString(LauncherSettings.KEY_AI_MODE, AsiAiCatalog.MODE_NONE));
        AsiAiCatalog.ModelSpec model = AsiAiCatalog.byMode(mode);
        String reason = null;
        android.app.ActivityManager.MemoryInfo mi = AsiPorterUi.readMemory(this);
        if (model==null || !gameAbi64() || !ensureAsiAiStorage().isModelInstalled(model))
            reason = "AI perlu ARM64 dan model aktif di MODEL AI.";
        else if (mi.lowMemory || mi.availMem < model.minAvailRamBytes)
            reason = "RAM tersedia terlalu sedikit untuk AI.";
        dismissDialog();
        if (asiAiClient == null) asiAiClient = AsiAiClient.shared(this);
        final AsiAiClient job = asiAiClient;
        final int generation = reportGeneration;
        final Runnable page = subPageRefresh;
        final ModAnalysisConsole console = new ModAnalysisConsole(this, ui, c, doctorAdvice(c),
                reason == null ? model : null, () -> {
                    if (job != asiAiClient) return;
                    job.cancel();
                    job.releaseBeforePlay(null);
                });
        dialog = console.dialog;
        if (reason != null) {
            console.fallback(reason);
            return;
        }
        job.analyze(model, mi.availMem, ModDoctor.SYSTEM, c.prompt(), c.grammar(), new AsiAiClient.Callback() {
            private boolean visible() {
                if (!console.active() || isFinishing()) return false;
                if (generation==reportGeneration && page==subPageRefresh && pluginReportDir!=null
                        && pluginReportDir.equals(currentDir())) return true;
                console.dialog.dismiss();
                return false;
            }
            @Override public void onProgress(int stage) {
                if (visible()) console.stage(stage);
            }
            @Override public void onResult(String raw, long load, long infer, int tokens, long rss) {
                if (!visible()) return;
                String result = c.recommendation(raw);
                if (result.isEmpty()) console.fallback("Hasil AI tidak valid.");
                else console.success(result,load,infer,tokens);
            }
            @Override public void onError(String message) {
                if (visible()) console.fallback(message);
            }
        });
    }

    private void openPluginManager() {
        pluginReport = null;
        openSubPage("PLUGIN MANAGER", this::fillPluginManager);
        refreshPluginReport();
    }

    // v1.1.0 (55) P05b: the CLEO dependency scanner, read from the APK's registry once, used off the UI thread
    private volatile CleoDependencyScanner cleoScanner;
    // v1.1.0 (55) P10: the Lua scanner (assets/moon_api.tsv, made from moon_api.def) and its reports by script
    private volatile LuaScanner luaScanner;
    private java.util.Map<String, LuaScanner.Report> luaReports = new java.util.HashMap<String, LuaScanner.Report>();
    private java.util.Map<String, AsiInspector.Report> asiReports = new java.util.HashMap<String, AsiInspector.Report>();

    private void refreshPluginReport() {
        refreshPluginReport(false);
    }

    private void refreshPluginReport(boolean doctor) {
        final int generation = ++reportGeneration;
        final File dir = currentDir();
        final boolean abi64 = gameAbi64();
        final String session = lastSessionFor(dir);
        GameInstallationRegistry.Installation active = library != null ? library.active() : null;
        final String installationId = active != null ? active.id : "";
        final String profile = active != null && active.profile != null ? active.profile : "";
        libraryWork.execute(() -> {
            if (cleoScanner == null) {
                try {
                    cleoScanner = CleoDependencyScanner.fromStreams(
                            getAssets().open(CleoDependencyScanner.TABLE_ASSET),
                            getAssets().open(CleoDependencyScanner.REGISTRY_ASSET));  // once: the build's registry
                } catch (java.io.IOException | RuntimeException e) {
                    cleoScanner = null;
                }
            }
            if (doctor) doctorScanStep(generation, "Memeriksa izin, skrip dan opcode CLEO");
            CompatibilityReport r = CompatibilityReport.build(PluginScanner.scan(dir, abi64, true),
                    PluginPolicyFile.read(dir), RuntimeStatus.read(dir, session), cleoScanner, installationId,
                    profile);
            if (doctor) doctorScanStep(generation, "Memeriksa modul Lua dan plugin ASI");
            if (luaScanner == null) {
                try {
                    luaScanner = LuaScanner.fromStream(getAssets().open(LuaScanner.API_ASSET));
                } catch (java.io.IOException | RuntimeException e) {
                    luaScanner = null;
                }
            }
            final java.util.Map<String, LuaScanner.Report> lua = new java.util.HashMap<String, LuaScanner.Report>();
            LuaScanner ls = luaScanner;
            if (ls != null) {
                File shared = GameFolder.child(dir, "moonloader");
                GameFolder.ModSettings settings = GameFolder.ModSettings.read(
                        GameFolder.child(GameFolder.child(dir, "modloader"), "modloader.ini"));
                for (CompatibilityReport.Row row : r.rows) {
                    if (row.item.kind != PluginScanner.Kind.LUA) continue;
                    File base = row.item.file.getParentFile();
                    boolean pack = row.item.rel.startsWith("modloader/");
                    String prefix = pack && row.item.rel.split("/").length == 4 ? base.getName() + "/" : "";
                    lua.put(row.item.rel, ls.scan(row.item.file, base, shared, pack ? settings : null, prefix));
                }
            }
            // v1.1.0 (55) P11: the plugin files' headers (read, never loaded)
            final java.util.Map<String, AsiInspector.Report> asi = new java.util.HashMap<String, AsiInspector.Report>();
            for (CompatibilityReport.Row row : r.rows)
                if (row.item.kind == PluginScanner.Kind.ASI || row.item.kind == PluginScanner.Kind.WINDOWS)
                    asi.put(row.item.rel, AsiInspector.inspect(row.item.file, abi64));
            final List<ModDoctor.Case> cases;
            try {
                if (doctor) doctorScanStep(generation, "Mencocokkan port.log, misi DYOM dan konflik pack");
                cases = doctor ? ModDoctorScan.build(dir, r, lua, asi,
                        readLogTail(new File(dir, "port.log"), 1024 * 1024)) : null;
            } catch (RuntimeException ex) {
                handler.post(() -> {
                    if (isFinishing() || generation != reportGeneration || !dir.equals(currentDir())) return;
                    doctorError = "Gagal memeriksa instalasi aktif. Periksa izin file. (" + ex.getClass().getSimpleName() + ")";
                    refreshSubPage();
                });
                return;
            }
            handler.post(() -> {
                if (isFinishing() || generation != reportGeneration || !dir.equals(currentDir())) return;
                doctorCases = cases;
                pluginReport = r;
                pluginReportDir = dir;
                luaReports = lua;
                asiReports = asi;
                refreshSubPage();
            });
        });
    }

    private void fillPluginManager() {
        CompatibilityReport r = pluginReport;
        if (r == null) {
            LinearLayout wait = ui.card();
            ui.cardTitle(wait, "MEMINDAI\u2026", "Membaca plugin, CLEO dan Lua di " + currentDir().getAbsolutePath()
                    + ". Tidak ada yang dijalankan.");
            addCard(subPage, wait);
            return;
        }
        LinearLayout report = ui.card();
        ui.cardTitle(report, "COMPATIBILITY REPORT", r.policyLine() + "\n" + r.statusLine());
        report.addView(ui.text("ASI " + r.count(PluginScanner.Kind.ASI) + " \u00b7 CLEO "
                + r.count(PluginScanner.Kind.CLEO) + " \u00b7 Lua " + r.count(PluginScanner.Kind.LUA)
                + " \u00b7 Windows PE " + r.count(PluginScanner.Compat.WINDOWS_PE) + " \u00b7 teks tanpa skrip "
                + r.count(PluginScanner.Kind.TEXT_ORPHAN) + " \u00b7 nama ganda " + r.duplicates()
                + " \u00b7 menunggu izin " + (r.count(PluginPolicyFile.Decision.PENDING)
                + r.count(PluginPolicyFile.Decision.CHANGED)), 12f, LauncherUi.TEXT_DIM, false));
        // v1.1.0 (56) P04: the opt-in input trace, for a report of a mod's keys that do nothing
        Switch trace = ui.toggle(prefs.getBoolean(LauncherSettings.KEY_INPUT_TRACE, false));
        trace.setOnCheckedChangeListener((b, on) -> prefs.edit().putBoolean(LauncherSettings.KEY_INPUT_TRACE, on)
                .apply());
        report.addView(ui.switchRow("Diagnostik input (port.log)", "Mencatat tombol virtual (sumber, lama ditekan), "
                + "jawaban 0AB0 skrip CLEO, jam diatur dan cuaca berubah. Tombol huruf/angka tidak disebut (tanpa "
                + "teks ketikan), keyboard fisik tidak dicatat, maks. 20 baris/detik. Matikan setelah selesai. "
                + "Berlaku saat game dibuka lagi.", trace));
        // v1.1.0 (56) P05: the [aerial] trace, for "buildings vanish in a helicopter"
        Switch aerial = ui.toggle(prefs.getBoolean(LauncherSettings.KEY_AERIAL_TRACE, false));
        aerial.setOnCheckedChangeListener((b, on) -> prefs.edit().putBoolean(LauncherSettings.KEY_AERIAL_TRACE, on)
                .apply());
        report.addView(ui.switchRow("Diagnostik streaming udara (port.log)", "Saat terbang (heli/pesawat di atas "
                + "kota): kapan masuk/keluar mode udara, model yang diminta/ditolak dan memori streaming, ringkasan "
                + "tiap 2 detik, maks. 600 baris. Matikan setelah selesai. Berlaku saat game dibuka lagi.", aerial));
        TextView copy = ui.button("SALIN LAPORAN KOMPATIBILITAS", LauncherUi.BUTTON_PRIMARY);
        copy.setOnClickListener(v -> {
            ClipboardManager clip = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
            GameInstallationRegistry.Installation a = library != null ? library.active() : null;
            if (clip != null)
                clip.setPrimaryClip(ClipData.newPlainText("Laporan Kompatibilitas GTA IND",
                        r.text(a != null ? a.name : "-", pluginReportDir, installedVersion())));
            Toast.makeText(this, "Laporan kompatibilitas disalin", Toast.LENGTH_SHORT).show();
        });
        TextView rescan = ui.button("PINDAI ULANG", LauncherUi.BUTTON_SECONDARY);
        rescan.setOnClickListener(v -> {
            pluginReport = null;
            refreshSubPage();
            refreshPluginReport();
        });
        report.addView(buttonRow(copy, rescan), ui.matchWrap());
        addCard(subPage, report);

        LinearLayout builtin = ui.card();
        ui.cardTitle(builtin, "BUILT-IN SYSTEMS", "Bagian dari game ini (bukan file plugin). Jumlah = file yang "
                + "ditemukan, bukan yang berjalan.");
        builtin.addView(ui.text("CLEO Runtime: " + r.count(PluginScanner.Kind.CLEO) + " skrip ditemukan\n"
                + "MoonLoader (subset Lua): " + r.count(PluginScanner.Kind.LUA) + " skrip ditemukan\n"
                + "ASI loader (ELF native): " + r.count(PluginScanner.Kind.ASI) + " file ditemukan\n"
                + "ModLoader: atur pack di kartu MODLOADER PACKS\n"
                + r.extensionLines(), 12f, LauncherUi.TEXT_DIM, false));
        addCard(subPage, builtin);

        LinearLayout plugins = ui.card();
        ui.cardTitle(plugins, "INSTALLED PLUGINS", "File .so/.asi (ELF native) dan plugin Windows (.asi/.cleo/.dll "
                + "PE: hanya ditampilkan, tidak pernah dijalankan atau dihapus).");
        LinearLayout scripts = ui.card();
        ui.cardTitle(scripts, "SCRIPT SYSTEMS", "Skrip CLEO (modloader pack aktif, CLEO/) dan Lua (moonloader/ dan pack aktif).");
        int nPlugins = 0, nScripts = 0;
        for (CompatibilityReport.Row row : r.rows) {
            boolean plugin = row.item.kind == PluginScanner.Kind.ASI || row.item.kind == PluginScanner.Kind.WINDOWS;
            (plugin ? plugins : scripts).addView(pluginRow(r, row), ui.matchWrap());
            if (plugin)
                nPlugins++;
            else
                nScripts++;
        }
        if (nPlugins == 0)
            plugins.addView(ui.text("Tidak ada.", 12f, LauncherUi.TEXT_FAINT, false));
        if (nScripts == 0)
            scripts.addView(ui.text("Tidak ada.", 12f, LauncherUi.TEXT_FAINT, false));
        addCard(subPage, plugins);
        addCard(subPage, scripts);
    }

    // ---- v1.1.0 (55) P10: MOONLOADER (LUA) ---------------------------------------------------------------------------

    private void openLuaManager() {
        pluginReport = null;
        openSubPage("MOONLOADER (LUA)", this::fillLuaManager);
        refreshPluginReport();
    }

    private void fillLuaManager() {
        LinearLayout about = ui.card();
        ui.cardTitle(about, "MOONLOADER (LUA)", "Skrip .lua di moonloader/ atau pack Mod Loader aktif dijalankan oleh runtime Lua 5.1 bawaan game "
                + "(bukan LuaJIT, tanpa FFI, tanpa SA-MP). Status di bawah adalah analisis statis: paling tinggi "
                + "Potentially Compatible, bukan bukti skrip berjalan. LOADED / ERROR berasal dari sesi terakhir.");
        Switch imgui = ui.toggle(prefs.getBoolean(LauncherSettings.KEY_LUA_IMGUI, false));
        imgui.setOnCheckedChangeListener((b, on) -> prefs.edit().putBoolean(LauncherSettings.KEY_LUA_IMGUI, on).apply());
        about.addView(ui.switchRow("Lua ImGui (EKSPERIMENTAL)", "Subset kecil ImGui (window, text, button, checkbox, "
                + "slider, tab, warna) dan mimgui dasar (OnFrame dan scalar). Tanpa FFI. Aktif saat game dibuka lagi.",
                imgui));
        TextView rescan = ui.button("PINDAI ULANG", LauncherUi.BUTTON_SECONDARY);
        rescan.setOnClickListener(v -> {
            pluginReport = null;
            refreshSubPage();
            refreshPluginReport();
        });
        TextView copy = ui.button("SALIN LAPORAN LUA", LauncherUi.BUTTON_PRIMARY);
        copy.setOnClickListener(v -> {
            ClipboardManager clip = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
            if (clip != null && pluginReport != null)
                clip.setPrimaryClip(ClipData.newPlainText("Laporan Lua GTA IND", luaReportText(pluginReport)));
            Toast.makeText(this, "Laporan Lua disalin", Toast.LENGTH_SHORT).show();
        });
        about.addView(buttonRow(copy, rescan), ui.matchWrap());
        addCard(subPage, about);

        CompatibilityReport r = pluginReport;
        LinearLayout list = ui.card();
        if (r == null) {
            ui.cardTitle(list, "MEMINDAI…", "Membaca moonloader/ dan pack aktif di " + currentDir().getAbsolutePath()
                    + ". Tidak ada yang dijalankan.");
            addCard(subPage, list);
            return;
        }
        ui.cardTitle(list, "SKRIP", r.count(PluginScanner.Kind.LUA) + " skrip Lua di moonloader/ dan pack aktif. NONAKTIFKAN menyimpan "
                + "pilihan di plugins.conf (file tidak diganti nama atau dihapus).");
        int n = 0;
        for (CompatibilityReport.Row row : r.rows) {
            if (row.item.kind != PluginScanner.Kind.LUA)
                continue;
            n++;
            list.addView(pluginRow(r, row), ui.matchWrap());
            LuaScanner.Report lr = luaReports.get(row.item.rel);
            if (lr != null) {
                boolean good = lr.verdict == LuaScanner.Verdict.POTENTIALLY_COMPATIBLE;
                list.addView(ui.text(lr.summary(), 11f, good ? LauncherUi.TEXT_FAINT : LauncherUi.AMBER, false));
                TextView detail = ui.button("DETAIL", LauncherUi.BUTTON_SECONDARY);
                detail.setOnClickListener(v -> showResult(row.item.shown, lr.details()));
                list.addView(buttonRow(detail), ui.matchWrap());
            }
        }
        if (n == 0)
            list.addView(ui.text("Tidak ada skrip .lua di moonloader/ atau pack aktif.", 12f, LauncherUi.TEXT_FAINT, false));
        addCard(subPage, list);
    }

    // ---- v1.1.0 (55) P11: ASI (EKSPERIMENTAL) ---------------------------------------------------------------------------

    private void openAsiManager() {
        pluginReport = null;
        openSubPage("ASI (EKSPERIMENTAL)", this::fillAsiManager);
        refreshPluginReport();
    }

    private void openPcRunner() {
        Intent pc=getPackageManager().getLaunchIntentForPackage("com.winlator");
        if (pc!=null) {
            try {startActivity(pc); return;} catch (RuntimeException ignored) {}
        }
        showResult("WINLATOR", "Aplikasi Winlator resmi tidak ditemukan. Buka runtime Windows yang kamu pakai "
                + "secara manual. Pilih instalasi GTA PC 32-bit dan jalankan gta_sa.exe di sana.");
    }

    private void stagePcPlugin(final PluginScanner.Item item, String hash, String destination) {
        if (android.os.Build.VERSION.SDK_INT < 26) {
            showResult("GTA PC", "Penyalinan perlu Android 8 atau lebih baru.");
            return;
        }
        final File source=currentDir();
        final String key=LauncherSettings.KEY_PC_ROOT + activeInstallationId();
        libraryWork.execute(() -> {
            try {
                PcAsiTransfer plan=new PcAsiTransfer(source,new File(destination),item.file,hash);
                handler.post(() -> {
                    if (isFinishing() || !source.equals(currentDir())) return;
                    if (!plan.ready()) {
                        showResult("GTA PC", "File yang sama sudah ada di folder PC. Status runtime belum diperiksa.");
                        return;
                    }
                    String candidate=plan.loader.isEmpty() ? "Tidak ada kandidat ASI Loader."
                            : "Ditemukan "+plan.loader+". Fungsi ASI Loader belum diverifikasi.";
                    new AlertDialog.Builder(this).setTitle("Salin ke GTA PC?")
                            .setMessage(plan.preview()+"\n\n"+candidate+" Pastikan ASI Loader x86 sudah terpasang. "
                                    + "Hanya salin plugin yang kamu percaya. Plugin dapat menjalankan kode saat GTA PC dibuka. "
                                    + "Tutup game PC dulu. File yang sudah ada tidak ditimpa.")
                            .setNegativeButton("BATAL",null)
                            .setPositiveButton("SALIN",(dialog,which) -> libraryWork.execute(() -> {
                                try {
                                    plan.copy();
                                    prefs.edit().putString(key,destination).apply();
                                    handler.post(() -> {
                                        if (!isFinishing()) showResult("TERSALIN",plan.preview()
                                                + "\n\nBuka Winlator, lalu jalankan gta_sa.exe dari folder ini. "
                                                + "Cek dependensi, data tambahan dan log mod di sana. PLAY Android tetap native.");
                                    });
                                } catch (Exception failure) {
                                    handler.post(() -> {if (!isFinishing()) showResult("CEK FILE TUJUAN",
                                            "Penyalinan terhenti. "+failure.getMessage());});
                                }
                            })).show();
                });
            } catch (Exception error) {
                handler.post(() -> {if (!isFinishing()) showResult("GTA PC",error.getMessage());});
            }
        });
    }

    private void fillAsiManager() {
        LinearLayout about = ui.card();
        ui.cardTitle(about, "ASI (EKSPERIMENTAL)", "Plugin native .so/.asi (ELF " + (gameAbi64() ? "arm64" : "armv7")
                + ") perlu izin sebelum dimuat. Untuk plugin Windows, pilih adapter yang tersedia di bawah "
                + "atau salin ke instalasi GTA PC terpisah. Status pemindaian belum membuktikan plugin berjalan.");
        String hudKey = LauncherSettings.KEY_VHUD + activeInstallationId();
        String aimKey = LauncherSettings.KEY_SHOULDER + activeInstallationId();
        String profileKey = LauncherSettings.KEY_PE_PROFILE + activeInstallationId();
        Switch hud = ui.toggle(prefs.getBoolean(hudKey, false));
        hud.setOnCheckedChangeListener((b, on) -> prefs.edit().putBoolean(hudKey, on).apply());
        about.addView(ui.switchRow("HUD V · bar minimap", "Perlu V_HUD_.asi yang dikenali. Menampilkan darah, armor "
                + "dan napas dengan warna dari GTAVHudmode. Fitur lain dari DLL tidak dijalankan.", hud));
        Switch aim = ui.toggle(prefs.getBoolean(aimKey, false));
        aim.setOnCheckedChangeListener((b, on) -> prefs.edit().putBoolean(aimKey, on).apply());
        about.addView(ui.switchRow("Kamera bahu · Z / X", "Saat membidik sambil berjalan kaki. Mendukung sebagian "
                + "pengaturan aimingSets.dat di samping imCamAim.SA.asi. Berlaku saat game dibuka lagi.", aim));
        if (!prefs.getString(profileKey, "").isEmpty()) {
            TextView clearProfile = ui.button("LEPAS PROFIL X86 / X64", LauncherUi.BUTTON_SECONDARY);
            clearProfile.setOnClickListener(v -> {
                prefs.edit().remove(profileKey).apply();
                refreshSubPage();
            });
            about.addView(clearProfile, ui.matchWrap());
        }
        Switch bullet = ui.toggle(prefs.getBoolean(LauncherSettings.KEY_BULLET_TIME, false));
        bullet.setOnCheckedChangeListener((b, on) -> prefs.edit().putBoolean(LauncherSettings.KEY_BULLET_TIME, on).apply());
        about.addView(ui.switchRow("Bullet Time · plugin native", "Tahan F8 untuk memperlambat permainan ke 35%. "
                + "Lepas untuk kembali normal. Berlaku saat game dibuka lagi. Nonaktif di Safe Mode.", bullet));
        Switch poc = ui.toggle(prefs.getBoolean(LauncherSettings.KEY_ASI_POC, false));
        poc.setOnCheckedChangeListener((b, on) -> prefs.edit().putBoolean(LauncherSettings.KEY_ASI_POC, on).apply());
        about.addView(ui.switchRow("Plugin PoC GTA IND (EKSPERIMENTAL)", "Contoh plugin bawaan APK: teks HUD + FPS "
                + "(pengaturan di plugins/gtaind_poc.ini). Tidak dimuat di Safe Mode. Berlaku saat game dibuka lagi.",
                poc));
        TextView rescan = ui.button("PINDAI ULANG", LauncherUi.BUTTON_SECONDARY);
        rescan.setOnClickListener(v -> {
            pluginReport = null;
            refreshSubPage();
            refreshPluginReport();
        });
        TextView copy = ui.button("SALIN LAPORAN ASI", LauncherUi.BUTTON_PRIMARY);
        copy.setOnClickListener(v -> {
            ClipboardManager clip = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
            if (clip != null && pluginReport != null)
                clip.setPrimaryClip(ClipData.newPlainText("Laporan ASI GTA IND", asiReportText(pluginReport)));
            Toast.makeText(this, "Laporan ASI disalin", Toast.LENGTH_SHORT).show();
        });
        about.addView(buttonRow(copy, rescan), ui.matchWrap());
        addCard(subPage, about);

        LinearLayout pc = ui.card();
        ui.cardTitle(pc, "GTA PC · WINLATOR", "Opsional, di luar game Android. Isi jalur folder terpisah berisi "
                + "gta_sa.exe 32-bit dan ASI Loader. Gunakan SALIN KE PC pada plugin x86. File konfigurasi "
                + "senama ikut disalin. Data lain dan dependensi perlu dipasang sesuai petunjuk mod.");
        EditText pcPath = field(prefs.getString(LauncherSettings.KEY_PC_ROOT + activeInstallationId(),""),
                "/storage/emulated/0/Download/GTA-PC", android.text.InputType.TYPE_CLASS_TEXT
                        | android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        pc.addView(pcPath,ui.matchWrap());
        TextView openPc = ui.button("BUKA WINLATOR",LauncherUi.BUTTON_SECONDARY);
        openPc.setOnClickListener(v -> openPcRunner());
        pc.addView(buttonRow(openPc),ui.matchWrap());
        addCard(subPage,pc);
        CompatibilityReport r = pluginReport;
        LinearLayout list = ui.card();
        if (r == null) {
            ui.cardTitle(list, "MEMINDAI…", "Membaca header plugin di " + currentDir().getAbsolutePath()
                    + ". Tidak ada yang dijalankan.");
            addCard(subPage, list);
            return;
        }
        ui.cardTitle(list, "PLUGIN", "NONAKTIFKAN menyimpan pilihan di plugins.conf (file tidak diganti nama atau "
                + "dihapus).");
        int n = 0;
        for (CompatibilityReport.Row row : r.rows) {
            if (row.item.kind != PluginScanner.Kind.ASI && row.item.kind != PluginScanner.Kind.WINDOWS)
                continue;
            n++;
            AsiInspector.Report ar = asiReports.get(row.item.rel);
            boolean windows = ar!=null && ar.verdict==AsiInspector.Verdict.WINDOWS_PE;
            if (windows) {
                list.addView(ui.text(row.item.shown,12.5f,LauncherUi.TEXT,true));
            } else {
                list.addView(pluginRow(r, row), ui.matchWrap());
            }
            if (ar != null) {
                boolean good = ar.verdict == AsiInspector.Verdict.NATIVE_API
                        || ar.verdict == AsiInspector.Verdict.NATIVE_ASI;
                list.addView(ui.text(windows ? "Plugin Windows · "+ar.format : ar.summary(), 11f, good && ar.missing.isEmpty() ? LauncherUi.TEXT_FAINT
                        : LauncherUi.AMBER, false));
                // v1.1.0 (56) P09: the Plugin Manager's status and columns (AsiAdapterRegistry, asi_adapters.h)
                AsiAdapterRegistry.Adapter adapter = AsiAdapterRegistry.find(ar.sha256);
                boolean safe = r.policy.safeMode;
                if (ar.verdict == AsiInspector.Verdict.WINDOWS_PE && !ar.sha256.isEmpty()
                        && (ar.exports.contains("GtaIndProfile") || ar.exports.contains("@GtaIndProfile@4"))) {
                    String selection = row.item.rel + "\n" + ar.sha256;
                    Switch use = ui.toggle(selection.equals(prefs.getString(profileKey, "")));
                    use.setOnCheckedChangeListener((b, on) -> {
                        prefs.edit().putString(profileKey, on ? selection : "").apply();
                        refreshSubPage();
                    });
                    list.addView(ui.switchRow("Profil visual x86 / x64", "Saat dibuka lagi, baca GtaIndProfile "
                            + "untuk menggantikan kedua pilihan visual jika valid. Hanya satu profil per instalasi.", use));
                }
                boolean enabled = adapter == AsiAdapterRegistry.VHUD ? prefs.getBoolean(hudKey, false) : adapter != null
                        ? CacmodsSetting.read(prefs.getAll(), activeInstallationId()).enabled
                        : row.decision == null || row.decision == PluginPolicyFile.Decision.LOAD;
                boolean failed = row.runtime != null && row.runtime.startsWith("failed");
                Boolean loaded = row.runtime == null || row.runtime.isEmpty() ? null
                        : row.runtime.startsWith("loaded") || row.runtime.startsWith("running");
                AsiAdapterRegistry.Status status = AsiAdapterRegistry.decide(ar, enabled, safe, failed);
                if (adapter!=null) {
                    list.addView(ui.text("Adapter Android: " + adapter.id + " · "+status.label
                            + "\nDLL Windows tidak dimuat. Periksa port.log setelah membuka game.",
                            11f,LauncherUi.TEXT_DIM,false));
                } else if (windows && "PE32+ x64".equals(ar.format)) {
                    list.addView(ui.text("Tidak aktif · GTA SA PC 32-bit tidak dapat memuat plugin x64.",
                            11f,LauncherUi.TEXT_DIM,false));
                } else {
                    list.addView(ui.text("Status Android: " + status.label + "\n"
                            + AsiAdapterRegistry.columns(status, ar, enabled, loaded), 11f, LauncherUi.TEXT_DIM, false));
                }
                if (ar.verdict==AsiInspector.Verdict.WINDOWS_PE && ar.format.equals("PE32 i386")
                        && row.item.rel.endsWith(".asi") && !ar.exports.contains("GtaIndProfile")
                        && !ar.exports.contains("@GtaIndProfile@4") && android.os.Build.VERSION.SDK_INT>=26) {
                    TextView transfer=ui.button("SALIN KE PC",LauncherUi.BUTTON_SECONDARY);
                    transfer.setOnClickListener(v -> stagePcPlugin(row.item,ar.sha256,pcPath.getText().toString().trim()));
                    list.addView(buttonRow(transfer),ui.matchWrap());
                }
                TextView detail = ui.button("DETAIL", LauncherUi.BUTTON_SECONDARY);
                detail.setOnClickListener(v -> showResult(row.item.shown, ar.details()
                        + (adapter != null ? "\n\n" + AsiAdapterRegistry.featureText(adapter) : "")));
                if (adapter == AsiAdapterRegistry.CACMODS) {
                    TextView settings = ui.button("PENGATURAN CACMODS", LauncherUi.BUTTON_PRIMARY);
                    settings.setOnClickListener(v -> showCacmodsSettings());
                    list.addView(buttonRow(detail, settings), ui.matchWrap());
                } else if (windows && adapter == null) {
                    AsiProfileSpec prof = findProfileForPlugin(row.item.rel);
                    AsiProfileSpec.Status pStatus = prof == null
                            ? (hasActiveAiModel() ? AsiProfileSpec.Status.AI_AVAILABLE : AsiProfileSpec.Status.DETECTED)
                            : AsiProfileSpec.resolveRuntimeStatus(prof, lastRuntimeStatusFor(currentDir()));
                    StringBuilder pInfo = new StringBuilder();
                    pInfo.append("Status Profil: ").append(pStatus.label)
                            .append(" • DLL Windows: Tidak dimuat");
                    if (prof != null) {
                        pInfo.append("\nJenis: ").append(prof.displayKindLabel())
                                .append(" • Fitur dipetakan: ").append(prof.bindings.size());
                        if (!prof.unsupportedFeatures.isEmpty()) {
                            pInfo.append(" • Belum tersedia: ").append(prof.unsupportedFeatures.size());
                        }
                    }
                    list.addView(ui.text(pInfo.toString(), 11f, LauncherUi.TEXT_DIM, false));
                    TextView reAnalyze = ui.button("ANALISIS ULANG", LauncherUi.BUTTON_SECONDARY);
                    reAnalyze.setOnClickListener(v -> runSingleAsiAnalysis(row.item, false));
                    TextView aiAnalyze = ui.button("ANALISIS DENGAN AI", LauncherUi.BUTTON_SECONDARY);
                    aiAnalyze.setOnClickListener(v -> runSingleAsiAnalysis(row.item, true));
                    list.addView(buttonRow(reAnalyze, aiAnalyze), ui.matchWrap());
                    if (prof != null && !prof.bindings.isEmpty()) {
                        TextView toggleProf = ui.button(prof.approved ? "NONAKTIFKAN" : "TERAPKAN PROFIL",
                                prof.approved ? LauncherUi.BUTTON_DANGER : LauncherUi.BUTTON_PRIMARY);
                        toggleProf.setOnClickListener(v -> toggleAsiProfileApproval(prof));
                        list.addView(buttonRow(toggleProf, detail), ui.matchWrap());
                    } else {
                        list.addView(buttonRow(detail), ui.matchWrap());
                    }
                } else {
                    list.addView(buttonRow(detail), ui.matchWrap());
                }
            }
        }
        if (n == 0)
            list.addView(ui.text("Tidak ada plugin .so/.asi.", 12f, LauncherUi.TEXT_FAINT, false));
        addCard(subPage, list);
    }

    // ---- EOL (65) P11-P14: AI NATIVE ASI PORTER --------------------------------------------------------------------

    private AsiAiStorage ensureAsiAiStorage() {
        if (asiAiStorage == null) {
            asiAiStorage = new AsiAiStorage(getFilesDir());
            asiAiStorage.ensureDirs();
        }
        return asiAiStorage;
    }

    private AsiCompatibilityCache ensureAsiCompatCache() {
        if (asiCompatCache == null) {
            asiCompatCache = new AsiCompatibilityCache(ensureAsiAiStorage());
        }
        return asiCompatCache;
    }

    private boolean hasActiveAiModel() {
        String mode = AsiAiCatalog.normalizeMode(prefs.getString(LauncherSettings.KEY_AI_MODE, AsiAiCatalog.MODE_NONE));
        AsiAiCatalog.ModelSpec spec = AsiAiCatalog.byMode(mode);
        return spec != null && android.os.Process.is64Bit() && ensureAsiAiStorage().isModelInstalled(spec);
    }

    private RuntimeStatus lastRuntimeStatusFor(File dir) {
        return RuntimeStatus.read(dir, lastSessionFor(dir));
    }

    private AsiProfileSpec findProfileForPlugin(String relPath) {
        String norm = PluginPolicyFile.normalize(relPath);
        for (AsiProfileSpec p : ensureAsiCompatCache().loadApprovedProfiles(currentDir(), installationIdNow())) {
            if (norm.equals(PluginPolicyFile.normalize(p.pluginRelPath))) {
                return p;
            }
        }
        return null;
    }

    private void registerAsiDownloadReceiver() {
        if (asiDownloadReceiver != null) {
            return;
        }
        asiDownloadReceiver = new android.content.BroadcastReceiver() {
            @Override
            public void onReceive(Context context, Intent intent) {
                if (intent == null || !AsiModelDownloadService.ACTION_PROGRESS.equals(intent.getAction())) {
                    return;
                }
                String stName = intent.getStringExtra(AsiModelDownloadService.EXTRA_STATE);
                AsiModelDownloader.State st = AsiModelDownloader.State.FAILED;
                try {
                    if (stName != null) st = AsiModelDownloader.State.valueOf(stName);
                } catch (IllegalArgumentException ignored) {
                }
                asiLatestDownload = new AsiModelDownloader.Snapshot(
                        intent.getStringExtra(AsiModelDownloadService.EXTRA_MODEL_ID),
                        st,
                        intent.getLongExtra(AsiModelDownloadService.EXTRA_DOWNLOADED, 0L),
                        intent.getLongExtra(AsiModelDownloadService.EXTRA_TOTAL, 0L),
                        intent.getLongExtra(AsiModelDownloadService.EXTRA_SPEED, 0L),
                        intent.getLongExtra(AsiModelDownloadService.EXTRA_ETA, -1L),
                        intent.getStringExtra(AsiModelDownloadService.EXTRA_MESSAGE));
                if (st == AsiModelDownloader.State.INSTALLED && asiLatestDownload.modelId != null) {
                    AsiAiCatalog.ModelSpec doneSpec = AsiAiCatalog.byId(asiLatestDownload.modelId);
                    if (doneSpec != null) {
                        prefs.edit()
                                .putString(LauncherSettings.KEY_AI_MODE, doneSpec.mode)
                                .putString(LauncherSettings.KEY_AI_ACTIVE_MODEL, doneSpec.modelId)
                                .apply();
                    }
                }
                refreshSubPage();
            }
        };
        android.content.IntentFilter filter = new android.content.IntentFilter(AsiModelDownloadService.ACTION_PROGRESS);
        if (android.os.Build.VERSION.SDK_INT >= 33) {
            registerReceiver(asiDownloadReceiver, filter, Context.RECEIVER_NOT_EXPORTED);
        } else {
            registerReceiver(asiDownloadReceiver, filter);
        }
    }

    private void unregisterAsiDownloadReceiver() {
        if (asiDownloadReceiver != null) {
            try {
                unregisterReceiver(asiDownloadReceiver);
            } catch (IllegalArgumentException ignored) {
            }
            asiDownloadReceiver = null;
        }
    }

    private void openAsiPorter() {
        asiLatestDownload = AsiModelDownloadService.latestSnapshot();
        openSubPage("AI NATIVE ASI PORTER", this::fillAsiPorter);
    }

    private void fillAsiPorter() {
        final AsiAiStorage storage = ensureAsiAiStorage();
        final AsiCompatibilityCache cache = ensureAsiCompatCache();
        final boolean aiBusy = asiAiClient != null && asiAiClient.isBusy();
        AsiPorterUi.fillPage(this, ui, subPage, prefs, currentDir(), installationIdNow(),
                storage, cache, asiLatestDownload, aiBusy, new AsiPorterUi.Actions() {
                    @Override
                    public void onSelectMode(String mode) {
                        AsiAiCatalog.ModelSpec spec = AsiAiCatalog.byMode(mode);
                        prefs.edit()
                                .putString(LauncherSettings.KEY_AI_MODE, AsiAiCatalog.normalizeMode(mode))
                                .putString(LauncherSettings.KEY_AI_ACTIVE_MODEL, spec == null ? "" : spec.modelId)
                                .apply();
                        Toast.makeText(GateActivity.this,
                                spec == null ? "Mode Tanpa AI aktif." : "Model aktif: " + spec.displayName,
                                Toast.LENGTH_SHORT).show();
                        refreshSubPage();
                    }

                    @Override
                    public void onStartDownload(AsiAiCatalog.ModelSpec spec, boolean mobileConfirmed) {
                        if (android.os.Build.VERSION.SDK_INT >= 33
                                && checkSelfPermission(android.Manifest.permission.POST_NOTIFICATIONS)
                                != android.content.pm.PackageManager.PERMISSION_GRANTED) {
                            pendingDownloadSpec = spec;
                            pendingDownloadMobileOk = mobileConfirmed;
                            requestPermissions(new String[]{android.Manifest.permission.POST_NOTIFICATIONS},
                                    REQUEST_POST_NOTIFICATIONS);
                            return;
                        }
                        AsiModelDownloadService.startDownload(GateActivity.this, spec.modelId,
                                prefs.getBoolean(LauncherSettings.KEY_AI_WIFI_ONLY, true), mobileConfirmed);
                        refreshSubPage();
                    }

                    @Override
                    public void onPauseDownload() {
                        AsiModelDownloadService.pauseDownload(GateActivity.this);
                    }

                    @Override
                    public void onCancelDownload() {
                        AsiModelDownloadService.cancelDownload(GateActivity.this);
                    }

                    @Override
                    public void onImportOffline(AsiAiCatalog.ModelSpec spec) {
                        pendingImportModelSpec = spec;
                        Intent pick = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                        pick.addCategory(Intent.CATEGORY_OPENABLE);
                        pick.setType("*/*");
                        try {
                            startActivityForResult(pick, REQUEST_IMPORT_AI_MODEL);
                        } catch (ActivityNotFoundException e) {
                            Toast.makeText(GateActivity.this, "Pemilih file tidak tersedia.", Toast.LENGTH_LONG).show();
                        }
                    }

                    @Override
                    public void onVerifyModel(AsiAiCatalog.ModelSpec spec) {
                        Toast.makeText(GateActivity.this, "Memverifikasi integritas model...", Toast.LENGTH_SHORT).show();
                        libraryWork.execute(() -> {
                            AsiModelDownloader.Snapshot res = new AsiModelDownloader(storage, null)
                                    .verifyInstalled(spec, null);
                            handler.post(() -> {
                                if (!isFinishing()) {
                                    showResult("VERIFIKASI MODEL", spec.displayName + "\n\nStatus: " + res.state.name()
                                            + "\n" + res.message);
                                    refreshSubPage();
                                }
                            });
                        });
                    }

                    @Override
                    public void onDeleteModel(AsiAiCatalog.ModelSpec spec) {
                        new AlertDialog.Builder(GateActivity.this)
                                .setTitle("Hapus " + spec.displayName + "?")
                                .setMessage("File model (" + spec.sizeLabel() + ") akan dihapus dari penyimpanan "
                                        + "aplikasi. File ASI pengguna, data GTA, save game, mod, dan profil "
                                        + "kompatibilitas deterministik TIDAK akan dihapus.")
                                .setNegativeButton("BATAL", null)
                                .setPositiveButton("HAPUS", (d, w) -> libraryWork.execute(() -> {
                                    storage.deleteModel(spec);
                                    String cur = prefs.getString(LauncherSettings.KEY_AI_ACTIVE_MODEL, "");
                                    if (spec.modelId.equals(cur)) {
                                        prefs.edit()
                                                .putString(LauncherSettings.KEY_AI_MODE, AsiAiCatalog.MODE_NONE)
                                                .putString(LauncherSettings.KEY_AI_ACTIVE_MODEL, "")
                                                .apply();
                                    }
                                    handler.post(() -> {
                                        if (!isFinishing()) {
                                            Toast.makeText(GateActivity.this, "Model dihapus.", Toast.LENGTH_SHORT).show();
                                            asiLatestDownload = null;
                                            refreshSubPage();
                                        }
                                    });
                                }))
                                .show();
                    }

                    @Override
                    public void onAnalyzeAllDeterministic() {
                        runAllAsiAnalysis(false);
                    }

                    @Override
                    public void onAnalyzeWithAi() {
                        runAllAsiAnalysis(true);
                    }

                    @Override
                    public void onManageProfiles() {
                        showAsiProfilesDialog();
                    }

                    @Override
                    public void onShowHistory() {
                        List<String> lines = cache.readHistory(installationIdNow());
                        if (lines.isEmpty()) {
                            showResult("RIWAYAT ANALISIS", "Belum ada riwayat analisis untuk instalasi ini.");
                            return;
                        }
                        StringBuilder b = new StringBuilder();
                        for (int i = 0; i < Math.min(25, lines.size()); i++) {
                            String[] p = lines.get(i).split("\t");
                            if (p.length >= 5) {
                                b.append("• ").append(p[1]).append(" [").append(p[2]).append("] ")
                                        .append(p[3]).append(" fitur — ").append(p[4]).append('\n');
                            }
                        }
                        showResult("RIWAYAT ANALISIS", b.toString());
                    }

                    @Override
                    public void onShowDiagnostics() {
                        StringBuilder b = new StringBuilder();
                        b.append("Engine: Native Compatibility Engine v").append(AsiCapabilitiesGen.ENGINE_API_VERSION).append('\n');
                        b.append("DB v").append(AsiCapabilitiesGen.DB_VERSION).append(" (")
                                .append(AsiCapabilitiesGen.ENTRIES.size()).append(" entri)\n");
                        b.append("ABI: ").append(gameAbi64() ? "arm64-v8a" : "armeabi-v7a").append('\n');
                        b.append("AI native: ").append(AsiAiNative.isSupportedAbi() ? "didukung (lazy :asi_ai)" : "tidak tersedia (ARMv7)").append('\n');
                        b.append("Storage model: ").append(AsiAiCatalog.formatBytes(storage.totalModelBytes())).append('\n');
                        b.append("Storage unduhan: ").append(AsiAiCatalog.formatBytes(storage.totalDownloadBytes())).append('\n');
                        b.append("Storage cache: ").append(AsiAiCatalog.formatBytes(storage.totalCacheBytes())).append('\n');
                        b.append("Storage laporan: ").append(AsiAiCatalog.formatBytes(storage.totalReportsBytes())).append('\n');
                        List<String> lastSess = AsiCompatibilityCache.readLastSessionProfiles(currentDir());
                        b.append("Profil aktif sesi terakhir: ").append(lastSess.size());
                        showResult("DIAGNOSTIK AI ASI PORTER", b.toString());
                    }

                    @Override
                    public void onClearCache() {
                        storage.clearCache(installationIdNow());
                        Toast.makeText(GateActivity.this, "Cache analisis dibersihkan.", Toast.LENGTH_SHORT).show();
                        refreshSubPage();
                    }

                    @Override
                    public void onClearReports() {
                        storage.clearReports();
                        Toast.makeText(GateActivity.this, "Riwayat laporan dibersihkan.", Toast.LENGTH_SHORT).show();
                        refreshSubPage();
                    }

                    @Override
                    public void onRefresh() {
                        asiLatestDownload = AsiModelDownloadService.latestSnapshot();
                        refreshSubPage();
                    }
                });
    }

    private void handleOfflineModelImport(Uri uri) {
        final AsiAiCatalog.ModelSpec spec = pendingImportModelSpec;
        pendingImportModelSpec = null;
        if (spec == null) {
            return;
        }
        final AsiAiStorage storage = ensureAsiAiStorage();
        Toast.makeText(this, "Mengimpor & memverifikasi " + spec.displayName + "...", Toast.LENGTH_LONG).show();
        libraryWork.execute(() -> {
            long freeBytes = AsiModelDownloadService.availableBytes(storage.root);
            long knownSize = -1L;
            try (android.database.Cursor c = getContentResolver().query(uri,
                    new String[]{android.provider.OpenableColumns.SIZE}, null, null, null)) {
                if (c != null && c.moveToFirst() && !c.isNull(0)) {
                    knownSize = c.getLong(0);
                }
            } catch (RuntimeException ignored) {
            }
            AsiModelDownloader.Snapshot res;
            try (java.io.InputStream in = getContentResolver().openInputStream(uri)) {
                res = new AsiModelDownloader(storage, null).importOfflineModel(in, knownSize, spec, freeBytes,
                        snap -> asiLatestDownload = snap);
            } catch (java.io.IOException | SecurityException e) {
                res = new AsiModelDownloader.Snapshot(spec.modelId, AsiModelDownloader.State.FAILED,
                        0L, spec.expectedSize, 0L, -1L, "Gagal membuka file impor: " + e.getMessage());
            }
            final AsiModelDownloader.Snapshot finalRes = res;
            handler.post(() -> {
                if (isFinishing()) return;
                asiLatestDownload = finalRes;
                if (finalRes.state == AsiModelDownloader.State.INSTALLED) {
                    prefs.edit()
                            .putString(LauncherSettings.KEY_AI_MODE, spec.mode)
                            .putString(LauncherSettings.KEY_AI_ACTIVE_MODEL, spec.modelId)
                            .apply();
                }
                showResult("IMPORT MODEL OFFLINE", spec.displayName + "\n\nStatus: " + finalRes.state.name()
                        + "\n" + finalRes.message);
                refreshSubPage();
            });
        });
    }

    private void runAllAsiAnalysis(final boolean useAi) {
        final File dir = currentDir();
        final String installId = installationIdNow();
        final boolean abi64 = gameAbi64();
        final String mode = AsiAiCatalog.normalizeMode(prefs.getString(LauncherSettings.KEY_AI_MODE, AsiAiCatalog.MODE_NONE));
        final AsiAiCatalog.ModelSpec model = useAi ? AsiAiCatalog.byMode(mode) : null;
        if (useAi && (model == null || !abi64 || !ensureAsiAiStorage().isModelInstalled(model))) {
            showResult("AI TIDAK TERSEDIA",
                    "Pilih dan pasang AI Lite atau AI Pro terlebih dahulu, atau gunakan ANALISIS ASI tanpa AI.");
            return;
        }
        final AsiCompatibilityCache cache = ensureAsiCompatCache();
        Toast.makeText(this, useAi ? "Menjalankan analisis ASI dengan AI lokal..." : "Menganalisis plugin ASI...",
                Toast.LENGTH_SHORT).show();
        libraryWork.execute(() -> {
            List<PluginScanner.Item> items = PluginScanner.scan(dir, abi64, true);
            StringBuilder summary = new StringBuilder();
            int count = 0;
            AsiStaticAnalyzer.AnalysisResult aiCandidate = null;
            for (PluginScanner.Item it : items) {
                if (it.kind != PluginScanner.Kind.ASI) continue;
                count++;
                AsiStaticAnalyzer.AnalysisResult ar = AsiStaticAnalyzer.analyze(dir, it.file, it.rel, abi64);
                String dataId = AsiCompatibilityCache.gameDataIdentity(dir);
                String key = AsiCompatibilityCache.computeCacheKey(installId, dataId, abi64 ? "arm64-v8a" : "armeabi-v7a",
                        ar.inspector.sha256, ar.companionHashes, "", "", "det-v1");
                AsiProfileSpec spec = cache.getCached(installId, key);
                if (spec == null) {
                    spec = AsiCompatibilityEngine.analyzeDeterministic(installId, ar, System.currentTimeMillis());
                    cache.putCached(installId, key, spec);
                }
                if (useAi && aiCandidate == null && !"adapter".equals(spec.origin)
                        && !"NATIVE_ELF".equals(spec.category) && !ar.evidence.isEmpty()) {
                    aiCandidate = ar;
                }
                summary.append("• ").append(it.shown).append(" — ").append(spec.displayKindLabel())
                        .append(" (").append(spec.status.label).append(", ")
                        .append(spec.bindings.size()).append(" fitur)\n");
            }
            final int total = count;
            final AsiStaticAnalyzer.AnalysisResult nextAi = aiCandidate;
            final String text = total == 0 ? "Tidak ada file .asi/.so ditemukan di instalasi aktif." : summary.toString();
            handler.post(() -> {
                if (isFinishing()) return;
                if (useAi && nextAi != null) {
                    invokeAiOnAnalysis(dir, installId, nextAi, model);
                } else {
                    showResult("HASIL ANALISIS ASI", text);
                    refreshSubPage();
                }
            });
        });
    }

    private void runSingleAsiAnalysis(final PluginScanner.Item item, final boolean useAi) {
        final File dir = currentDir();
        final String installId = installationIdNow();
        final boolean abi64 = gameAbi64();
        final String mode = AsiAiCatalog.normalizeMode(prefs.getString(LauncherSettings.KEY_AI_MODE, AsiAiCatalog.MODE_NONE));
        final AsiAiCatalog.ModelSpec model = useAi ? AsiAiCatalog.byMode(mode) : null;
        if (useAi && (model == null || !abi64 || !ensureAsiAiStorage().isModelInstalled(model))) {
            showResult("AI TIDAK TERSEDIA",
                    "Pasang AI Lite atau AI Pro di menu AI NATIVE ASI PORTER untuk memakai analisis AI.");
            return;
        }
        libraryWork.execute(() -> {
            AsiStaticAnalyzer.AnalysisResult ar = AsiStaticAnalyzer.analyze(dir, item.file, item.rel, abi64);
            if (useAi) {
                handler.post(() -> {
                    if (!isFinishing()) invokeAiOnAnalysis(dir, installId, ar, model);
                });
                return;
            }
            AsiProfileSpec spec = AsiCompatibilityEngine.analyzeDeterministic(installId, ar, System.currentTimeMillis());
            String key = AsiCompatibilityCache.computeCacheKey(installId,
                    AsiCompatibilityCache.gameDataIdentity(dir), abi64 ? "arm64-v8a" : "armeabi-v7a",
                    ar.inspector.sha256, ar.companionHashes, "", "", "det-v1");
            ensureAsiCompatCache().putCached(installId, key, spec);
            handler.post(() -> {
                if (!isFinishing()) showProfileDecisionDialog(dir, installId, spec);
            });
        });
    }

    private void invokeAiOnAnalysis(final File dir, final String installId,
                                    final AsiStaticAnalyzer.AnalysisResult analysis,
                                    final AsiAiCatalog.ModelSpec model) {
        if (asiAiClient == null) {
            asiAiClient = AsiAiClient.shared(this);
        }
        android.app.ActivityManager.MemoryInfo mi = AsiPorterUi.readMemory(this);
        String userPrompt = AsiCompatibilityEngine.buildAiUserPrompt(analysis);
        Toast.makeText(this, "Menjalankan AI lokal (" + model.displayName + ")...", Toast.LENGTH_SHORT).show();
        asiAiClient.analyze(model, mi.availMem, AsiCompatibilityEngine.SYSTEM_PROMPT, userPrompt, "",
                new AsiAiClient.Callback() {
                    @Override
                    public void onResult(String rawModelOutput, long loadMs, long inferMs,
                                         int generatedTokens, long peakRssKb) {
                        libraryWork.execute(() -> {
                            AsiProfileSpec spec = AsiCompatibilityEngine.analyzeWithAi(
                                    installId, analysis, model,
                                    (sys, usr, grm) -> rawModelOutput,
                                    System.currentTimeMillis());
                            String key = AsiCompatibilityCache.computeCacheKey(installId,
                                    AsiCompatibilityCache.gameDataIdentity(dir), "arm64-v8a",
                                    analysis.inspector.sha256, analysis.companionHashes,
                                    model.modelId, model.pinnedRevision, "ai-v1");
                            ensureAsiCompatCache().putCached(installId, key, spec);
                            handler.post(() -> {
                                if (!isFinishing()) {
                                    spec.warnings.add("Metrik AI: load " + loadMs + " ms, infer " + inferMs
                                            + " ms, " + generatedTokens + " token, puncak RSS "
                                            + AsiAiCatalog.formatBytes(peakRssKb * 1024L));
                                    showProfileDecisionDialog(dir, installId, spec);
                                    refreshSubPage();
                                }
                            });
                        });
                    }

                    @Override
                    public void onError(String message) {
                        if (!isFinishing()) {
                            showResult("FALLBACK ANALISIS DASAR", message
                                    + "\n\nGunakan ANALISIS ULANG untuk hasil deterministik tanpa AI.");
                            refreshSubPage();
                        }
                    }
                });
        refreshSubPage();
    }

    private void showProfileDecisionDialog(File dir, String installId, AsiProfileSpec spec) {
        StringBuilder b = new StringBuilder();
        b.append("Plugin: ").append(spec.pluginRelPath).append('\n');
        b.append("Jenis: ").append(spec.displayKindLabel()).append('\n');
        b.append("Status: ").append(spec.status.label).append('\n');
        b.append("DLL Windows: Tidak dimuat\n");
        b.append(spec.statusReason).append("\n\n");
        if (!spec.bindings.isEmpty()) {
            b.append("Fitur yang dapat dipetakan:\n");
            for (AsiProfileSpec.FeatureBinding fb : spec.bindings) {
                b.append("• ").append(fb.capabilityId).append(" (").append(fb.sourceFile).append(")\n");
            }
            b.append('\n');
        }
        if (!spec.unsupportedFeatures.isEmpty()) {
            b.append("Fitur belum didukung / tidak ditiru:\n");
            for (String u : spec.unsupportedFeatures) {
                b.append("• ").append(u).append('\n');
            }
        }
        if (!spec.warnings.isEmpty()) {
            b.append("\nCatatan:\n");
            for (String w : spec.warnings) {
                b.append("• ").append(w).append('\n');
            }
        }
        AlertDialog.Builder dlg = new AlertDialog.Builder(this)
                .setTitle("Profil Kompatibilitas")
                .setMessage(b.toString())
                .setNegativeButton("TUTUP", null);
        if (!spec.bindings.isEmpty() && !"adapter".equals(spec.origin) && !"NATIVE_ELF".equals(spec.category)) {
            dlg.setPositiveButton("TERAPKAN PROFIL", (d, w) -> {
                spec.approved = true;
                spec.status = AsiProfileSpec.Status.PROFILE_APPROVED;
                ensureAsiCompatCache().upsertApprovedProfile(dir, installId, spec);
                Toast.makeText(this, "Profil disetujui. Berlaku saat PLAY berikutnya.", Toast.LENGTH_LONG).show();
                refreshSubPage();
            });
        }
        dlg.show();
    }

    private void toggleAsiProfileApproval(AsiProfileSpec prof) {
        prof.approved = !prof.approved;
        prof.status = prof.approved ? AsiProfileSpec.Status.PROFILE_APPROVED : AsiProfileSpec.Status.PROFILE_VALID;
        ensureAsiCompatCache().upsertApprovedProfile(currentDir(), installationIdNow(), prof);
        Toast.makeText(this, prof.approved ? "Profil diterapkan untuk PLAY berikutnya." : "Profil dinonaktifkan.",
                Toast.LENGTH_SHORT).show();
        refreshSubPage();
    }

    private void showAsiProfilesDialog() {
        List<AsiProfileSpec> all = ensureAsiCompatCache().loadApprovedProfiles(currentDir(), installationIdNow());
        if (all.isEmpty()) {
            showResult("KELOLA PROFIL", "Belum ada profil kompatibilitas tersimpan untuk instalasi ini.");
            return;
        }
        String[] labels = new String[all.size()];
        RuntimeStatus rt = lastRuntimeStatusFor(currentDir());
        for (int i = 0; i < all.size(); i++) {
            AsiProfileSpec p = all.get(i);
            AsiProfileSpec.Status st = AsiProfileSpec.resolveRuntimeStatus(p, rt);
            labels[i] = p.pluginRelPath + " — " + (p.approved ? "AKTIF" : "NONAKTIF") + " (" + st.label + ")";
        }
        new AlertDialog.Builder(this)
                .setTitle("Profil Kompatibilitas Instalasi Ini")
                .setItems(labels, (d, which) -> showProfileDecisionDialog(currentDir(), installationIdNow(), all.get(which)))
                .setNegativeButton("TUTUP", null)
                .show();
    }

    /**
     * v1.1.0 (56) P10: the cacmods adapter's settings for the active installation (CacmodsSetting). The original
     * cacmods.asi is never run; these are the features this game gives natively (AsiAdapterRegistry.CACMODS).
     */
    private void showCacmodsSettings() {
        final String id = activeInstallationId();
        final CacmodsSetting.Values v = CacmodsSetting.read(prefs.getAll(), id);
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(ui.sdp(14), ui.sdp(8), ui.sdp(14), ui.sdp(8));
        box.addView(ui.text("Adapter native untuk cacmods.asi (file asli tidak dijalankan). Untuk instalasi aktif saja. "
                + "Tidak berjalan di Safe Mode. Berlaku saat game dibuka lagi; di game: CHEAT MENU \u203a tab Cacmods.",
                11.5f, LauncherUi.TEXT_DIM, false));
        Switch on = ui.toggle(v.enabled);
        box.addView(ui.switchRow("Aktifkan adapter cacmods", "OFF bawaan.", on));
        box.addView(ui.caps("CUACA", 10.5f, LauncherUi.TEXT_FAINT));
        LauncherUi.Chips weather = new LauncherUi.Chips(ui);
        weather.add("GAME", "bawaan", -1);
        for (int i = 0; i < CacmodsSetting.WEATHER_NAMES.length; i++)
            weather.add(String.valueOf(i), CacmodsSetting.WEATHER_NAMES[i], i);
        weather.selectValue(v.weather);
        android.widget.HorizontalScrollView weatherScroll = new android.widget.HorizontalScrollView(this);
        weatherScroll.addView(weather.view);
        box.addView(weatherScroll, ui.matchWrap());
        box.addView(ui.caps("JAM", 10.5f, LauncherUi.TEXT_FAINT));
        LauncherUi.Chips hour = new LauncherUi.Chips(ui);
        hour.add("GAME", "bawaan", -1);
        for (int h = 0; h < 24; h++)
            hour.add(String.format(java.util.Locale.ROOT, "%02d:00", h), "", h);
        hour.selectValue(v.hour);
        android.widget.HorizontalScrollView hourScroll = new android.widget.HorizontalScrollView(this);
        hourScroll.addView(hour.view);
        box.addView(hourScroll, ui.matchWrap());
        Switch lock = ui.toggle(v.lock);
        box.addView(ui.switchRow("Kunci jam", "Jam tidak berjalan (dikembalikan tiap detik).", lock));
        Switch thermal = ui.toggle(v.thermal);
        box.addView(ui.switchRow("Thermal Vision (EKSPERIMENTAL)", "Filter infrared game; tampilan di GPU HP belum diuji.",
                thermal));
        Switch damage = ui.toggle(v.damage);
        box.addView(ui.switchRow("Damage Informer", "Damage yang kamu berikan + sisa health target (single player).",
                damage));
        Switch fps = ui.toggle(v.fps);
        box.addView(ui.switchRow("Live FPS", "FPS yang diukur game.", fps));
        box.addView(ui.text("FPS Unlock/Max/Min: menu game Display Setup \u203a Frame Limiter. FPS Boost: GRAPHICS \u203a "
                + "KENTANG. Aspect Ratio: Widescreen. Brightness: menu game. Tidak tersedia: Fake FPS, Y-Axis Fix "
                + "(mouse PC), Auto Bike Spam (SA-MP).", 11f, LauncherUi.TEXT_FAINT, false));
        ScrollView scroll = new ScrollView(this);
        scroll.addView(box);
        new android.app.AlertDialog.Builder(this)
                .setTitle("PENGATURAN CACMODS")
                .setView(scroll)
                .setPositiveButton("SIMPAN", (d, w) -> {
                    v.enabled = on.isChecked();
                    v.weather = weather.value() instanceof Integer ? (Integer) weather.value() : -1;
                    v.hour = hour.value() instanceof Integer ? (Integer) hour.value() : -1;
                    v.minute = 0;
                    v.lock = lock.isChecked() && v.hour >= 0;
                    v.thermal = thermal.isChecked();
                    v.damage = damage.isChecked();
                    v.fps = fps.isChecked();
                    android.content.SharedPreferences.Editor e = prefs.edit();
                    for (java.util.Map.Entry<String, Object> w2 : CacmodsSetting.writes(id, v).entrySet()) {
                        if (w2.getValue() instanceof Boolean) e.putBoolean(w2.getKey(), (Boolean) w2.getValue());
                        else e.putInt(w2.getKey(), (Integer) w2.getValue());
                    }
                    e.apply();
                    Toast.makeText(this, "Tersimpan. Berlaku saat game dibuka lagi.", Toast.LENGTH_SHORT).show();
                    refreshSubPage();
                })
                .setNegativeButton("BATAL", null)
                .show();
    }

    private String asiReportText(CompatibilityReport r) {
        StringBuilder b = new StringBuilder("Laporan ASI GTA IND ").append(installedVersion()).append('\n')
                .append(pluginReportDir != null ? pluginReportDir.getAbsolutePath() : "").append('\n')
                .append("Plugin PoC: ").append(prefs.getBoolean(LauncherSettings.KEY_ASI_POC, false) ? "ON" : "OFF")
                .append('\n');
        for (CompatibilityReport.Row row : r.rows) {
            if (row.item.kind != PluginScanner.Kind.ASI && row.item.kind != PluginScanner.Kind.WINDOWS)
                continue;
            b.append('\n').append(CompatibilityReport.rowLine(row)).append('\n');
            AsiInspector.Report ar = asiReports.get(row.item.rel);
            if (ar != null) {
                b.append(ar.details()).append('\n');
                AsiAdapterRegistry.Adapter adapter=AsiAdapterRegistry.find(ar.sha256);
                if (adapter!=null) b.append(AsiAdapterRegistry.featureText(adapter)).append('\n');
            }
        }
        return b.toString();
    }

    private String luaReportText(CompatibilityReport r) {
        StringBuilder b = new StringBuilder("Laporan MoonLoader (Lua) GTA IND ").append(installedVersion())
                .append('\n').append(pluginReportDir != null ? pluginReportDir.getAbsolutePath() : "").append('\n');
        for (CompatibilityReport.Row row : r.rows) {
            if (row.item.kind != PluginScanner.Kind.LUA)
                continue;
            b.append('\n').append(CompatibilityReport.rowLine(row)).append('\n');
            LuaScanner.Report lr = luaReports.get(row.item.rel);
            if (lr != null)
                b.append(lr.summary()).append('\n').append(lr.details()).append('\n');
        }
        return b.toString();
    }

    private View pluginRow(CompatibilityReport r, CompatibilityReport.Row row) {
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(0, ui.sdp(6), 0, ui.sdp(4));
        TextView name = ui.line(row.item.shown, 12.5f, row.item.runnable() ? LauncherUi.TEXT : LauncherUi.TEXT_DIM,
                true);
        name.setSingleLine(true);
        name.setEllipsize(android.text.TextUtils.TruncateAt.MIDDLE);
        box.addView(name);
        String line = CompatibilityReport.rowLine(row);
        line = line.substring(line.indexOf("  [") + 2);
        boolean warn = !row.item.runnable() || (row.decision != null && row.decision != PluginPolicyFile.Decision.LOAD)
                || !row.item.duplicateOf.isEmpty();
        box.addView(ui.text(line, 11f, warn ? LauncherUi.AMBER : LauncherUi.TEXT_FAINT, false));
        if (row.decision != null && row.decision != PluginPolicyFile.Decision.SAFE_MODE) {
            boolean off = row.decision == PluginPolicyFile.Decision.DISABLED;
            boolean waiting = row.decision == PluginPolicyFile.Decision.PENDING
                    || row.decision == PluginPolicyFile.Decision.CHANGED
                    || row.decision == PluginPolicyFile.Decision.INVALID_POLICY;
            TextView toggle = ui.button(off ? "AKTIFKAN" : "NONAKTIFKAN", LauncherUi.BUTTON_SECONDARY);
            toggle.setOnClickListener(v -> changePolicy(r, p -> p.setDisabled(row.item.rel, !off)));
            if (waiting) {
                TextView allow = ui.button("IZINKAN", LauncherUi.BUTTON_PRIMARY);
                allow.setOnClickListener(v -> changePolicy(r, p -> {
                    p.setDisabled(row.item.rel, false);
                    p.approve(row.item.rel, PluginScanner.sha256(row.item.file));
                }));
                box.addView(buttonRow(allow, toggle), ui.matchWrap());
            } else {
                box.addView(buttonRow(toggle), ui.matchWrap());
            }
        }
        return box;
    }

    /**
     * One change to plugins.conf (off the UI thread). Without a valid file yet, the files there now are approved
     * first, so switching one script off does not stop every other.
     */
    private void changePolicy(CompatibilityReport r, java.util.function.Consumer<PluginPolicyFile> change) {
        final File dir = pluginReportDir;
        if (dir == null)
            return;
        libraryWork.execute(() -> {
            PluginPolicyFile p = PluginPolicyFile.read(dir);
            if (!p.present || !p.valid) {
                List<PluginScanner.Item> items = new ArrayList<PluginScanner.Item>();
                for (CompatibilityReport.Row row : r.rows)
                    items.add(row.item);
                p = PluginScanner.firstPolicy(items);
            }
            change.accept(p);
            boolean ok = p.write(dir);
            handler.post(() -> {
                if (!ok)
                    Toast.makeText(this, "plugins.conf gagal disimpan; tidak ada yang berubah", Toast.LENGTH_LONG)
                            .show();
                refreshPluginReport();
            });
        });
    }

    private final class FolderPicker {
        // v1.1.0 (55) P04: where a chosen folder goes (the Game Library's Add / Locate), else the game folder field
        private java.util.function.Consumer<File> chosen;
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
                        if (chosen != null) {
                            chosen.accept(dir[0]);
                            return;
                        }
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
        } else if (requestCode == REQUEST_POST_NOTIFICATIONS && pendingDownloadSpec != null) {
            AsiAiCatalog.ModelSpec spec = pendingDownloadSpec;
            boolean mobileOk = pendingDownloadMobileOk;
            pendingDownloadSpec = null;
            AsiModelDownloadService.startDownload(this, spec.modelId,
                    prefs.getBoolean(LauncherSettings.KEY_AI_WIFI_ONLY, true), mobileOk);
        }
    }
}
