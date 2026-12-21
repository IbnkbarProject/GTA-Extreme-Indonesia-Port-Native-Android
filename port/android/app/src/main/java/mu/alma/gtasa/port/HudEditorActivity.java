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
    private final String[] draft = new String[PS_MINIGAME+1];
    private TextView rhythm;
    private HorizontalScrollView subScroll;
    private int lastContext=-1;
    private final TextView[] contexts = new TextView[4], sizes = new TextView[4];
    private SharedPreferences preferences;
    private boolean mobile, buttons, androidHud, keyboard, toolbar;
    private float scale;
    private int current;
    // v1.1.0 (56) P08: a sub-context (NativeControls.SUB_CONTEXTS) shown over its play context, or -1; the contextual
    // buttons' places per play context (NativeControls.overrideKey), saved with SIMPAN like the layouts
    static final String SUB_NOTE = "Tombol konteks hanya di separuh kanan, bebas dari tombol lain dan HUD";
    private int sub = -1;
    private final String[] nativeDraft = new String[4];
    private TextView[] subChips = new TextView[0];
    private Preview preview;
    private TouchIconAtlas atlas;
    // v1.1.0 (56) P08: BENTUK MINIMAP as the game will draw it (GateActivity: RadarShapeSetting.preview)
    private String radarShape = RadarShapeSetting.ROUND;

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
        radarShape = RadarShapeSetting.normalize(getIntent().getStringExtra("radar_shape"));
        if (RadarShapeSetting.AUTO.equals(radarShape)) radarShape = RadarShapeSetting.ROUND;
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
        if (mobile) {
            // v1.1.0 (56) P08: the moments' contextual buttons (jetpack, parachute, sniper ...), each over its context
            subScroll = new HorizontalScrollView(this);
            LinearLayout subBar = new LinearLayout(this);
            subBar.setGravity(Gravity.CENTER);
            subScroll.addView(subBar);
            subScroll.setFillViewport(true);
            root.addView(subScroll, new LinearLayout.LayoutParams(-1,-2));
            for (int i=0; i<4; i++) nativeDraft[i] = preferences.getString(NativeControls.overrideKey(i),"");
            subChips = new TextView[NativeControls.SUB_CONTEXTS.length];
            for (int i=0; i<subChips.length; i++) {
                int index = i;
                subChips[i] = chip(subBar, NativeControls.SUB_CONTEXTS[i].label, v -> {
                    sub = index;
                    current = NativeControls.SUB_CONTEXTS[index].context;
                    preview.load();
                });
            }
        }
        for (int i=0; i<4; i++) {
            int index = i;
            draft[i] = preferences.getString(key(mobile,i),!mobile && driving(i) ? draft[FOOT] : "");
            contexts[i] = chip(bar, mobile ? CONTEXTS[i] : "PS · "+CONTEXTS[i], v -> {
                current = index;
                sub = -1;
                preview.load();
            });
        }
        draft[PS_MINIGAME] = preferences.getString(key(mobile,PS_MINIGAME),"");
        rhythm = chip(bar,"Lowrider", v -> {
            current = PS_MINIGAME;
            sub = -1;
            preview.load();
        });
        for (int i=0; i<SIZES.length; i++) {
            float factor = SIZES[i];
            sizes[i] = chip(bar, factor+"x", v -> preview.size(factor));
        }
        // v1.0.3: RESET takes this context's saved layout away now (prefs and hud_layout.ini); the floating shortcuts
        // and the panels' places stay
        chip(bar, "RESET", v -> {
            if (sub >= 0) {
                // v1.1.0 (56) P08: this moment's contextual buttons back to their automatic places
                int mask = NativeControls.SUB_CONTEXTS[sub].mask();
                for (int a=0; a<NativeControls.SLOTS.length; a++)
                    if ((mask & (1<<a)) != 0)
                        nativeDraft[current] = NativeControls.withPlace(nativeDraft[current], NativeControls.SLOTS[a], 0, 0, 0);
                if (nativeDraft[current].isEmpty()) preferences.edit().remove(NativeControls.overrideKey(current)).commit();
                else preferences.edit().putString(NativeControls.overrideKey(current), nativeDraft[current]).commit();
                HudBackup.save(this);
                preview.load();
                return;
            }
            draft[current]="";
            if (!mobile && driving(current)) preferences.edit().putString(key(false,current),"").commit();
            else preferences.edit().remove(key(mobile,current)).commit();
            HudBackup.save(this);
            preview.load();
        });
        chip(bar, "BATAL", v -> finish());
        chip(bar, "SIMPAN", v -> {
            SharedPreferences.Editor editor = preferences.edit();
            for (int i=0; i<draft.length; i++) {
                if (draft[i]==null) continue;
                if (draft[i].isEmpty() && (mobile || !driving(i))) editor.remove(key(mobile,i));
                else editor.putString(key(mobile,i),draft[i]);
            }
            for (int i=0; i<nativeDraft.length; i++) {
                if (nativeDraft[i]==null) continue;
                if (nativeDraft[i].isEmpty()) editor.remove(NativeControls.overrideKey(i));
                else editor.putString(NativeControls.overrideKey(i),nativeDraft[i]);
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

    private void mark(TextView tab, boolean active) {
        if (tab.isSelected()==active && tab.getTag()!=null) return;
        tab.setTag(Boolean.TRUE);
        tab.setSelected(active);
        tab.setTextColor(active ? 0xff15100a : 0xffe2e8ef);
        int d=Math.round(getResources().getDisplayMetrics().density*4);
        tab.setBackground(LauncherUi.round(active ? 0xffffb744 : 0xff1c2430,2*d,
                active ? 0xffffca76 : 0xff36404a,1));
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
        private List<Slot> extra = new java.util.ArrayList<Slot>();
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
            slots = current == PS_MINIGAME ? HudLayoutManager.lowrider(w,h,scale,androidHud,draft[current])
                    : HudLayoutManager.layout(current,w,h,scale,androidHud,mobile,buttons,draft[current]);
            String saved = sub >= 0 ? nativeDraft[current] : "";
            extra = sub >= 0 ? NativeControls.compose(NativeControls.SUB_CONTEXTS[sub].snapshot(), mobile, current,
                    false, slots, zones(androidHud,w,h), w, h, scale, 0, 0, saved)
                    : new java.util.ArrayList<Slot>();
            selected = null;
            dragging = false;
            refresh();
        }
        void refresh() {
            mark(rhythm,current==PS_MINIGAME);
            for (int i=0; i<subChips.length; i++) {
                subChips[i].setVisibility(NativeControls.SUB_CONTEXTS[i].context==current ? VISIBLE : GONE);
                mark(subChips[i],i==sub);
            }
            if (subScroll!=null && lastContext!=current) {
                subScroll.setVisibility(current==PS_MINIGAME ? GONE : VISIBLE);
                subScroll.scrollTo(0,0);
            }
            lastContext=current;
            for (int i=0; i<4; i++) {
                if (contexts[i]!=null) mark(contexts[i],i==current);
                mark(sizes[i],selected!=null && SIZES[i]==selected.factor);
            }
            invalidate();
        }
        boolean accept() {
            if (sub >= 0) {
                // v1.1.0 (56) P08: a contextual button: where it may be in play (NativeControls.fits), else back
                if (NativeControls.fits(selected,slots,extra,zones(androidHud,w,h),w,h,0,0)) {
                    nativeDraft[current] = NativeControls.withPlace(nativeDraft[current],selected.id,
                            selected.x/w,selected.y/h,selected.factor);
                    return true;
                }
                Toast.makeText(getContext(),SUB_NOTE,Toast.LENGTH_SHORT).show();
                return false;
            }
            if (valid(selected,slots,w,h,androidHud) && (current!=PS_MINIGAME || !coversBeat(selected,w,h))) {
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
                    for (Slot s : sub >= 0 ? extra : slots)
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
            Zone[] reserved=zones(androidHud,w,h);
            if (driving(current)) reserved=withGauge(reserved);
            for (Zone zone : reserved) {
                paint.setPathEffect(dash);
                paint.setStyle(Paint.Style.STROKE);
                canvas.drawRect(zone.left*w,zone.top*h,zone.right*w,zone.bottom*h,paint);
                paint.setPathEffect(null);
                paint.setStyle(Paint.Style.FILL);
                canvas.drawText(zone.label,(zone.left+zone.right)*w/2,(zone.top+zone.bottom)*h/2,paint);
            }
            // v1.1.0 (56) P08: the minimap's shape inside its zone (the zone stays the conservative box round it)
            float[] box = radarBox(androidHud, w, h);
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(Math.max(1f, (RadarShapeSetting.SQUARE.equals(radarShape) ? 2f : 6f)*h/720f));
            paint.setColor(0xffe8a234);
            if (RadarShapeSetting.SQUARE.equals(radarShape))
                canvas.drawRect(box[0],box[1],box[2],box[3],paint);
            else
                canvas.drawOval(box[0],box[1],box[2],box[3],paint);
            paint.setStyle(Paint.Style.FILL);
            // v1.1.0 (56) P08: in a sub-context the context's own buttons are dimmed (not movable here)
            float dim = sub >= 0 ? .35f : 1f;
            for (Slot s : extra) {
                int ring=s==selected ? 0xffffb745 : 0xffe8a234;
                if (!atlas.draw(canvas,sprite(current,s.id,false),s.x,s.y,s.r,1,ring))
                    TouchIcons.glass(canvas,paint,s.x,s.y,s.r,h/400f,1,ring);
            }
            if (sub >= 0) {
                paint.setStyle(Paint.Style.FILL);
                paint.setTextSize(.03f*h);
                paint.setColor(0xffffb745);
                canvas.drawText("TOMBOL KONTEKS: "+NativeControls.SUB_CONTEXTS[sub].label+" (geser tombol oranye)",w/2,.06f*h,paint);
            }
            for (Slot s : slots) {
                if (!dockShown(s.id,toolbar,toolbar,keyboard)) continue;
                int ring=s==selected ? 0xffffb745 : 0;
                if (mobile && atlas.draw(canvas,sprite(current,s.id,false),s.x,s.y,s.r,dim,ring)) {
                    // Phase 7G: in play these two show only when usable (a vehicle in reach, the phone ringing)
                    if (current==FOOT && (MOBILE_ENTER.equals(s.id) || MOBILE_PHONE.equals(s.id))) {
                        note(canvas,s,MOBILE_ENTER.equals(s.id) ? "dekat mobil" : "saat telepon");
                    }
                    continue;
                }
                float dp=h/400f;
                TouchIcons.glass(canvas,paint,s.x,s.y,s.r,dp,dim,ring);
                if (STICK.equals(s.id)) {
                    TouchIcons.glass(canvas,paint,s.x,s.y,s.r*.43f,dp,1,0);
                    continue;
                }
                TouchControlsView.Control c=TouchControlsView.binding(s.id);
                if (c==null) continue;
                if (c.icon!=0) {
                    canvas.save();
                    canvas.rotate(diagonalDegrees(s.id),s.x,s.y);
                    TouchIcons.drawOutlined(canvas,paint,c.icon,s.x,s.y,s.r*.5f,dp,1,Color.WHITE);
                    canvas.restore();
                }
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
