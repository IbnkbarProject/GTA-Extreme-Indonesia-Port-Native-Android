package mu.alma.gtasa.port;

import android.app.Dialog;
import android.graphics.*;
import android.graphics.drawable.ColorDrawable;
import android.graphics.drawable.GradientDrawable;
import android.text.*;
import android.view.*;
import android.widget.*;
import java.io.File;
import java.util.*;
import static mu.alma.gtasa.port.GtaMenu.*;

/** Native world tools. All changes are queued on the game thread, even without CLEO scripts. */
final class WorldPicker {
    private final GameActivity activity;
    private final Dialog dialog;
    private final LinearLayout root;
    private final float density;
    private final int width, height;
    private final int[] clock = {12, 0};
    private final TextView[] digits = new TextView[2];

    WorldPicker(GameActivity a, int kind) {
        activity = a;
        android.util.DisplayMetrics screen = a.getResources().getDisplayMetrics();
        density = screen.density;
        width = Math.min(dp(532), (int)(screen.widthPixels * .92f));
        height = Math.min(dp(368), (int)(screen.heightPixels * .89f));
        dialog = new Dialog(a, android.R.style.Theme_Material_Dialog_NoActionBar);
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
        root = column();
        root.setBackground(fill(0xF010151D, 18, 0x40FFFFFF));
        root.setPadding(dp(16), dp(6), dp(16), dp(14));
        LinearLayout head = row();
        head.addView(text("CLEO   /   DUNIA", 12, GOLD), wrap());
        String title = kind == SKIN ? "Ganti skin" : kind == WEATHER ? "Ganti cuaca" : "Atur waktu";
        head.addView(text(title, 19, WHITE), weight(44));
        head.addView(button("×", 22, false, dialog::dismiss), new LinearLayout.LayoutParams(dp(44),dp(38)));
        root.addView(head);
        if (kind == SKIN) skins();
        else {
            ScrollView scroll = new ScrollView(a);
            LinearLayout content = column();
            if (kind == WEATHER) weather(content); else time(content);
            scroll.addView(content);
            root.addView(scroll, new LinearLayout.LayoutParams(-1,-2));
        }
        dialog.setContentView(root);
    }

    Dialog show(Runnable closed) {
        dialog.setOnDismissListener(d -> closed.run());
        Window window = dialog.getWindow();
        window.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
        window.setDimAmount(.16f);
        window.addFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
        window.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN
                | WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
        window.setGravity(Gravity.CENTER);
        dialog.show();
        window.setLayout(width, Math.min(height, root.getChildAt(1) instanceof ScrollView ? dp(290) : height));
        dialog.setCanceledOnTouchOutside(true);
        return dialog;
    }

    private int dp(int value) { return Math.round(value * density); }
    private GradientDrawable fill(int color, int radius, int stroke) {
        GradientDrawable g = new GradientDrawable();
        g.setColor(color);
        g.setCornerRadius(dp(radius));
        g.setStroke(Math.max(1,dp(1)),stroke);
        return g;
    }
    private LinearLayout row() {
        LinearLayout box = new LinearLayout(activity);
        box.setGravity(Gravity.CENTER_VERTICAL);
        return box;
    }
    private LinearLayout column() {
        LinearLayout box = row();
        box.setOrientation(LinearLayout.VERTICAL);
        box.setGravity(Gravity.TOP);
        return box;
    }
    private LinearLayout.LayoutParams wrap() { return new LinearLayout.LayoutParams(-2,-2); }
    private LinearLayout.LayoutParams weight(int h) {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(0,dp(h),1f);
        p.setMargins(dp(3),dp(3),dp(3),dp(3));
        return p;
    }
    private TextView text(String label,int size,int color) {
        TextView t = new TextView(activity);
        t.setText(label);
        t.setTextColor(color);
        t.setTextSize(size);
        t.setTypeface(Typeface.create("sans-serif-medium",Typeface.NORMAL));
        t.setGravity(Gravity.CENTER);
        t.setSingleLine();
        t.setEllipsize(TextUtils.TruncateAt.END);
        return t;
    }
    private TextView button(String label,int size,boolean primary,Runnable click) {
        TextView t = text(label,size,primary ? OFF_TEXT : WHITE);
        android.graphics.drawable.StateListDrawable states = new android.graphics.drawable.StateListDrawable();
        states.addState(new int[]{android.R.attr.state_pressed},fill(primary ? 0xFFFFCB6A : PRESSED,10,GOLD));
        states.addState(new int[]{},fill(primary ? GOLD : 0xFF202833,10,0x20FFFFFF));
        t.setBackground(states);
        t.setOnClickListener(v -> click.run());
        return t;
    }
    private void apply(int option,int value) {
        GameActivity.nativeGameOption(option,value);
        dialog.dismiss();
    }

    private void skins() {
        java.util.TreeMap<Integer,String> models = new java.util.TreeMap<>();
        models.put(0,"CJ");
        // Prefer installed definitions. A bare numeric picker is only for data without an IDE list.
        LaunchConfiguration launch = LaunchConfiguration.current();
        if (launch != null) {
            for (String name : new String[]{"data/peds.ide","data/PEDS.IDE","DATA/PEDS.IDE"}) {
                File file = new File(launch.gameDir,name);
                if (!file.isFile() || file.length()>512*1024) continue;
                try (java.io.BufferedReader reader = new java.io.BufferedReader(new java.io.FileReader(file))) {
                    String line;
                    while ((line=reader.readLine())!=null) {
                        int comma = line.indexOf(','), end = line.indexOf(',',comma+1);
                        if (comma<1 || end<=comma+1) continue;
                        try {
                            int id=Integer.parseInt(line.substring(0,comma).trim());
                            if (id>=7 && id<=311)
                                models.put(id,line.substring(comma+1,end).trim());
                        } catch (NumberFormatException ignored) {}
                    }
                    break;
                } catch (java.io.IOException ignored) {}
            }
        }
        if (models.size()==1)
            for (int i=7;i<=311;i++) models.put(i,"Ped " + i);

        LinearLayout tools = row();
        EditText query = new EditText(activity);
        query.setTextSize(15);
        query.setHint("Cari nama atau ID skin");
        query.setTextColor(WHITE);
        query.setHintTextColor(0xFFB6BFCA);
        query.setSingleLine();
        query.setPadding(dp(12),0,dp(8),0);
        query.setBackground(fill(0xFF0B1017,10,0x40FFFFFF));
        query.setImeOptions(android.view.inputmethod.EditorInfo.IME_ACTION_DONE
                | android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        tools.addView(query, weight(42));
        tools.addView(button("Kembali ke CJ",14,true,() -> apply(4,0)),
                new LinearLayout.LayoutParams(dp(125),dp(42)));
        root.addView(tools);
        root.addView(text("Pilih skin saat berjalan kaki di luar misi",12,0xFFC0C9D3),
                new LinearLayout.LayoutParams(-1,dp(26)));
        GridView grid = new GridView(activity);
        grid.setNumColumns(width >= dp(400) ? 3 : 2);
        grid.setHorizontalSpacing(dp(6));
        grid.setVerticalSpacing(dp(6));
        grid.setSelector(new ColorDrawable(Color.TRANSPARENT));
        List<Integer> shown = new ArrayList<>(models.keySet());
        Map<Integer,String> search = new HashMap<>();
        for (Map.Entry<Integer,String> e:models.entrySet())
            search.put(e.getKey(),String.format(Locale.ROOT,"%03d %s",e.getKey(),e.getValue()).toLowerCase(Locale.ROOT));
        BaseAdapter adapter = new BaseAdapter() {
            public int getCount() { return shown.size(); }
            public Integer getItem(int i) { return shown.get(i); }
            public long getItemId(int i) { return getItem(i); }
            public View getView(int i, View old, ViewGroup parent) {
                LinearLayout cell = (LinearLayout) old;
                if (cell == null) {
                    cell = row();
                    cell.setLayoutParams(new AbsListView.LayoutParams(-1,dp(48)));
                    cell.setBackground(fill(0xFF202833,10,0x20FFFFFF));
                    cell.addView(text("",12,GOLD), new LinearLayout.LayoutParams(dp(42),-1));
                    TextView name = text("",15,WHITE);
                    name.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
                    cell.addView(name,weight(42));
                }
                int id = getItem(i);
                ((TextView)cell.getChildAt(0)).setText(String.format(Locale.ROOT,"%03d",id));
                ((TextView)cell.getChildAt(1)).setText(models.get(id));
                return cell;
            }
        };
        grid.setAdapter(adapter);
        grid.setOnItemClickListener((v,cell,i,id) -> apply(4,(int)id));
        root.addView(grid,new LinearLayout.LayoutParams(-1,0,1));
        TextView empty = text("Skin tidak ditemukan",15,GREY);
        root.addView(empty,new LinearLayout.LayoutParams(-1,0,1));
        grid.setEmptyView(empty);
        query.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s,int start,int count,int after) {}
            public void onTextChanged(CharSequence s,int start,int before,int count) {}
            public void afterTextChanged(Editable s) {
                String key = s.toString().trim().toLowerCase(Locale.ROOT);
                shown.clear();
                for (Map.Entry<Integer,String> e:models.entrySet())
                    if (search.get(e.getKey()).contains(key))
                        shown.add(e.getKey());
                adapter.notifyDataSetChanged();
                grid.setSelection(0);
            }
        });
    }

    private void weather(LinearLayout content) {
        String[] names = {"Sangat cerah","Cerah","Berawan","Hujan","Kabut","Badai pasir"};
        int[] values = {1,2,5,9,10,20};
        int[] colors = {0xFFFFBF43,0xFFFFDC89,0xFFD5E4EE,0xFF7DBFFF,0xFFA5B4C7,0xFFE2A575};
        for(int i=0;i<6;i+=2) {
            LinearLayout line = row();
            for(int k=i;k<i+2;k++) {
                final int index=k;
                TextView t = button(names[k],15,false,() -> apply(2,values[index]));
                t.setCompoundDrawables(new WeatherIcon(k,colors[k]),null,null,null);
                t.setPadding(dp(14),0,dp(10),0);
                line.addView(t,weight(48));
            }
            content.addView(line);
        }
        content.addView(button("Otomatis  ·  Ikuti cuaca game",15,true,() -> apply(2,0)),
                new LinearLayout.LayoutParams(-1,dp(44)));
    }

    private final class WeatherIcon extends android.graphics.drawable.Drawable {
        final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        final int type;
        WeatherIcon(int type,int color) {
            this.type=type;
            p.setColor(color);
            p.setStrokeCap(Paint.Cap.ROUND);
            p.setStrokeWidth(1.8f);
            setBounds(0,0,dp(26),dp(26));
        }
        @Override public void draw(Canvas c) {
            c.save();
            c.translate(getBounds().left,getBounds().top);
            c.scale(density,density);
            if(type<=1) {
                c.drawCircle(13,13,type==0 ? 6 : 5,p);
                for(int i=0;i<8;i++){
                    c.drawLine(13,2,13,5,p);
                    c.rotate(45,13,13);
                }
            } else if(type<=3) {
                c.drawCircle(7,12,5,p);
                c.drawCircle(13,9,6,p);
                c.drawCircle(19,12,5,p);
                c.drawRect(7,11,19,17,p);
                if(type==3) for(int i=8;i<=20;i+=6) c.drawLine(i,20,i-2,23,p);
            } else {
                for(int i=0;i<4;i++) c.drawLine(3+(i%2)*4,6+5*i,19+(i%2)*4,6+5*i,p);
                if(type==5) {c.drawCircle(23,6,1.3f,p); c.drawCircle(3,21,1.3f,p);}
            }
            c.restore();
        }
        @Override public int getOpacity(){return PixelFormat.TRANSLUCENT;}
        @Override public void setAlpha(int a){p.setAlpha(a);}
        @Override public void setColorFilter(ColorFilter f){p.setColorFilter(f);}
    }

    private void time(LinearLayout content) {
        LinearLayout steps = row();
        for(int i=0;i<2;i++) {
            final int n=i;
            LinearLayout part = column();
            part.addView(text(i==0 ? "JAM" : "MENIT",12,GOLD));
            LinearLayout controls = row();
            controls.addView(button("−",23,false,() -> tick(n,-1)),weight(46));
            digits[i] = text("",34,WHITE);
            controls.addView(digits[i],new LinearLayout.LayoutParams(dp(68),dp(64)));
            controls.addView(button("+",23,false,() -> tick(n,1)),weight(46));
            part.addView(controls);
            steps.addView(part,weight(92));
        }
        content.addView(steps);
        LinearLayout presets = row();
        String[] names = {"Pagi","Siang","Sore","Malam"};
        for(int i=0;i<4;i++) {
            final int h=new int[]{6,12,17,22}[i];
            presets.addView(button(names[i],14,false,() -> setTime(h)),weight(42));
        }
        content.addView(presets);
        setTime(12);
        content.addView(button("Terapkan waktu",16,true,() -> apply(3,clock[0]*60+clock[1])),
                new LinearLayout.LayoutParams(-1,dp(46)));
    }
    private void setTime(int hour) {
        clock[0]=hour;
        clock[1]=0;
        tick(0,0);
        tick(1,0);
    }
    private void tick(int i,int delta) {
        int limit = i==0 ? 24 : 60;
        clock[i]=(clock[i]+delta+limit)%limit;
        digits[i].setText(String.format(Locale.ROOT,"%02d",clock[i]));
    }
}
