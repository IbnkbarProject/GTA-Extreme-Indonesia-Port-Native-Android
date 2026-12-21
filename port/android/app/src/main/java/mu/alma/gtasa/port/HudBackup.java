package mu.alma.gtasa.port;

import android.content.Context;
import android.content.SharedPreferences;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;

import java.io.File;
import java.util.Map;

/**
 * v1.0.3: HudBackupStore with the launcher's SharedPreferences: {@code <gameDir>/user/hud_layout.ini} keeps the HUD
 * layouts, the panels' places, the floating shortcuts and Ukuran Peta through an uninstall or a clean update.
 * GateActivity, HudEditorActivity and GameActivity call sync() as they start, and save() / saveSoon() after a change.
 */
final class HudBackup {

    private static final String TAG = "HudBackup";
    private static final Handler MAIN = new Handler(Looper.getMainLooper());
    private static Runnable pending;

    private HudBackup() {
    }

    static File file(Context context) {
        SharedPreferences prefs = prefs(context);
        // v1.1.0 (55) P04: in the game's process, this launch's folder (LaunchConfiguration); in the launcher's, the
        // active installation's (KEY_DIR follows it)
        return HudBackupStore.fileIn(new File(LaunchConfiguration.gameDirOr(
                prefs.getString(LauncherSettings.KEY_DIR, LauncherSettings.DEFAULT_DIR))));
    }

    private static SharedPreferences prefs(Context context) {
        return context.getSharedPreferences(LauncherSettings.PREFS, Context.MODE_PRIVATE);
    }

    /** The prefs as HudBackupStore sees them; radar_scale is an int percent (the launcher's slider). */
    static HudBackupStore.Prefs of(final SharedPreferences prefs) {
        return new HudBackupStore.Prefs() {
            @Override
            public Map<String, ?> all() {
                return prefs.getAll();
            }

            @Override
            public void put(Map<String, String> values) {
                SharedPreferences.Editor edit = prefs.edit();
                for (Map.Entry<String, String> e : values.entrySet()) {
                    if (HudBackupStore.KEY_RADAR_SCALE.equals(e.getKey())) {
                        try {
                            edit.putInt(e.getKey(), RadarScale.clampPercent(Integer.parseInt(e.getValue().trim())));
                        } catch (NumberFormatException ignored) {
                        }
                    } else {
                        edit.putString(e.getKey(), e.getValue());
                    }
                }
                edit.commit();
            }
        };
    }

    /** At a start: restore the backup into empty prefs, or write the first backup. Never throws. */
    static HudBackupStore.Sync sync(Context context) {
        try {
            HudBackupStore.Sync result = HudBackupStore.sync(of(prefs(context)), file(context));
            if (result == HudBackupStore.Sync.RESTORED || result == HudBackupStore.Sync.WROTE_FIRST)
                Log.i(TAG, "hud_layout.ini: " + result);
            return result;
        } catch (RuntimeException e) {
            Log.w(TAG, "hud_layout.ini sync failed", e);
            return HudBackupStore.Sync.NOTHING;
        }
    }

    /** After a change: the backup follows the prefs now. False when the storage cannot be written. */
    static boolean save(Context context) {
        synchronized (HudBackup.class) {
            if (pending != null) {
                MAIN.removeCallbacks(pending);
                pending = null;
            }
        }
        try {
            return HudBackupStore.save(of(prefs(context)), file(context));
        } catch (RuntimeException e) {
            Log.w(TAG, "hud_layout.ini save failed", e);
            return false;
        }
    }

    /** The same a moment later (a drag's prefs are written with apply()): one write for a burst of changes. */
    static void saveSoon(Context context) {
        saveSoon(context, null);
    }

    /** v1.1.0 (55): as saveSoon, and onFailure (on the main thread) when the backup could not be written. */
    static void saveSoon(Context context, final Runnable onFailure) {
        final Context app = context.getApplicationContext();
        synchronized (HudBackup.class) {
            if (pending != null)
                MAIN.removeCallbacks(pending);
            pending = () -> {
                synchronized (HudBackup.class) {
                    pending = null;
                }
                boolean ok;
                try {
                    ok = HudBackupStore.save(of(prefs(app)), file(app));
                } catch (RuntimeException e) {
                    Log.w(TAG, "hud_layout.ini save failed", e);
                    ok = false;
                }
                if (!ok && onFailure != null)
                    onFailure.run();
            };
            MAIN.postDelayed(pending, 500);
        }
    }
}
