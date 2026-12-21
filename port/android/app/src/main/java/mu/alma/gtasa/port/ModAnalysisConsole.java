package mu.alma.gtasa.port;

import android.app.Activity;
import android.app.AlertDialog;
import android.graphics.Typeface;
import android.graphics.drawable.ColorDrawable;
import android.os.SystemClock;
import android.view.Gravity;
import android.view.View;
import android.view.Window;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

/** Read-only progress transcript. Only the service can advance the inference stages. */
final class ModAnalysisConsole {
    final AlertDialog dialog;
    private final LauncherUi ui;
    private final LinearLayout transcript;
    private final ScrollView scroll;
    private final TextView time, status, action;
    private final Runnable cancel;
    private final long start = SystemClock.elapsedRealtime();
    private final int inferenceMs;
    private long limit;
    private String phase = "Menghubungkan";
    private final String basic;
    private boolean running = true;
    private static final int GREEN = 0xff76e3b0, WHITE = 0xffedf1f5, MUTED = 0xffacb9c7;
    private static final int AMBER = 0xffffbd50;

    private final Runnable clock = new Runnable() {
        @Override public void run() {
            if (!active()) return;
            long elapsed = elapsed();
            time.setText(seconds(elapsed));
            status.setText(phase + " / sisa batas " + seconds(Math.max(0, limit - elapsed)));
            if (elapsed >= limit) stop("Batas waktu tercapai.");
            else time.postDelayed(this, Math.min(1000L, limit - elapsed));
        }
    };

    private long elapsed() { return SystemClock.elapsedRealtime() - start; }

    private static String seconds(long ms) {
        long s = ms / 1000;
        return (s/60) + ":" + (s%60 < 10 ? "0" : "") + s%60;
    }

    private TextView mono(String text, int color) {
        TextView v = ui.text(text, 12f, color, false);
        v.setTypeface(Typeface.MONOSPACE);
        return v;
    }

    ModAnalysisConsole(Activity host, LauncherUi ui, ModDoctor.Case item, String basic,
                       AsiAiCatalog.ModelSpec model, Runnable cancel) {
        this.ui = ui;
        this.cancel = cancel;
        this.basic = basic;
        // Include a bounded allowance for IPC and opening the local model.
        inferenceMs = model == null ? 0 : AsiAiClient.inferenceLimitMs(model);
        limit = 60000L;
        LinearLayout root = new LinearLayout(host);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(ui.sdp(16), ui.sdp(12), ui.sdp(16), ui.sdp(12));
        root.setBackground(LauncherUi.round(0xff10151b, ui.sdp(14), 0xff3a4753, Math.max(1,ui.dp(1))));
        LinearLayout header = new LinearLayout(host);
        header.setGravity(Gravity.CENTER_VERTICAL);
        header.addView(mono(">_  DIAGNOSIS  /  " + item.group, AMBER), new LinearLayout.LayoutParams(0,-2,1f));
        time = mono("", MUTED);
        header.addView(time);
        root.addView(header, ui.matchWrap());
        scroll = new ScrollView(host);
        scroll.setBackgroundColor(0xff090e13);
        transcript = new LinearLayout(host);
        transcript.setOrientation(LinearLayout.VERTICAL);
        int pad = ui.sdp(10);
        transcript.setPadding(pad,pad,pad,pad);
        scroll.addView(transcript);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1,0,1f);
        lp.setMargins(0, ui.sdp(8), 0, ui.sdp(8));
        root.addView(scroll, lp);
        LinearLayout footer = new LinearLayout(host);
        footer.setGravity(Gravity.CENTER_VERTICAL);
        status = mono("Menyiapkan", GREEN);
        footer.addView(status, new LinearLayout.LayoutParams(0,-2,1f));
        action = ui.button("BATAL", LauncherUi.BUTTON_SECONDARY);
        action.setOnClickListener(v -> {
            if (running) stop("Dibatalkan pengguna.");
            else dialogClose();
        });
        footer.addView(action, new LinearLayout.LayoutParams(-2,ui.dp(48)));
        root.addView(footer, ui.matchWrap());
        dialog = new AlertDialog.Builder(host).create();
        dialog.setCanceledOnTouchOutside(false);
        dialog.setOnDismissListener(d -> {
            time.removeCallbacks(clock);
            if (running) {
                running = false;
                cancel.run();
            }
        });
        dialog.show();
        dialog.setContentView(root);
        Window w = dialog.getWindow();
        if (w != null) {
            w.setBackgroundDrawable(new ColorDrawable(0));
            android.util.DisplayMetrics dm = host.getResources().getDisplayMetrics();
            w.setLayout(Math.min(ui.dp(650), Math.round(dm.widthPixels * 0.93f)), Math.round(dm.heightPixels * 0.88f));
        }
        append("> " + item.name, WHITE);
        for (String fact : item.facts) append("  " + fact, MUTED);
        if (model!=null) {
            log("Menghubungkan AI lokal / " + model.displayName);
            status.setText("Berjalan / batas " + limit/1000 + " dtk");
            clock.run();
        }
    }

    private void dialogClose() { dialog.dismiss(); }
    boolean active() { return running && dialog.isShowing(); }

    private void append(String text, int color) {
        TextView line = mono(text, color);
        line.setPadding(0,0,0,ui.sdp(4));
        transcript.addView(line, ui.matchWrap());
    }

    private void log(String text) {
        append("[" + seconds(elapsed()) + "] " + text, GREEN);
        scroll.post(() -> scroll.fullScroll(View.FOCUS_DOWN));
    }

    void stage(int step) {
        if (!active()) return;
        if (step == AsiAiService.MSG_ENGINE) log(phase = "Menyiapkan mesin AI");
        if (step == AsiAiService.MSG_MODEL) log(phase = "Memuat model ke RAM");
        if (step == AsiAiService.MSG_INFERENCE) {
            limit = elapsed() + inferenceMs + 5000L;
            phase = "Menganalisis";
            log("Menilai bukti dan memilih perbaikan. Batas inferensi " + inferenceMs/1000 + " dtk.");
        }
    }

    void success(String result, long load, long infer, int tokens) {
        if (!active()) return;
        log("Respons valid / muat " + load + " ms / analisis " + infer + " ms / " + tokens + " token");
        finish("SARAN AI LOKAL", result);
    }

    void fallback(String why) {
        if (!active()) return;
        log(ModDoctor.clean(why));
        finish("ANALISIS DASAR", basic);
    }

    private void stop(String why) {
        fallback(why);
        cancel.run();
    }

    private void finish(String label, String result) {
        running = false;
        time.removeCallbacks(clock);
        time.setText(seconds(elapsed()));
        status.setText(label);
        action.setText("TUTUP");
        int top = transcript.getChildCount();
        append("> " + label, AMBER);
        append(result, WHITE);
        scroll.post(() -> scroll.scrollTo(0, transcript.getChildAt(top).getTop()));
    }
}
