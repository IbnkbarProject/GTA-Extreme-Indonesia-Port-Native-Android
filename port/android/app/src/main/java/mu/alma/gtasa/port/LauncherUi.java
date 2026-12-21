package mu.alma.gtasa.port;

import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.text.TextUtils;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.SeekBar;
import android.widget.Switch;
import android.widget.TextView;

import java.util.ArrayList;
import java.util.List;

/**
 * The launcher's look: the palette and the small builders GateActivity lays its two screens out with. Everything is
 * code (no XML layouts), sized in dp and scaled down a little on short landscape screens so the home screen never
 * scrolls on 16:9 or 20:9.
 */
final class LauncherUi {
    // charcoal canvas, slate cards, warm amber and crimson
    static final int CANVAS = 0xFF0A0C0F;
    static final int CARD = 0xFF14181D;
    static final int CARD_RAISED = 0xFF1A1F26;
    static final int BORDER = 0xFF262D35;
    static final int WELL = 0xFF040406;      // behind the loading-screen art, the colour of its own black frame
    static final int AMBER = 0xFFE8A234;
    static final int AMBER_DIM = 0x33E8A234;
    static final int CRIMSON = 0xFFC83E32;
    static final int GREEN = 0xFF5FCB7A;
    static final int TEXT = 0xFFF2F4F5;
    static final int TEXT_DIM = 0xFFA3ABB3;
    static final int TEXT_FAINT = 0xFF6E7781;
    static final int ON_AMBER = 0xFF140E04;

    final Context context;
    final float density;
    /** Text and spacing factor: 1 on a normal phone, down to 0.82 on a short landscape screen. */
    final float scale;

    LauncherUi(Context context, int heightDp) {
        this.context = context;
        this.density = context.getResources().getDisplayMetrics().density;
        this.scale = uiScale(heightDp);
    }

    /** 360 dp of height (a 720p or 1080p phone in landscape) is 1; shorter shrinks, taller grows a little. */
    static float uiScale(int heightDp) {
        if (heightDp <= 0)
            return 1f;
        float s = heightDp / 380f;
        return Math.max(0.82f, Math.min(1.12f, s));
    }

    int dp(float value) {
        return Math.round(value * density);
    }

    /** dp scaled with the screen. */
    int sdp(float value) {
        return Math.round(value * density * scale);
    }

    TextView text(String value, float sizeSp, int color, boolean bold) {
        TextView view = new TextView(context);
        view.setText(value);
        view.setTextSize(sizeSp * scale);
        view.setTextColor(color);
        view.setIncludeFontPadding(false);
        if (bold)
            view.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        return view;
    }

    private static Typeface titleFont;

    /** The title face: Pricedown (assets/fonts/gta_title.otf), or a bold condensed sans if it cannot load. */
    static Typeface titleFont(Context context) {
        if (titleFont == null) {
            try {
                titleFont = Typeface.createFromAsset(context.getAssets(), "fonts/gta_title.otf");
            } catch (RuntimeException e) {
                titleFont = Typeface.create("sans-serif-condensed", Typeface.BOLD);
            }
        }
        return titleFont;
    }

    /** The launcher's title: one line in the title face, white on a thick near-black outline with a soft shadow. */
    OutlinedTitleView title(String value, float sizeSp) {
        OutlinedTitleView view = new OutlinedTitleView(context, value, titleFont(context),
                android.util.TypedValue.applyDimension(android.util.TypedValue.COMPLEX_UNIT_SP, sizeSp * scale,
                        context.getResources().getDisplayMetrics()));
        return view;
    }

    static final class OutlinedTitleView extends View {
        static final int FILL = 0xFFFFFFFF, OUTLINE = 0xFF050507;
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final String text;
        private final float outline;

        OutlinedTitleView(Context context, String text, Typeface face, float sizePx) {
            super(context);
            this.text = text;
            paint.setTypeface(face);
            paint.setTextSize(sizePx);
            paint.setLetterSpacing(0.02f);
            outline = Math.max(2f, sizePx * 0.11f);
            // a shadow layer needs the software path on some GPUs' text drawing
            setLayerType(View.LAYER_TYPE_SOFTWARE, null);
        }

        String getText() {
            return text;
        }

        @Override
        protected void onMeasure(int widthSpec, int heightSpec) {
            Paint.FontMetrics f = paint.getFontMetrics();
            int width = (int) Math.ceil(paint.measureText(text) + outline * 2f);
            int height = (int) Math.ceil(f.descent - f.ascent + outline * 2f);
            setMeasuredDimension(resolveSize(width, widthSpec), resolveSize(height, heightSpec));
        }

        @Override
        protected void onDraw(Canvas canvas) {
            Paint.FontMetrics f = paint.getFontMetrics();
            float textWidth = paint.measureText(text);
            float available = getWidth() - outline * 2f;
            canvas.save();
            // a row narrower than the title squeezes it sideways rather than cutting it
            if (textWidth > available && available > 0f)
                canvas.scale(available / textWidth, 1f, 0f, getHeight() * 0.5f);
            float x = outline;
            float y = (getHeight() - (f.descent - f.ascent)) * 0.5f - f.ascent;
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeJoin(Paint.Join.ROUND);
            paint.setStrokeWidth(outline * 2f);
            paint.setColor(OUTLINE);
            paint.setShadowLayer(outline * 1.2f, 0f, outline * 0.7f, 0xCC000000);
            canvas.drawText(text, x, y, paint);
            paint.clearShadowLayer();
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(FILL);
            canvas.drawText(text, x, y, paint);
            canvas.restore();
        }
    }

    /** One line that ends in an ellipsis rather than wrapping. */
    TextView line(String value, float sizeSp, int color, boolean bold) {
        TextView view = text(value, sizeSp, color, bold);
        view.setSingleLine(true);
        view.setEllipsize(TextUtils.TruncateAt.END);
        return view;
    }

    /** Small spaced capitals: section titles and labels. */
    TextView caps(String value, float sizeSp, int color) {
        TextView view = line(value, sizeSp, color, true);
        view.setLetterSpacing(0.14f);
        return view;
    }

    static GradientDrawable round(int color, float radiusPx, int strokeColor, int strokePx) {
        GradientDrawable d = new GradientDrawable();
        d.setColor(color);
        d.setCornerRadius(radiusPx);
        if (strokePx > 0)
            d.setStroke(strokePx, strokeColor);
        return d;
    }

    GradientDrawable cardBackground() {
        return round(CARD, sdp(12), BORDER, Math.max(1, dp(1)));
    }

    /** A slate card: a vertical stack with padding. */
    LinearLayout card() {
        LinearLayout card = new LinearLayout(context);
        card.setOrientation(LinearLayout.VERTICAL);
        card.setBackground(cardBackground());
        card.setPadding(sdp(14), sdp(12), sdp(14), sdp(12));
        return card;
    }

    /** A card's title: spaced amber capitals with a hint line under it. */
    void cardTitle(LinearLayout card, String title, String hint) {
        card.addView(caps(title, 11.5f, AMBER));
        if (hint != null) {
            TextView h = text(hint, 11.5f, TEXT_FAINT, false);
            h.setPadding(0, sdp(4), 0, sdp(2));
            card.addView(h);
        }
    }

    LinearLayout.LayoutParams matchWrap() {
        return new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
    }

    LinearLayout.LayoutParams weight(float weight, boolean horizontal) {
        return horizontal
                ? new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, weight)
                : new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, weight);
    }

    View gap(int px, boolean horizontal) {
        View v = new View(context);
        v.setLayoutParams(horizontal ? new LinearLayout.LayoutParams(px, 1) : new LinearLayout.LayoutParams(1, px));
        return v;
    }

    /** A thin rule inside a card. */
    View divider() {
        View v = new View(context);
        v.setBackgroundColor(BORDER);
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                Math.max(1, dp(1)));
        p.topMargin = sdp(8);
        p.bottomMargin = sdp(8);
        v.setLayoutParams(p);
        return v;
    }

    static final int BUTTON_PRIMARY = 0, BUTTON_SECONDARY = 1, BUTTON_GHOST = 2, BUTTON_DANGER = 3,
            BUTTON_WAITING = 4;

    /** A flat button: PRIMARY amber with dark text, SECONDARY slate with a border, GHOST text only. */
    TextView button(String label, int style) {
        TextView b = line(label, 13f, TEXT, true);
        b.setLetterSpacing(0.10f);
        b.setGravity(Gravity.CENTER);
        b.setPadding(sdp(16), 0, sdp(16), 0);
        b.setMinWidth(sdp(84));
        // WRAP_CONTENT actions must keep a finger-sized target even on compact screens.
        b.setMinHeight(dp(48));
        styleButton(b, style);
        b.setClickable(true);
        b.setFocusable(true);
        return b;
    }

    void styleButton(TextView b, int style) {
        float r = sdp(9);
        switch (style) {
            case BUTTON_PRIMARY:
                b.setBackground(round(AMBER, r, 0x66FFE3A6, Math.max(1, dp(1))));
                b.setTextColor(ON_AMBER);
                break;
            case BUTTON_WAITING:
                // the PLAY slot while something must be fixed first: amber text, amber border, dark fill
                b.setBackground(round(0xFF22190A, r, AMBER, Math.max(1, dp(1.5f))));
                b.setTextColor(AMBER);
                break;
            case BUTTON_DANGER:
                b.setBackground(round(0x00000000, r, 0x88C83E32, Math.max(1, dp(1))));
                b.setTextColor(0xFFE77A6E);
                break;
            case BUTTON_GHOST:
                b.setBackground(round(0x00000000, r, 0x00000000, 0));
                b.setTextColor(TEXT_DIM);
                break;
            default:
                b.setBackground(round(CARD_RAISED, r, BORDER, Math.max(1, dp(1))));
                b.setTextColor(TEXT);
                break;
        }
    }

    /** A small rounded tag: a status (FILES READY), a version pill. */
    TextView pill(String label, int textColor, int fill, int stroke) {
        TextView p = line(label, 10.5f, textColor, true);
        p.setLetterSpacing(0.10f);
        p.setGravity(Gravity.CENTER);
        p.setPadding(sdp(9), sdp(4), sdp(9), sdp(4));
        p.setBackground(round(fill, sdp(20), stroke, Math.max(1, dp(1))));
        return p;
    }

    /** Loading-screen art on its own black, whole: FIT_CENTER keeps the angled GTA frame. */
    ImageView art(int resId) {
        ImageView image = new ImageView(context);
        image.setScaleType(ImageView.ScaleType.FIT_CENTER);
        image.setBackgroundColor(WELL);
        image.setImageResource(resId);
        image.setAdjustViewBounds(false);
        return image;
    }

    /** A dark fade up from the bottom (and from the left), so text over the art reads. */
    View scrim(boolean fromLeft) {
        View v = new View(context);
        GradientDrawable d = new GradientDrawable(
                fromLeft ? GradientDrawable.Orientation.BL_TR : GradientDrawable.Orientation.BOTTOM_TOP,
                new int[]{0xE6040406, 0x99040406, 0x00040406});
        v.setBackground(d);
        return v;
    }

    FrameLayout.LayoutParams frame(int w, int h, int gravity) {
        return new FrameLayout.LayoutParams(w, h, gravity);
    }

    /** Amber thumb and track for the platform Switch. */
    Switch toggle(boolean checked) {
        Switch s = new Switch(context);
        s.setChecked(checked);
        int[][] states = {new int[]{android.R.attr.state_checked}, new int[]{}};
        s.setThumbTintList(new ColorStateList(states, new int[]{AMBER, 0xFF8A939C}));
        s.setTrackTintList(new ColorStateList(states, new int[]{0x99E8A234, 0x553A424B}));
        s.setShowText(false);
        return s;
    }

    /** A setting with a switch on the right: a title and an optional hint under it. */
    LinearLayout switchRow(String title, String hint, Switch toggle) {
        LinearLayout row = new LinearLayout(context);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPadding(0, sdp(7), 0, sdp(7));
        LinearLayout texts = new LinearLayout(context);
        texts.setOrientation(LinearLayout.VERTICAL);
        texts.addView(text(title, 14f, TEXT, false));
        if (hint != null) {
            TextView h = text(hint, 11f, TEXT_FAINT, false);
            h.setPadding(0, sdp(3), sdp(10), 0);
            texts.addView(h);
        }
        row.addView(texts, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        row.addView(toggle, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT));
        row.setOnClickListener(v -> toggle.toggle());
        return row;
    }

    /**
     * v1.0.0 (v41): a switch row that also says NYALA (amber) or MATI beside the switch, as the in-game settings' chips
     * do; it follows setChecked too.
     */
    LinearLayout switchRowWithState(String title, String hint, Switch toggle) {
        LinearLayout row = switchRow(title, hint, toggle);
        final TextView state = text("", 12f, TEXT_FAINT, true);
        state.setPadding(0, 0, sdp(8), 0);
        Runnable show = () -> {
            boolean on = toggle.isChecked();
            state.setText(on ? ToggleChoice.LABELS[0] : ToggleChoice.LABELS[1]);
            state.setTextColor(on ? AMBER : TEXT_FAINT);
        };
        show.run();
        toggle.setOnCheckedChangeListener((view, checked) -> show.run());
        row.addView(state, row.getChildCount() - 1, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        return row;
    }

    /** A labelled seek bar: the value in amber on the right of its title. */
    static final class Slider {
        SeekBar bar;
        TextView value;
        int min, max, step = 1;  // v1.0.3: step (Ukuran Peta: 5%)
        String unit = "%";
        Runnable onChange;  // v1.1.0 (56) P11B: the user moved it (KECERAHAN)

        int get() {
            return min + bar.getProgress() * step;
        }

        void set(int v) {
            bar.setProgress(Math.max(0, Math.min((max - min) / step, Math.round((v - min) / (float) step))));
            value.setText(get() + unit);
        }
    }

    Slider slider(LinearLayout parent, String title, int min, int max, int initial) {
        return slider(parent, title, min, max, 1, initial);
    }

    Slider slider(LinearLayout parent, String title, int min, int max, int step, int initial) {
        final Slider s = new Slider();
        s.min = min;
        s.max = max;
        s.step = Math.max(1, step);
        LinearLayout head = new LinearLayout(context);
        head.setOrientation(LinearLayout.HORIZONTAL);
        head.setPadding(0, sdp(8), 0, 0);
        head.addView(text(title, 14f, TEXT, false), new LinearLayout.LayoutParams(0,
                ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        s.value = text("", 14f, AMBER, true);
        head.addView(s.value);
        parent.addView(head, matchWrap());
        s.bar = new SeekBar(context);
        s.bar.setMax((max - min) / s.step);
        s.bar.setProgressTintList(ColorStateList.valueOf(AMBER));
        s.bar.setThumbTintList(ColorStateList.valueOf(AMBER));
        s.bar.setProgressBackgroundTintList(ColorStateList.valueOf(0xFF3A424B));
        s.bar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override
            public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
                s.value.setText(s.get() + s.unit);
                if (fromUser && s.onChange != null)
                    s.onChange.run();
            }

            @Override
            public void onStartTrackingTouch(SeekBar seekBar) {
            }

            @Override
            public void onStopTrackingTouch(SeekBar seekBar) {
            }
        });
        s.set(initial);
        parent.addView(s.bar, matchWrap());
        return s;
    }

    /** A row of choices, one selected: the streaming budget, the resolution scale, shadows. */
    static final class Chips {
        final LinearLayout view;
        final List<TextView> chips = new ArrayList<TextView>();
        final List<Object> values = new ArrayList<Object>();
        int selected = -1;
        Runnable onChange;
        private final LauncherUi ui;

        Chips(LauncherUi ui) {
            this.ui = ui;
            view = new LinearLayout(ui.context);
            view.setOrientation(LinearLayout.HORIZONTAL);
            view.setPadding(0, ui.sdp(6), 0, ui.sdp(4));
        }

        void add(String label, String sub, Object value) {
            final int index = chips.size();
            TextView chip = ui.text(sub == null ? label : label + "\n" + sub, 12.5f, TEXT, true);
            chip.setGravity(Gravity.CENTER);
            chip.setMinHeight(ui.dp(48));
            chip.setPadding(ui.sdp(6), ui.sdp(7), ui.sdp(6), ui.sdp(7));
            chip.setLineSpacing(ui.sdp(2), 1f);
            chip.setClickable(true);
            chip.setOnClickListener(v -> {
                select(index);
                if (onChange != null)
                    onChange.run();
            });
            LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
            if (index > 0)
                p.leftMargin = ui.sdp(6);
            view.addView(chip, p);
            chips.add(chip);
            values.add(value);
            paint();
        }

        void select(int index) {
            selected = index;
            paint();
        }

        /** Selects the chip with this value; false if none has it. */
        boolean selectValue(Object value) {
            for (int i = 0; i < values.size(); i++) {
                if (values.get(i).equals(value)) {
                    select(i);
                    return true;
                }
            }
            return false;
        }

        Object value() {
            return selected >= 0 && selected < values.size() ? values.get(selected) : null;
        }

        private void paint() {
            for (int i = 0; i < chips.size(); i++) {
                boolean on = i == selected;
                TextView c = chips.get(i);
                c.setBackground(round(on ? 0x2EE8A234 : CARD_RAISED, ui.sdp(8), on ? AMBER : BORDER,
                        Math.max(1, ui.dp(on ? 1.5f : 1f))));
                c.setTextColor(on ? AMBER : TEXT_DIM);
            }
        }
    }

    /** A bar filled to a fraction, with a mark: the streaming budget against the most the game takes. */
    static final class Meter extends View {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final RectF rect = new RectF();
        private float fraction, mark = -1f;

        Meter(Context context) {
            super(context);
        }

        void set(float fraction, float mark) {
            this.fraction = Math.max(0f, Math.min(1f, fraction));
            this.mark = mark;
            invalidate();
        }

        @Override
        protected void onDraw(Canvas canvas) {
            float w = getWidth(), h = getHeight(), r = h * 0.5f;
            rect.set(0, 0, w, h);
            paint.setColor(0xFF232A31);
            canvas.drawRoundRect(rect, r, r, paint);
            rect.set(0, 0, Math.max(h, w * fraction), h);
            paint.setColor(fraction >= 0.99f ? CRIMSON : AMBER);
            canvas.drawRoundRect(rect, r, r, paint);
            if (mark >= 0f && mark <= 1f) {
                paint.setColor(0xFFF2F4F5);
                float x = w * mark;
                canvas.drawRect(x - h * 0.12f, -h * 0.4f, x + h * 0.12f, h * 1.4f, paint);
            }
        }
    }

    static final int TELEGRAM_BLUE = 0xFF26A5E4;
    static final int PILL_FILL = 0xFF14181D;

    /** Telegram's mark, drawn: a #26A5E4 disc with the white paper plane. */
    static final class TelegramIcon extends android.graphics.drawable.Drawable {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final android.graphics.Path plane = new android.graphics.Path();

        @Override
        public void draw(Canvas canvas) {
            android.graphics.Rect b = getBounds();
            float s = Math.min(b.width(), b.height());
            float x0 = b.exactCenterX() - s / 2f, y0 = b.exactCenterY() - s / 2f;
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(TELEGRAM_BLUE);
            canvas.drawCircle(x0 + s / 2f, y0 + s / 2f, s / 2f, paint);
            // the plane on a 24-unit grid: the wing from the left, the nose top right, the tail at the bottom
            float u = s / 24f;
            plane.reset();
            plane.moveTo(x0 + 5.2f * u, y0 + 11.6f * u);
            plane.lineTo(x0 + 17.6f * u, y0 + 6.8f * u);
            plane.lineTo(x0 + 15.5f * u, y0 + 17.4f * u);
            plane.lineTo(x0 + 11.7f * u, y0 + 14.6f * u);
            plane.lineTo(x0 + 9.9f * u, y0 + 16.4f * u);
            plane.lineTo(x0 + 10.1f * u, y0 + 13.4f * u);
            plane.lineTo(x0 + 15.4f * u, y0 + 8.6f * u);
            plane.lineTo(x0 + 8.9f * u, y0 + 12.8f * u);
            plane.close();
            paint.setColor(0xFFFFFFFF);
            canvas.drawPath(plane, paint);
        }

        @Override
        public void setAlpha(int alpha) {
            paint.setAlpha(alpha);
        }

        @Override
        public void setColorFilter(android.graphics.ColorFilter filter) {
            paint.setColorFilter(filter);
        }

        @Override
        public int getOpacity() {
            return android.graphics.PixelFormat.TRANSLUCENT;
        }
    }

    static final int YOUTUBE_RED = 0xFFFF0000;

    /** Phase 7E: YouTube's mark, drawn: a red rounded rectangle with the white play triangle. */
    static final class YoutubeIcon extends android.graphics.drawable.Drawable {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final RectF r = new RectF();
        private final android.graphics.Path play = new android.graphics.Path();

        @Override
        public void draw(Canvas canvas) {
            android.graphics.Rect b = getBounds();
            float s = Math.min(b.width(), b.height());
            float x0 = b.exactCenterX() - s / 2f, y0 = b.exactCenterY() - s / 2f, u = s / 24f;
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(YOUTUBE_RED);
            // the 24-unit grid: a 24 x 17 rounded rectangle, centred
            r.set(x0, y0 + 3.5f * u, x0 + s, y0 + 20.5f * u);
            canvas.drawRoundRect(r, 5f * u, 5f * u, paint);
            play.reset();
            play.moveTo(x0 + 9.6f * u, y0 + 8.2f * u);
            play.lineTo(x0 + 16.4f * u, y0 + 12f * u);
            play.lineTo(x0 + 9.6f * u, y0 + 15.8f * u);
            play.close();
            paint.setColor(0xFFFFFFFF);
            canvas.drawPath(play, paint);
        }

        @Override
        public void setAlpha(int alpha) {
            paint.setAlpha(alpha);
        }

        @Override
        public void setColorFilter(android.graphics.ColorFilter filter) {
            paint.setColorFilter(filter);
        }

        @Override
        public int getOpacity() {
            return android.graphics.PixelFormat.TRANSLUCENT;
        }
    }

    /** Donate: an amber rounded square with a QR's three finder marks and a small heart in the fourth corner. */
    static final class DonateIcon extends android.graphics.drawable.Drawable {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final RectF r = new RectF();
        private final android.graphics.Path heart = new android.graphics.Path();

        @Override
        public void draw(Canvas canvas) {
            android.graphics.Rect b = getBounds();
            float s = Math.min(b.width(), b.height());
            float x0 = b.exactCenterX() - s / 2f, y0 = b.exactCenterY() - s / 2f, u = s / 24f;
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(AMBER);
            r.set(x0, y0, x0 + s, y0 + s);
            canvas.drawRoundRect(r, 5f * u, 5f * u, paint);
            float[][] finders = {{4.5f, 4.5f}, {13.5f, 4.5f}, {4.5f, 13.5f}};
            for (float[] f : finders) {
                paint.setColor(ON_AMBER);
                r.set(x0 + f[0] * u, y0 + f[1] * u, x0 + (f[0] + 6f) * u, y0 + (f[1] + 6f) * u);
                canvas.drawRoundRect(r, 1.2f * u, 1.2f * u, paint);
                paint.setColor(AMBER);
                r.inset(1.4f * u, 1.4f * u);
                canvas.drawRect(r, paint);
                paint.setColor(ON_AMBER);
                r.inset(0.9f * u, 0.9f * u);
                canvas.drawRect(r, paint);
            }
            float cx = x0 + 16.5f * u, cy = y0 + 16.2f * u;
            heart.reset();
            heart.moveTo(cx, cy + 3.6f * u);
            heart.cubicTo(cx - 4.4f * u, cy + 0.6f * u, cx - 3.0f * u, cy - 3.0f * u, cx, cy - 1.0f * u);
            heart.cubicTo(cx + 3.0f * u, cy - 3.0f * u, cx + 4.4f * u, cy + 0.6f * u, cx, cy + 3.6f * u);
            heart.close();
            paint.setColor(CRIMSON);
            canvas.drawPath(heart, paint);
        }

        @Override
        public void setAlpha(int alpha) {
            paint.setAlpha(alpha);
        }

        @Override
        public void setColorFilter(android.graphics.ColorFilter filter) {
            paint.setColorFilter(filter);
        }

        @Override
        public int getOpacity() {
            return android.graphics.PixelFormat.TRANSLUCENT;
        }
    }

    /** A dark secondary pill with a drawn icon and a label: the home bar's Telegram and Donate Me. */
    LinearLayout iconPill(android.graphics.drawable.Drawable icon, String label, int stroke) {
        LinearLayout pill = new LinearLayout(context);
        pill.setOrientation(LinearLayout.HORIZONTAL);
        pill.setGravity(Gravity.CENTER_VERTICAL);
        pill.setPadding(sdp(12), 0, sdp(14), 0);
        pill.setBackground(round(PILL_FILL, sdp(22), stroke, Math.max(1, dp(1))));
        pill.setClickable(true);
        pill.setFocusable(true);
        ImageView image = new ImageView(context);
        image.setImageDrawable(icon);
        pill.addView(image, new LinearLayout.LayoutParams(sdp(20), sdp(20)));
        TextView text = line(label, 12.5f, TEXT, true);
        text.setLetterSpacing(0.04f);
        text.setPadding(sdp(8), 0, 0, 0);
        pill.addView(text, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT));
        return pill;
    }

    /** The same pill with the icon alone (the home bar's YouTube on a narrow screen). */
    LinearLayout iconOnlyPill(android.graphics.drawable.Drawable icon, String description, int stroke) {
        LinearLayout pill = iconPill(icon, "", stroke);
        pill.removeViewAt(1);
        pill.setPadding(sdp(12), 0, sdp(12), 0);
        pill.setContentDescription(description);
        return pill;
    }

    /** An outlined button with a drawn icon, for the ABOUT tab's rows. */
    LinearLayout iconButton(android.graphics.drawable.Drawable icon, String label, int textColor, int stroke) {
        LinearLayout b = iconPill(icon, label, stroke);
        b.setBackground(round(0x00000000, sdp(9), stroke, Math.max(1, dp(1.5f))));
        ((TextView) b.getChildAt(1)).setTextColor(textColor);
        return b;
    }

    /** A line of the folder checklist: a mark (green tick, amber or red cross) and its text. */
    TextView check(String label, int state) {
        String mark = state == 0 ? "✓  " : (state == 1 ? "!  " : "✕  ");
        TextView t = text(mark + label, 12.5f, state == 0 ? 0xFFC9D2D9 : (state == 1 ? AMBER : 0xFFE77A6E), false);
        t.setPadding(0, sdp(3), 0, sdp(3));
        return t;
    }
}
