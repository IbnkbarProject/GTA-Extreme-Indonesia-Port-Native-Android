package mu.alma.gtasa.port;

import android.app.Dialog;
import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.ColorDrawable;
import android.graphics.drawable.GradientDrawable;
import android.text.InputType;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowManager;
import android.view.inputmethod.EditorInfo;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.TextView;

/**
 * The in-game dialogs in GTA's colours instead of Android's white ones: a black panel, a gold
 * title, white text, a dark input and gold / grey buttons. Used for typing a cheat code, DYOM's
 * text, the co-op chat and the failed-mission prompt.
 */
final class GtaDialog {

    private final Context context;
    private final Dialog dialog;
    private final LinearLayout body;
    private final LinearLayout buttons;
    private final float density;
    private Runnable onDismiss;
    private boolean answered;

    GtaDialog(Context context, String title) {
        this(context, title, false);
    }

    GtaDialog(Context context, String title, boolean overlay) {
        this.context = context;
        this.density = context.getResources().getDisplayMetrics().density;
        dialog = new Dialog(context);
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);

        LinearLayout root = new LinearLayout(context);
        root.setOrientation(LinearLayout.VERTICAL);
        GradientDrawable panel = new GradientDrawable();
        panel.setColor(overlay ? 0xA610141A : 0xF0000000);  // the menu's black, a little more solid over the game
        panel.setCornerRadius(dp(3));
        panel.setStroke(Math.max(1, dp(1)), 0x40FFFFFF);
        root.setBackground(panel);

        TextView header = new TextView(context);
        header.setText(title.toUpperCase());
        header.setTextColor(GtaMenu.GOLD);
        header.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        header.setTextSize(TypedValue.COMPLEX_UNIT_SP, 19);
        header.setLetterSpacing(0.04f);
        header.setPadding(dp(16), dp(12), dp(16), dp(10));
        GradientDrawable headerBack = new GradientDrawable();
        headerBack.setColor(0x26E8A838);
        header.setBackground(headerBack);
        root.addView(header);
        View rule = new View(context);
        rule.setBackgroundColor(GtaMenu.GOLD);
        root.addView(rule, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, Math.max(2, dp(2))));

        body = new LinearLayout(context);
        body.setOrientation(LinearLayout.VERTICAL);
        body.setPadding(dp(16), dp(12), dp(16), dp(4));
        root.addView(body);

        buttons = new LinearLayout(context);
        buttons.setOrientation(LinearLayout.HORIZONTAL);
        buttons.setGravity(Gravity.END);
        buttons.setPadding(dp(10), dp(4), dp(10), dp(10));
        root.addView(buttons);

        dialog.setContentView(root);
        Window window = dialog.getWindow();
        if (window != null) {
            window.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
            window.setDimAmount(overlay ? 0f : 0.35f);
        }
        dialog.setOnDismissListener(d -> {
            if (onDismiss != null)
                onDismiss.run();
        });
    }

    int dp(float value) {
        return (int) (value * density + 0.5f);
    }

    GtaDialog message(String text) {
        TextView view = new TextView(context);
        view.setText(text);
        view.setTextColor(GtaMenu.WHITE);
        view.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
        view.setLineSpacing(0, 1.1f);
        view.setPadding(0, 0, 0, dp(8));
        body.addView(view);
        return this;
    }

    /** A dark single-line field, added to the body. */
    EditText input(String hint, int inputType) {
        EditText input = new EditText(context);
        input.setSingleLine(true);
        input.setHint(hint);
        input.setInputType(inputType);
        input.setImeOptions(EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_ACTION_DONE);
        input.setTextColor(GtaMenu.WHITE);
        input.setHintTextColor(GtaMenu.DIM);
        input.setTextSize(TypedValue.COMPLEX_UNIT_SP, 17);
        input.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        GradientDrawable field = new GradientDrawable();
        field.setColor(0xFF15171A);
        field.setCornerRadius(dp(2));
        field.setStroke(Math.max(1, dp(1)), 0x80E8A838);
        input.setBackground(field);
        input.setPadding(dp(12), dp(10), dp(12), dp(10));
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        params.bottomMargin = dp(8);
        body.addView(input, params);
        return input;
    }

    CheckBox checkBox(String text, boolean checked) {
        CheckBox box = new CheckBox(context);
        box.setText(text);
        box.setChecked(checked);
        box.setTextColor(GtaMenu.WHITE);
        box.setButtonTintList(ColorStateList.valueOf(GtaMenu.GOLD));
        body.addView(box);
        return box;
    }

    /** A small dark button for a row of chips (the DYOM colour codes). */
    Button chip(String text) {
        Button chip = new Button(context);
        chip.setText(text);
        chip.setAllCaps(false);
        chip.setMinWidth(0);
        chip.setMinimumWidth(0);
        chip.setMinHeight(0);
        chip.setMinimumHeight(0);
        chip.setFocusable(false);
        chip.setTextColor(GtaMenu.WHITE);
        chip.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        GradientDrawable back = new GradientDrawable();
        back.setColor(0xFF1E2125);
        back.setCornerRadius(dp(2));
        back.setStroke(Math.max(1, dp(1)), 0x55FFFFFF);
        chip.setBackground(back);
        chip.setPadding(dp(8), dp(6), dp(8), dp(6));
        return chip;
    }

    GtaDialog view(View view) {
        body.addView(view);
        return this;
    }

    /** A button; it closes the dialog, then runs action (which may be null). */
    GtaDialog button(String text, boolean primary, final Runnable action) {
        Button button = new Button(context);
        button.setText(text.toUpperCase());
        button.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        button.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
        button.setTextColor(primary ? 0xFF1A1206 : GtaMenu.WHITE);
        GradientDrawable back = new GradientDrawable();
        back.setColor(primary ? GtaMenu.GOLD : 0xFF24272B);
        back.setCornerRadius(dp(2));
        if (!primary)
            back.setStroke(Math.max(1, dp(1)), 0x55FFFFFF);
        button.setBackground(back);
        button.setMinWidth(dp(88));
        button.setMinimumWidth(dp(88));
        button.setPadding(dp(14), dp(8), dp(14), dp(8));
        button.setOnClickListener(v -> {
            answered = true;
            dialog.dismiss();
            if (action != null)
                action.run();
        });
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        params.leftMargin = dp(8);
        buttons.addView(button, params);
        return this;
    }

    /** Runs when the dialog goes, however it goes (a button, Back, a tap outside, dismiss()). */
    GtaDialog onDismiss(Runnable action) {
        onDismiss = action;
        return this;
    }

    GtaDialog cancelable(boolean cancelable) {
        dialog.setCancelable(cancelable);
        dialog.setCanceledOnTouchOutside(cancelable);
        return this;
    }

    /** True once a button closed it (not Back or a tap outside). */
    boolean answered() {
        return answered;
    }

    void markAnswered() {
        answered = true;
    }

    Dialog show(boolean keyboard) {
        Window window = dialog.getWindow();
        if (window != null) {
            int width = context.getResources().getDisplayMetrics().widthPixels;
            window.setLayout(Math.min(width * 9 / 10, dp(520)), ViewGroup.LayoutParams.WRAP_CONTENT);
            if (keyboard)
                window.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_VISIBLE);
        }
        dialog.show();
        if (window != null) {
            int width = context.getResources().getDisplayMetrics().widthPixels;
            window.setLayout(Math.min(width * 9 / 10, dp(520)), ViewGroup.LayoutParams.WRAP_CONTENT);
        }
        return dialog;
    }

    Dialog dialog() {
        return dialog;
    }

    static final int CODE_INPUT = InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_CAP_CHARACTERS
            | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS;
}
