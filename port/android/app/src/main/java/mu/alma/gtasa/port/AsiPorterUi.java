package mu.alma.gtasa.port;

import android.app.ActivityManager;
import android.app.AlertDialog;
import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.View;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.Switch;
import android.widget.TextView;

import java.io.File;
import java.util.List;
import java.util.Locale;

/**
 * EOL (65) P11: Modern dark/gold UI builder for Settings -> Mods & Engine -> AI Native ASI Porter.
 * Built strictly with existing LauncherUi palette & components (no legacy dialogs for the main page).
 * Never blocks PLAY, never triggers downloads automatically, never loads models just to display status.
 */
final class AsiPorterUi {
    interface Actions {
        void onSelectMode(String mode);
        void onStartDownload(AsiAiCatalog.ModelSpec spec, boolean mobileConfirmed);
        void onPauseDownload();
        void onCancelDownload();
        void onImportOffline(AsiAiCatalog.ModelSpec spec);
        void onVerifyModel(AsiAiCatalog.ModelSpec spec);
        void onDeleteModel(AsiAiCatalog.ModelSpec spec);
        void onAnalyzeAllDeterministic();
        void onAnalyzeWithAi();
        void onManageProfiles();
        void onShowHistory();
        void onShowDiagnostics();
        void onClearCache();
        void onClearReports();
        void onRefresh();
    }

    private AsiPorterUi() {
    }

    static ActivityManager.MemoryInfo readMemory(Context ctx) {
        ActivityManager.MemoryInfo mi = new ActivityManager.MemoryInfo();
        ActivityManager am = (ActivityManager) ctx.getSystemService(Context.ACTIVITY_SERVICE);
        if (am != null) {
            am.getMemoryInfo(mi);
        }
        return mi;
    }

    static void fillPage(final Context ctx,
                         final LauncherUi ui,
                         final LinearLayout container,
                         final SharedPreferences prefs,
                         final File gameDir,
                         final String installationId,
                         final AsiAiStorage storage,
                         final AsiCompatibilityCache cache,
                         final AsiModelDownloader.Snapshot liveDownload,
                         final boolean aiBusy,
                         final Actions actions) {
        final boolean abi64 = android.os.Process.is64Bit();
        final ActivityManager.MemoryInfo mi = readMemory(ctx);
        final long freeStorage = AsiModelDownloadService.availableBytes(storage.root);
        final AsiAiCatalog.Recommendation rec = AsiAiCatalog.recommend(abi64, mi.availMem, mi.totalMem, freeStorage);
        final String currentMode = AsiAiCatalog.normalizeMode(
                prefs.getString(LauncherSettings.KEY_AI_MODE, AsiAiCatalog.MODE_NONE));
        final AsiAiCatalog.ModelSpec activeSpec = AsiAiCatalog.byMode(currentMode);
        final AsiModelDownloader statusInspector = new AsiModelDownloader(storage, null);
        final List<AsiProfileSpec> approvedProfiles = cache.loadApprovedProfiles(gameDir, installationId);
        int approvedCount = 0;
        for (AsiProfileSpec p : approvedProfiles) {
            if (p.approved) approvedCount++;
        }

        // ---- Header Card ----
        LinearLayout header = ui.card();
        ui.cardTitle(header, "AI NATIVE ASI PORTER",
                "Bantu jalankan fitur mod ASI PC melalui sistem kompatibilitas native Android. AI bersifat opsional.");
        String aiStatusText;
        if (aiBusy) {
            aiStatusText = "Sedang menganalisis...";
        } else if (activeSpec == null) {
            aiStatusText = "Nonaktif (Mode Tanpa AI)";
        } else if (storage.isModelInstalled(activeSpec)) {
            aiStatusText = "Siap offline (" + activeSpec.displayName + ")";
        } else {
            aiStatusText = "Model belum terpasang";
        }
        addKvRow(ui, header, "Status engine", "Native Compatibility Engine v" + AsiCapabilitiesGen.ENGINE_API_VERSION);
        addKvRow(ui, header, "Status AI", aiStatusText);
        addKvRow(ui, header, "Model aktif", activeSpec == null ? "Tidak ada (0 MB)" : activeSpec.displayName);
        addKvRow(ui, header, "ABI perangkat", abi64 ? "ARM64 (arm64-v8a) — AI didukung" : "ARMv7 (32-bit) — tanpa AI");
        addKvRow(ui, header, "RAM tersedia", AsiAiCatalog.formatBytes(mi.availMem) + " / " + AsiAiCatalog.formatBytes(mi.totalMem));
        addKvRow(ui, header, "Storage tersedia", AsiAiCatalog.formatBytes(freeStorage));
        addKvRow(ui, header, "Penyimpanan AI", AsiAiCatalog.formatBytes(storage.totalModelBytes())
                + " model • " + AsiAiCatalog.formatBytes(storage.totalCacheBytes()) + " cache");
        addKvRow(ui, header, "Profil aktif", approvedCount + " profil (instalasi ini)");
        addKvRow(ui, header, "Versi database", "DB v" + AsiCapabilitiesGen.DB_VERSION + " ("
                + AsiCapabilitiesGen.ENTRIES.size() + " entri)");
        header.addView(ui.divider());
        TextView recBadge = ui.text("Rekomendasi perangkat: " + rec.reason, 11.5f,
                AsiAiCatalog.MODE_NONE.equals(rec.recommendedMode) ? LauncherUi.TEXT_DIM : LauncherUi.AMBER, false);
        header.addView(recBadge);
        container.addView(header, cardParams(ui));

        // ---- Active Download Progress Panel (if downloading / paused / verifying) ----
        if (liveDownload != null && (liveDownload.state == AsiModelDownloader.State.DOWNLOADING
                || liveDownload.state == AsiModelDownloader.State.CHECKING
                || liveDownload.state == AsiModelDownloader.State.VERIFYING
                || liveDownload.state == AsiModelDownloader.State.INSTALLING
                || liveDownload.state == AsiModelDownloader.State.PAUSED
                || liveDownload.state == AsiModelDownloader.State.WAITING_FOR_NETWORK
                || liveDownload.state == AsiModelDownloader.State.WAITING_FOR_WIFI
                || liveDownload.state == AsiModelDownloader.State.CORRUPTED
                || liveDownload.state == AsiModelDownloader.State.FAILED)) {
            AsiAiCatalog.ModelSpec dlSpec = AsiAiCatalog.byId(liveDownload.modelId);
            if (dlSpec != null) {
                LinearLayout dlCard = ui.card();
                ui.cardTitle(dlCard, "UNDUHAN MODEL · " + dlSpec.displayName, liveDownload.message);
                ProgressBar bar = new ProgressBar(ctx, null, android.R.attr.progressBarStyleHorizontal);
                bar.setMax(100);
                bar.setProgress(liveDownload.percent());
                bar.setIndeterminate(liveDownload.state == AsiModelDownloader.State.CHECKING
                        || liveDownload.state == AsiModelDownloader.State.VERIFYING
                        || liveDownload.state == AsiModelDownloader.State.INSTALLING);
                LinearLayout.LayoutParams bp = ui.matchWrap();
                bp.topMargin = ui.sdp(6);
                bp.bottomMargin = ui.sdp(6);
                dlCard.addView(bar, bp);

                String eta = liveDownload.etaSeconds >= 0 ? formatDuration(liveDownload.etaSeconds) : "-";
                String speed = liveDownload.speedBytesPerSec > 0
                        ? AsiAiCatalog.formatBytes(liveDownload.speedBytesPerSec) + "/s" : "-";
                addKvRow(ui, dlCard, "Status", liveDownload.state.name() + " (" + liveDownload.percent() + "%)");
                addKvRow(ui, dlCard, "Progres", AsiAiCatalog.formatBytes(liveDownload.downloadedBytes)
                        + " / " + AsiAiCatalog.formatBytes(liveDownload.totalBytes));
                addKvRow(ui, dlCard, "Kecepatan / ETA", speed + " • ETA " + eta);

                LinearLayout row = new LinearLayout(ctx);
                row.setOrientation(LinearLayout.HORIZONTAL);
                LinearLayout.LayoutParams btnP = new LinearLayout.LayoutParams(0, ui.dp(48), 1f);
                btnP.rightMargin = ui.sdp(6);
                if (liveDownload.state == AsiModelDownloader.State.DOWNLOADING) {
                    TextView pause = ui.button("PAUSE", LauncherUi.BUTTON_SECONDARY);
                    pause.setOnClickListener(v -> actions.onPauseDownload());
                    row.addView(pause, btnP);
                } else {
                    TextView resume = ui.button("RESUME", LauncherUi.BUTTON_PRIMARY);
                    resume.setOnClickListener(v -> startDownloadWithConfirm(ctx, prefs, dlSpec, actions));
                    row.addView(resume, btnP);
                }
                TextView cancel = ui.button("CANCEL", LauncherUi.BUTTON_DANGER);
                cancel.setOnClickListener(v -> actions.onCancelDownload());
                row.addView(cancel, new LinearLayout.LayoutParams(0, ui.dp(48), 1f));
                LinearLayout.LayoutParams rp = ui.matchWrap();
                rp.topMargin = ui.sdp(6);
                dlCard.addView(row, rp);
                container.addView(dlCard, cardParams(ui));
            }
        }

        // ---- 3 Mode Cards ----
        // Card 1: TANPA AI
        container.addView(buildNoneCard(ctx, ui, currentMode, rec.recommendedMode, actions), cardParams(ui));
        // Card 2: AI LITE
        container.addView(buildModelCard(ctx, ui, prefs, AsiAiCatalog.MODEL_LITE, currentMode,
                rec.recommendedMode, rec.liteEligible, abi64,
                statusInspector.inspectStatus(AsiAiCatalog.MODEL_LITE, abi64, freeStorage),
                storage.isModelInstalled(AsiAiCatalog.MODEL_LITE), actions), cardParams(ui));
        // Card 3: AI PRO
        container.addView(buildModelCard(ctx, ui, prefs, AsiAiCatalog.MODEL_PRO, currentMode,
                rec.recommendedMode, rec.proEligible, abi64,
                statusInspector.inspectStatus(AsiAiCatalog.MODEL_PRO, abi64, freeStorage),
                storage.isModelInstalled(AsiAiCatalog.MODEL_PRO), actions), cardParams(ui));

        // ---- Quick Actions Card ----
        LinearLayout actionsCard = ui.card();
        ui.cardTitle(actionsCard, "AKSI & DIAGNOSTIK",
                "Analisis statis selalu berjalan lokal. AI hanya dipakai saat kamu menekan tombol ANALISIS DENGAN AI.");
        addActionRow(ctx, ui, actionsCard,
                "ANALISIS ASI", LauncherUi.BUTTON_PRIMARY, actions::onAnalyzeAllDeterministic,
                "ANALISIS DENGAN AI", LauncherUi.BUTTON_SECONDARY, actions::onAnalyzeWithAi);
        addActionRow(ctx, ui, actionsCard,
                "KELOLA PROFIL", LauncherUi.BUTTON_SECONDARY, actions::onManageProfiles,
                "RIWAYAT ANALISIS", LauncherUi.BUTTON_SECONDARY, actions::onShowHistory);
        addActionRow(ctx, ui, actionsCard,
                "DIAGNOSTIK", LauncherUi.BUTTON_SECONDARY, actions::onShowDiagnostics,
                "SEGARKAN STATUS", LauncherUi.BUTTON_GHOST, actions::onRefresh);
        container.addView(actionsCard, cardParams(ui));

        // ---- Preferences & Storage Card ----
        LinearLayout cfgCard = ui.card();
        ui.cardTitle(cfgCard, "PENGATURAN UNDUHAN & PENYIMPANAN",
                "Model AI disimpan terpisah dari folder GTA/modloader/CLEO dan tidak ikut backup otomatis Android.");
        Switch wifiOnly = ui.toggle(prefs.getBoolean(LauncherSettings.KEY_AI_WIFI_ONLY, true));
        wifiOnly.setOnCheckedChangeListener((b, on) ->
                prefs.edit().putBoolean(LauncherSettings.KEY_AI_WIFI_ONLY, on).apply());
        cfgCard.addView(ui.switchRow("Wi-Fi only saat unduh model",
                "Mencegah pemakaian kuota seluler tanpa sengaja.", wifiOnly));

        Switch autoAnalyze = ui.toggle(prefs.getBoolean(LauncherSettings.KEY_AI_AUTO_ANALYZE, false));
        autoAnalyze.setOnCheckedChangeListener((b, on) ->
                prefs.edit().putBoolean(LauncherSettings.KEY_AI_AUTO_ANALYZE, on).apply());
        cfgCard.addView(ui.switchRow("Analisis otomatis setelah pasang mod",
                "Default OFF untuk hemat baterai dan RAM.", autoAnalyze));

        cfgCard.addView(ui.divider());
        addActionRow(ctx, ui, cfgCard,
                "HAPUS CACHE (" + AsiAiCatalog.formatBytes(storage.totalCacheBytes()) + ")",
                LauncherUi.BUTTON_SECONDARY, actions::onClearCache,
                "HAPUS HASIL ANALISIS", LauncherUi.BUTTON_SECONDARY, actions::onClearReports);
        container.addView(cfgCard, cardParams(ui));
    }

    private static View buildNoneCard(Context ctx, LauncherUi ui, String activeMode, String recommendedMode,
                                      Actions actions) {
        boolean active = AsiAiCatalog.MODE_NONE.equals(activeMode);
        LinearLayout card = ui.card();
        if (active) {
            card.setBackground(LauncherUi.round(LauncherUi.CARD_RAISED, ui.sdp(12), LauncherUi.AMBER, Math.max(2, ui.dp(1.5f))));
        }
        String badge = active ? "AKTIF • DEFAULT" : (AsiAiCatalog.MODE_NONE.equals(recommendedMode) ? "DIREKOMENDASIKAN" : "0 MB");
        card.addView(ui.caps("1. TANPA AI  ·  " + badge, 11.5f, active ? LauncherUi.AMBER : LauncherUi.TEXT_DIM));
        card.addView(ui.text("Gunakan kompatibilitas dasar tanpa download tambahan. Semua fitur game, adapter resmi, "
                + "database fungsi, dan analisis statis tetap berjalan penuh.", 11.5f, LauncherUi.TEXT_DIM, false));
        if (!active) {
            TextView use = ui.button("GUNAKAN TANPA AI", LauncherUi.BUTTON_SECONDARY);
            use.setOnClickListener(v -> actions.onSelectMode(AsiAiCatalog.MODE_NONE));
            LinearLayout.LayoutParams lp = ui.matchWrap();
            lp.topMargin = ui.sdp(8);
            card.addView(use, lp);
        }
        return card;
    }

    private static View buildModelCard(Context ctx, LauncherUi ui, SharedPreferences prefs,
                                       AsiAiCatalog.ModelSpec spec, String activeMode, String recommendedMode,
                                       boolean eligible, boolean abi64,
                                       AsiModelDownloader.Snapshot snap, boolean installed, Actions actions) {
        boolean active = spec.mode.equals(activeMode);
        boolean isLite = AsiAiCatalog.MODE_LITE.equals(spec.mode);
        LinearLayout card = ui.card();
        if (active) {
            card.setBackground(LauncherUi.round(LauncherUi.CARD_RAISED, ui.sdp(12), LauncherUi.AMBER, Math.max(2, ui.dp(1.5f))));
        }
        String title = (isLite ? "2. AI LITE" : "3. AI PRO") + "  ·  " + spec.sizeLabel();
        if (active) title += "  ·  AKTIF";
        else if (spec.mode.equals(recommendedMode)) title += "  ·  DIREKOMENDASIKAN";
        card.addView(ui.caps(title, 11.5f, active ? LauncherUi.AMBER : LauncherUi.TEXT));
        card.addView(ui.text(spec.displayName + " (" + spec.quantization + ") — " + spec.description,
                11.5f, LauncherUi.TEXT_DIM, false));
        card.addView(ui.text("Status: " + (installed ? "TERPASANG (siap offline)" : snap.state.name() + " — " + snap.message),
                11f, installed ? LauncherUi.GREEN : LauncherUi.TEXT_FAINT, false));
        if (!abi64) {
            card.addView(ui.text("Tidak tersedia pada perangkat ARMv7 (32-bit). Launcher & game tetap berjalan normal.",
                    11f, LauncherUi.AMBER, false));
        } else if (!eligible && !installed) {
            card.addView(ui.text("Perangkat berada di bawah rekomendasi memori/storage untuk model ini.",
                    11f, LauncherUi.AMBER, false));
        }

        LinearLayout btns = new LinearLayout(ctx);
        btns.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams lp = ui.matchWrap();
        lp.topMargin = ui.sdp(8);

        if (installed) {
            if (!active) {
                TextView use = ui.button("GUNAKAN", LauncherUi.BUTTON_PRIMARY);
                use.setOnClickListener(v -> actions.onSelectMode(spec.mode));
                addFlexButton(ui, btns, use, true);
            } else {
                TextView off = ui.button("NONAKTIFKAN", LauncherUi.BUTTON_SECONDARY);
                off.setOnClickListener(v -> actions.onSelectMode(AsiAiCatalog.MODE_NONE));
                addFlexButton(ui, btns, off, true);
            }
            TextView verify = ui.button("VERIFIKASI", LauncherUi.BUTTON_SECONDARY);
            verify.setOnClickListener(v -> actions.onVerifyModel(spec));
            addFlexButton(ui, btns, verify, true);
            TextView del = ui.button("HAPUS MODEL", LauncherUi.BUTTON_DANGER);
            del.setOnClickListener(v -> actions.onDeleteModel(spec));
            addFlexButton(ui, btns, del, false);
        } else {
            if (abi64) {
                String dlLabel = snap.downloadedBytes > 0 ? "LANJUTKAN" : "DOWNLOAD";
                TextView dl = ui.button(dlLabel, LauncherUi.BUTTON_PRIMARY);
                dl.setOnClickListener(v -> startDownloadWithConfirm(ctx, prefs, spec, actions));
                addFlexButton(ui, btns, dl, true);
            }
            TextView imp = ui.button("IMPORT OFFLINE", LauncherUi.BUTTON_SECONDARY);
            imp.setOnClickListener(v -> actions.onImportOffline(spec));
            addFlexButton(ui, btns, imp, true);
            TextView info = ui.button("DETAIL", LauncherUi.BUTTON_GHOST);
            info.setOnClickListener(v -> showModelDetails(ctx, spec));
            addFlexButton(ui, btns, info, false);
        }
        card.addView(btns, lp);
        return card;
    }

    private static void startDownloadWithConfirm(Context ctx, SharedPreferences prefs,
                                                 AsiAiCatalog.ModelSpec spec, Actions actions) {
        boolean wifiOnly = prefs.getBoolean(LauncherSettings.KEY_AI_WIFI_ONLY, true);
        AsiModelDownloadService.AndroidNetworkProbe probe = new AsiModelDownloadService.AndroidNetworkProbe(ctx);
        if (!probe.isConnected()) {
            new AlertDialog.Builder(ctx)
                    .setTitle("Tidak ada koneksi")
                    .setMessage("Aktifkan internet untuk mengunduh " + spec.displayName + " (" + spec.sizeLabel()
                            + "), atau gunakan IMPORT OFFLINE dari file GGUF lokal.")
                    .setPositiveButton("TUTUP", null)
                    .show();
            return;
        }
        if (!probe.isWifiOrUnmetered()) {
            if (wifiOnly) {
                new AlertDialog.Builder(ctx)
                        .setTitle("Opsi Wi-Fi Only aktif")
                        .setMessage("Matikan opsi 'Wi-Fi only' di bawah jika ingin mengunduh "
                                + spec.sizeLabel() + " menggunakan data seluler.")
                        .setPositiveButton("LANJUT PAKAI DATA", (d, w) -> actions.onStartDownload(spec, true))
                        .setNegativeButton("TUNGGU WI-FI", null)
                        .show();
                return;
            }
            new AlertDialog.Builder(ctx)
                    .setTitle("Konfirmasi data seluler")
                    .setMessage("Model " + spec.displayName + " berukuran " + spec.sizeLabel()
                            + ". Lanjutkan unduhan memakai data seluler?")
                    .setPositiveButton("LANJUTKAN", (d, w) -> actions.onStartDownload(spec, true))
                    .setNegativeButton("BATAL", null)
                    .show();
            return;
        }
        actions.onStartDownload(spec, false);
    }

    private static void showModelDetails(Context ctx, AsiAiCatalog.ModelSpec spec) {
        String msg = "ID: " + spec.modelId + "\n"
                + "Penerbit: " + spec.publisher + "\n"
                + "Arsitektur: " + spec.architecture + " (" + spec.quantization + ")\n"
                + "Lisensi: " + spec.license + "\n"
                + "Repo: " + spec.repository + "\n"
                + "Revision (pinned): " + spec.pinnedRevision + "\n"
                + "File: " + spec.filename + "\n"
                + "Ukuran: " + spec.expectedSize + " byte (" + spec.sizeLabel() + ")\n"
                + "SHA-256: " + spec.sha256 + "\n"
                + "ABI: " + spec.supportedAbi + "\n"
                + "Batas konteks: " + spec.contextLimit + " token\n"
                + "Sumber: " + spec.downloadUrl();
        new AlertDialog.Builder(ctx)
                .setTitle("Detail Model")
                .setMessage(msg)
                .setPositiveButton("TUTUP", null)
                .show();
    }

    private static void addKvRow(LauncherUi ui, LinearLayout parent, String key, String value) {
        LinearLayout row = new LinearLayout(parent.getContext());
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setGravity(Gravity.CENTER_VERTICAL);
        TextView k = ui.text(key, 11.2f, LauncherUi.TEXT_FAINT, false);
        TextView v = ui.text(value, 11.2f, LauncherUi.TEXT, true);
        v.setGravity(Gravity.END);
        row.addView(k, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 40f));
        row.addView(v, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 60f));
        LinearLayout.LayoutParams rp = ui.matchWrap();
        rp.topMargin = ui.sdp(3);
        parent.addView(row, rp);
    }

    private static void addActionRow(Context ctx, LauncherUi ui, LinearLayout parent,
                                     String l1, int s1, Runnable r1,
                                     String l2, int s2, Runnable r2) {
        LinearLayout row = new LinearLayout(ctx);
        row.setOrientation(LinearLayout.HORIZONTAL);
        TextView b1 = ui.button(l1, s1);
        b1.setOnClickListener(v -> r1.run());
        TextView b2 = ui.button(l2, s2);
        b2.setOnClickListener(v -> r2.run());
        addFlexButton(ui, row, b1, true);
        addFlexButton(ui, row, b2, false);
        LinearLayout.LayoutParams rp = ui.matchWrap();
        rp.topMargin = ui.sdp(6);
        parent.addView(row, rp);
    }

    private static void addFlexButton(LauncherUi ui, LinearLayout row, TextView btn, boolean gapRight) {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(0, ui.dp(48), 1f);
        if (gapRight) {
            p.rightMargin = ui.sdp(6);
        }
        row.addView(btn, p);
    }

    private static LinearLayout.LayoutParams cardParams(LauncherUi ui) {
        LinearLayout.LayoutParams p = ui.matchWrap();
        p.bottomMargin = ui.sdp(10);
        return p;
    }

    static String formatDuration(long sec) {
        if (sec < 60) {
            return sec + " dtk";
        }
        long m = sec / 60;
        long s = sec % 60;
        if (m < 60) {
            return String.format(Locale.US, "%d mnt %02d dtk", m, s);
        }
        return String.format(Locale.US, "%d jam %02d mnt", m / 60, m % 60);
    }
}
