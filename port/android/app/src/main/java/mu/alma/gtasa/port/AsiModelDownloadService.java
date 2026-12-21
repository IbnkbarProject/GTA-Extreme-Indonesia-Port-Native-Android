package mu.alma.gtasa.port;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.net.ConnectivityManager;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.NetworkInfo;
import android.os.Build;
import android.os.IBinder;
import android.os.StatFs;

import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * EOL (65) P02: Background model downloader service (non-exported).
 * Runs downloads off the UI thread with progress notification, pause/cancel actions, Wi-Fi-only gating,
 * and safe .part checkpointing if Android stops the process. Never started automatically at app launch.
 */
public final class AsiModelDownloadService extends Service {
    static final String ACTION_START = "mu.alma.gtasa.port.ai.DOWNLOAD_START";
    static final String ACTION_PAUSE = "mu.alma.gtasa.port.ai.DOWNLOAD_PAUSE";
    static final String ACTION_CANCEL = "mu.alma.gtasa.port.ai.DOWNLOAD_CANCEL";
    static final String ACTION_PROGRESS = "mu.alma.gtasa.port.ai.DOWNLOAD_PROGRESS";

    static final String EXTRA_MODEL_ID = "model_id";
    static final String EXTRA_WIFI_ONLY = "wifi_only";
    static final String EXTRA_MOBILE_OK = "mobile_ok";
    static final String EXTRA_STATE = "state";
    static final String EXTRA_DOWNLOADED = "downloaded";
    static final String EXTRA_TOTAL = "total";
    static final String EXTRA_SPEED = "speed";
    static final String EXTRA_ETA = "eta";
    static final String EXTRA_MESSAGE = "message";

    private static final String CHANNEL_ID = "gtaind_ai_download";
    private static final int NOTIFICATION_ID = 6501;

    private static volatile AsiModelDownloader.Snapshot latestSnapshot;

    private final ExecutorService executor = Executors.newSingleThreadExecutor();
    private volatile AsiModelDownloader activeDownloader;
    private volatile String activeModelId = "";
    private volatile boolean running;
    private NotificationManager notificationManager;

    static AsiModelDownloader.Snapshot latestSnapshot() {
        return latestSnapshot;
    }

    static boolean isRunning() {
        return latestSnapshot != null && (latestSnapshot.state == AsiModelDownloader.State.DOWNLOADING
                || latestSnapshot.state == AsiModelDownloader.State.CHECKING
                || latestSnapshot.state == AsiModelDownloader.State.VERIFYING
                || latestSnapshot.state == AsiModelDownloader.State.INSTALLING);
    }

    static void startDownload(Context ctx, String modelId, boolean wifiOnly, boolean mobileConfirmed) {
        Intent i = new Intent(ctx, AsiModelDownloadService.class);
        i.setAction(ACTION_START);
        i.putExtra(EXTRA_MODEL_ID, modelId);
        i.putExtra(EXTRA_WIFI_ONLY, wifiOnly);
        i.putExtra(EXTRA_MOBILE_OK, mobileConfirmed);
        try {
            if (Build.VERSION.SDK_INT >= 26) {
                ctx.startForegroundService(i);
            } else {
                ctx.startService(i);
            }
        } catch (RuntimeException ignored) {
            // Fallback on strict OEM background limits: launcher can retry when foregrounded
            ctx.startService(i);
        }
    }

    static void pauseDownload(Context ctx) {
        Intent i = new Intent(ctx, AsiModelDownloadService.class);
        i.setAction(ACTION_PAUSE);
        try {
            ctx.startService(i);
        } catch (RuntimeException ignored) {
        }
    }

    static void cancelDownload(Context ctx) {
        Intent i = new Intent(ctx, AsiModelDownloadService.class);
        i.setAction(ACTION_CANCEL);
        try {
            ctx.startService(i);
        } catch (RuntimeException ignored) {
        }
    }

    @Override
    public void onCreate() {
        super.onCreate();
        notificationManager = (NotificationManager) getSystemService(Context.NOTIFICATION_SERVICE);
        ensureChannel();
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        if (intent == null || intent.getAction() == null) {
            stopSelf(startId);
            return START_NOT_STICKY;
        }
        String action = intent.getAction();
        if (ACTION_PAUSE.equals(action)) {
            AsiModelDownloader d = activeDownloader;
            if (d != null) {
                d.requestPause();
            }
            return START_NOT_STICKY;
        }
        if (ACTION_CANCEL.equals(action)) {
            AsiModelDownloader d = activeDownloader;
            if (d != null) {
                d.requestCancel();
            } else {
                stopSelf(startId);
            }
            return START_NOT_STICKY;
        }
        if (!ACTION_START.equals(action)) {
            return START_NOT_STICKY;
        }
        final String modelId = intent.getStringExtra(EXTRA_MODEL_ID);
        final AsiAiCatalog.ModelSpec spec = AsiAiCatalog.byId(modelId);
        if (spec == null) {
            stopSelf(startId);
            return START_NOT_STICKY;
        }
        if (running && spec.modelId.equals(activeModelId)) {
            return START_NOT_STICKY;
        }
        final boolean wifiOnly = intent.getBooleanExtra(EXTRA_WIFI_ONLY, true);
        final boolean mobileOk = intent.getBooleanExtra(EXTRA_MOBILE_OK, false);

        Notification initial = buildNotification(spec.displayName, "Menyiapkan unduhan...", 0, true);
        try {
            if (Build.VERSION.SDK_INT >= 29) {
                startForeground(NOTIFICATION_ID, initial, ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC);
            } else {
                startForeground(NOTIFICATION_ID, initial);
            }
        } catch (RuntimeException ignored) {
            // Android 12+ foreground restriction fallback: continue in service and checkpoint .part
        }

        running = true;
        activeModelId = spec.modelId;
        final AsiAiStorage storage = new AsiAiStorage(getFilesDir());
        final AsiModelDownloader downloader = new AsiModelDownloader(storage, new AndroidNetworkProbe(this));
        activeDownloader = downloader;
        executor.execute(() -> {
            final long[] lastNotifyMs = {0L};
            try {
                long freeBytes = availableBytes(storage.root);
                AsiModelDownloader.Snapshot done = downloader.download(
                        spec,
                        android.os.Process.is64Bit(),
                        freeBytes,
                        wifiOnly,
                        mobileOk,
                        snap -> {
                            latestSnapshot = snap;
                            broadcast(snap);
                            long now = System.currentTimeMillis();
                            if (now - lastNotifyMs[0] >= 750L || snap.state != AsiModelDownloader.State.DOWNLOADING) {
                                lastNotifyMs[0] = now;
                                updateNotification(spec, snap);
                            }
                        });
                latestSnapshot = done;
                broadcast(done);
                updateNotification(spec, done);
            } finally {
                running = false;
                activeDownloader = null;
                activeModelId = "";
                try {
                    stopForeground(false);
                } catch (RuntimeException ignored) {
                }
                stopSelf(startId);
            }
        });
        return START_NOT_STICKY;
    }

    @Override
    public void onDestroy() {
        AsiModelDownloader d = activeDownloader;
        if (d != null) {
            d.requestPause();
        }
        executor.shutdownNow();
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    private void broadcast(AsiModelDownloader.Snapshot snap) {
        Intent i = new Intent(ACTION_PROGRESS);
        i.setPackage(getPackageName());
        i.putExtra(EXTRA_MODEL_ID, snap.modelId);
        i.putExtra(EXTRA_STATE, snap.state.name());
        i.putExtra(EXTRA_DOWNLOADED, snap.downloadedBytes);
        i.putExtra(EXTRA_TOTAL, snap.totalBytes);
        i.putExtra(EXTRA_SPEED, snap.speedBytesPerSec);
        i.putExtra(EXTRA_ETA, snap.etaSeconds);
        i.putExtra(EXTRA_MESSAGE, snap.message);
        sendBroadcast(i);
    }

    private void ensureChannel() {
        if (Build.VERSION.SDK_INT >= 26 && notificationManager != null) {
            NotificationChannel ch = new NotificationChannel(CHANNEL_ID, "Unduhan Model AI ASI",
                    NotificationManager.IMPORTANCE_LOW);
            ch.setShowBadge(false);
            notificationManager.createNotificationChannel(ch);
        }
    }

    private void updateNotification(AsiAiCatalog.ModelSpec spec, AsiModelDownloader.Snapshot snap) {
        if (notificationManager == null) {
            return;
        }
        String text = snap.message;
        if (snap.state == AsiModelDownloader.State.DOWNLOADING) {
            text = snap.percent() + "% • " + AsiAiCatalog.formatBytes(snap.downloadedBytes)
                    + " / " + AsiAiCatalog.formatBytes(snap.totalBytes);
            if (snap.speedBytesPerSec > 0L) {
                text += " • " + AsiAiCatalog.formatBytes(snap.speedBytesPerSec) + "/s";
            }
        }
        boolean indet = snap.state == AsiModelDownloader.State.CHECKING
                || snap.state == AsiModelDownloader.State.VERIFYING
                || snap.state == AsiModelDownloader.State.INSTALLING;
        try {
            notificationManager.notify(NOTIFICATION_ID, buildNotification(spec.displayName, text, snap.percent(), indet));
        } catch (SecurityException ignored) {
            // POST_NOTIFICATIONS denied on Android 13+; download keeps progressing & saving checkpoints
        }
    }

    private Notification buildNotification(String title, String text, int percent, boolean indeterminate) {
        Notification.Builder b = Build.VERSION.SDK_INT >= 26
                ? new Notification.Builder(this, CHANNEL_ID)
                : new Notification.Builder(this);
        int piFlags = Build.VERSION.SDK_INT >= 23
                ? PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE
                : PendingIntent.FLAG_UPDATE_CURRENT;
        Intent open = new Intent(this, GateActivity.class);
        open.setFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP | Intent.FLAG_ACTIVITY_CLEAR_TOP);
        PendingIntent contentIntent = PendingIntent.getActivity(this, 0, open, piFlags);

        Intent pause = new Intent(this, AsiModelDownloadService.class).setAction(ACTION_PAUSE);
        PendingIntent pauseIntent = PendingIntent.getService(this, 1, pause, piFlags);
        Intent cancel = new Intent(this, AsiModelDownloadService.class).setAction(ACTION_CANCEL);
        PendingIntent cancelIntent = PendingIntent.getService(this, 2, cancel, piFlags);

        b.setSmallIcon(R.mipmap.ic_launcher)
                .setContentTitle(title)
                .setContentText(text)
                .setContentIntent(contentIntent)
                .setOnlyAlertOnce(true)
                .setOngoing(running);
        if (running) {
            b.setProgress(100, Math.max(0, Math.min(100, percent)), indeterminate);
            b.addAction(new Notification.Action.Builder(0, "Jeda", pauseIntent).build());
            b.addAction(new Notification.Action.Builder(0, "Batal", cancelIntent).build());
        }
        return b.build();
    }

    static long availableBytes(java.io.File dir) {
        try {
            java.io.File target = dir;
            while (target != null && !target.exists()) {
                target = target.getParentFile();
            }
            if (target == null) {
                return 0L;
            }
            StatFs fs = new StatFs(target.getAbsolutePath());
            return fs.getAvailableBytes();
        } catch (RuntimeException e) {
            return 0L;
        }
    }

    static final class AndroidNetworkProbe implements AsiModelDownloader.NetworkProbe {
        private final Context ctx;

        AndroidNetworkProbe(Context ctx) {
            this.ctx = ctx.getApplicationContext();
        }

        @Override
        public boolean isConnected() {
            ConnectivityManager cm = (ConnectivityManager) ctx.getSystemService(Context.CONNECTIVITY_SERVICE);
            if (cm == null) {
                return false;
            }
            if (Build.VERSION.SDK_INT >= 23) {
                Network n = cm.getActiveNetwork();
                if (n == null) {
                    return false;
                }
                NetworkCapabilities cap = cm.getNetworkCapabilities(n);
                return cap != null && cap.hasCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET);
            }
            NetworkInfo info = cm.getActiveNetworkInfo();
            return info != null && info.isConnected();
        }

        @Override
        public boolean isWifiOrUnmetered() {
            ConnectivityManager cm = (ConnectivityManager) ctx.getSystemService(Context.CONNECTIVITY_SERVICE);
            if (cm == null) {
                return false;
            }
            if (Build.VERSION.SDK_INT >= 23) {
                Network n = cm.getActiveNetwork();
                if (n == null) {
                    return false;
                }
                NetworkCapabilities cap = cm.getNetworkCapabilities(n);
                if (cap == null) {
                    return false;
                }
                return cap.hasTransport(NetworkCapabilities.TRANSPORT_WIFI)
                        || cap.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET)
                        || !cm.isActiveNetworkMetered();
            }
            return !cm.isActiveNetworkMetered();
        }
    }
}
