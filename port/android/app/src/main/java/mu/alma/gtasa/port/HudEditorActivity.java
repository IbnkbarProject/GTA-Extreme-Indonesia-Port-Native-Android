package mu.alma.gtasa.port;

import android.app.Activity;
import android.content.SharedPreferences;
import android.graphics.*;
import android.os.Bundle;
import android.view.*;
import android.widget.*;
import java.util.List;
import static mu.alma.gtasa.port.HudLayoutManager.*;

/** A local draft per context. The preview preserves the game surface aspect ratio. */
public final class HudEditorActivity extends Activity {
    private static final String[] CONTEXTS = {"Jalan Kaki", "Kendaraan", "Sepeda", "Pesawat"};
    private static final float[] SIZES = {.75f, 1f, 1.25f, 1.5f};
    // v1.0.0 (v44): the stick floats under the thumb in play, so the editor sizes it but doesn't move it
    static final String STICK_NOTE = "Analog kiri otomatis melayang di sisi kiri layar";
    static final String STICK_LABEL = "melayang (sisi kiri)";
    private final String[] draft = new String[4];
    private final TextView[] contexts = new TextView[4], sizes = new TextView[4];
    private SharedPreferences preferences;
    private boolean mobile, buttons, androidHud, keyboard, toolbar;
    private float scale;
    private int current;
    private Preview preview;
    private TouchIconAtlas atlas;

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().getDecorView().setSystemUiVisibility(5894);
        preferences = getSharedPreferences(LauncherSettings.PREFS, MODE_PRIVATE);
        // v1.0.3: the layouts back from <gameDir>/user/hud_layout.ini if an update wiped them; the radar's zone at
        // the Ukuran Peta the game will draw
        HudBackup.sync(this);
        HudLayoutManager.setRadarScale(RadarScale.factor(
                preferences.getInt(RadarScale.KEY, RadarScale.DEFAULT_PERCENT)));
        mobile = getIntent().getBooleanExtra("mobile",true);
        buttons = getIntent().getBooleanExtra("buttons",false);
        androidHud = getIntent().getBooleanExtra("android",false);
        keyboard = getIntent().getBooleanExtra("keyboard",true);
        toolbar = getIntent().getBooleanExtra("toolbar",true);
        scale = getIntent().getFloatExtra("scale",1f);
        if (mobile) atlas = new TouchIconAtlas(this);
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(0xff080b0f);
        preview = new Preview();
        root.addView(preview, new LinearLayout.LayoutParams(-1,0,1));
        HorizontalScrollView scroll = new HorizontalScrollView(this);
        LinearLayout bar = new LinearLayout(this);
        bar.setGravity(Gravity.CENTER);
        scroll.addView(bar);
        scroll.setFillViewport(true);
        root.addView(scroll, new LinearLayout.LayoutParams(-1,-2));
        for (int i=0; i<(mobile ? 4 : 1); i++) {
            int index = i;
            draft[i] = preferences.getString(key(mobile,i),"");
            contexts[i] = chip(bar, mobile ? CONTEXTS[i] : "PS Pad", v -> {
                current = index;
                preview.load();
            });
        }
        for (int i=0; i<SIZES.length; i++) {
            float factor = SIZES[i];
            sizes[i] = chip(bar, factor+"x", v -> preview.size(factor));
        }
        // v1.0.3: RESET takes this context's saved layout away now (prefs and hud_layout.ini); the floating shortcuts
        // and the panels' places stay
        chip(bar, "RESET", v -> {
            draft[current]="";
            preferences.edit().remove(key(mobile,current)).commit();
            HudBackup.save(this);
            preview.load();
        });
        chip(bar, "BATAL", v -> finish());
        chip(bar, "SIMPAN", v -> {
            SharedPreferences.Editor editor = preferences.edit();
            for (int i=0; i<draft.length; i++) {
                if (draft[i]==null) continue;
                if (draft[i].isEmpty()) editor.remove(key(mobile,i));
                else editor.putString(key(mobile,i),draft[i]);
            }
            if (editor.commit()) {
                // v1.0.3: and in <gameDir>/user/hud_layout.ini, which an update or a reinstall keeps
                boolean backed = HudBackup.save(this);
                Toast.makeText(this, backed ? "Tersimpan (aman saat update)"
                        : "Tersimpan (hud_layout.ini tidak bisa ditulis)", Toast.LENGTH_SHORT).show();
                finish();
            }
            else Toast.makeText(this,"Gagal menyimpan tata letak",Toast.LENGTH_SHORT).show();
        }).setTextColor(0xffffbe53);
        setContentView(root);
    }

    private TextView chip(LinearLayout bar, String label, View.OnClickListener click) {
        TextView text = new TextView(this);
        int d = Math.round(getResources().getDisplayMetrics().density * 4);
        text.setText(label);
        text.setTextSize(11);
        text.setTypeface(Typeface.DEFAULT_BOLD);
        text.setTextColor(0xffeef2fa);
        text.setPadding(2*d,3*d,2*d,3*d);
        text.setBackground(LauncherUi.round(0xff1c2430,2*d,0xff36404a,1));
        text.setOnClickListener(click);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-2,-2);
        lp.setMargins(d/2,d,d/2,d);
        bar.addView(text,lp);
        return text;
    }

    private final class Preview extends View {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final DashPathEffect dash = new DashPathEffect(new float[]{12,9},0);
        private List<Slot> slots;
        private Slot selected;
        private float w,h,ratio,offset,originalX,originalY,grabX,grabY;
        private boolean dragging;

        Preview() { super(HudEditorActivity.this); }
        @Override protected void onSizeChanged(int width,int height,int oldW,int oldH) {
            w = width;
            h = getRootView().getHeight();
            ratio = height/h;
            offset = (width-w*ratio)/2;
            load();
        }
        void load() {
            if (w<=0 || h<=0) return;
            slots = HudLayoutManager.layout(current,w,h,scale,androidHud,mobile,buttons,draft[current]);
            selected = null;
            dragging = false;
            refresh();
        }
        void refresh() {
            for (int i=0; i<4; i++) {
                if (contexts[i]!=null) contexts[i].setTextColor(i==current ? 0xffffbf57 : Color.WHITE);
                sizes[i].setTextColor(selected!=null && SIZES[i]==selected.factor ? 0xffffbf57 : 0xffc3cedb);
            }
            invalidate();
        }
        boolean accept() {
            if (valid(selected,slots,w,h,androidHud)) {
                draft[current]=csv(slots,w,h);
                return true;
            }
            Toast.makeText(getContext(),"Area HUD atau tombol lain terhalang",Toast.LENGTH_SHORT).show();
            return false;
        }
        void size(float factor) {
            if (selected==null) return;
            float old=selected.factor;
            resize(selected,factor);
            if (!accept()) resize(selected,old);
            refresh();
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            float x=(e.getX()-offset)/ratio, y=e.getY()/ratio;
            switch(e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    selected=null;
                    for (Slot s : slots)
                        if (dockShown(s.id,toolbar,toolbar,keyboard) && Math.hypot(x-s.x,y-s.y)<=s.r) {
                            selected=s;
                            originalX=s.x; originalY=s.y;
                            grabX=x-s.x; grabY=y-s.y;
                            // v1.0.0 (v44): the stick is selected for its size only
                            dragging=movable(s.id);
                            if (!dragging)
                                Toast.makeText(getContext(),STICK_NOTE,Toast.LENGTH_SHORT).show();
                            break;
                        }
                    break;
                case MotionEvent.ACTION_MOVE:
                    if (dragging) move(selected,x-grabX,y-grabY,w,h);
                    break;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    if (dragging && (e.getActionMasked()==MotionEvent.ACTION_CANCEL || !accept()))
                        move(selected,originalX,originalY,w,h);
                    dragging=false;
                    break;
            }
            refresh();
            return true;
        }
        @Override protected void onDraw(Canvas canvas) {
            if (slots==null) return;
            canvas.save();
            canvas.translate(offset,0);
            canvas.scale(ratio,ratio);
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(0xff131b24);
            canvas.drawRect(0,0,w,h,paint);
            paint.setTextAlign(Paint.Align.CENTER);
            paint.setTextSize(.023f*h);
            paint.setStrokeWidth(2);
            paint.setColor(0xff89a3b5);
            for (Zone zone : zones(androidHud, w, h)) {
                paint.setPathEffect(dash);
                paint.setStyle(Paint.Style.STROKE);
                canvas.drawRect(zone.left*w,zone.top*h,zone.right*w,zone.bottom*h,paint);
                paint.setPathEffect(null);
                paint.setStyle(Paint.Style.FILL);
                canvas.drawText(zone.label,(zone.left+zone.right)*w/2,(zone.top+zone.bottom)*h/2,paint);
            }
            for (Slot s : slots) {
                if (!dockShown(s.id,toolbar,toolbar,keyboard)) continue;
                int ring=s==selected ? 0xffffb745 : 0;
                if (mobile && atlas.draw(canvas,sprite(current,s.id,false),s.x,s.y,s.r,1,ring)) {
                    // Phase 7G: in play these two show only when usable (a vehicle in reach, the phone ringing)
                    if (current==FOOT && (MOBILE_ENTER.equals(s.id) || MOBILE_PHONE.equals(s.id))) {
                        note(canvas,s,MOBILE_ENTER.equals(s.id) ? "dekat mobil" : "saat telepon");
                    }
                    continue;
                }
                float dp=h/400f;
                TouchIcons.glass(canvas,paint,s.x,s.y,s.r,dp,1,ring);
                if (STICK.equals(s.id)) {
                    TouchIcons.glass(canvas,paint,s.x,s.y,s.r*.43f,dp,1,0);
                    continue;
                }
                TouchControlsView.Control c=TouchControlsView.binding(s.id);
                if (c==null) continue;
                if (c.icon!=0) TouchIcons.drawOutlined(canvas,paint,c.icon,s.x,s.y,s.r*.5f,dp,1,Color.WHITE);
                else if (c.label!=null) {
                    paint.setStyle(Paint.Style.FILL);
                    paint.setTextSize(s.r*.75f);
                    paint.setColor(Color.WHITE);
                    canvas.drawText(c.label,s.x,s.y+s.r*.25f,paint);
                }
            }
            // v1.0.0 (v44): the stick's note, as the two above ("dekat mobil", "saat telepon")
            for (Slot s : slots)
                if (STICK.equals(s.id) && dockShown(s.id,toolbar,toolbar,keyboard)) note(canvas,s,STICK_LABEL);
            canvas.restore();
        }
        /** A small note under a slot, in the editor's amber. */
        private void note(Canvas canvas, Slot s, String text) {
            paint.setStyle(Paint.Style.FILL);
            paint.setTextSize(Math.max(.018f*h, s.r*.34f));
            paint.setColor(0xffffb745);
            canvas.drawText(text,s.x,s.y+s.r*1.42f,paint);
        }
    }
}
