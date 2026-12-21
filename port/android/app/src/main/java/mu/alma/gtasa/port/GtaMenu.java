package mu.alma.gtasa.port;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;

/**
 * The CHEAT and CLEO menus, drawn on the overlay the way GTA San Andreas and GTA IND draw their
 * own: a black translucent panel on the left, a gold title, tabs, one column of rows with a
 * highlight bar, and on the right of a row its key and a tag (AKTIF, PACK OFF, 1-TAP). A tab can
 * also be a grid of keys held while touched (the CLEO menu's Tombol).
 *
 * While it is open the menu owns every finger on the screen, inside the panel or not, so nothing
 * reaches the stick, the camera or a pad button under it. Only Canvas, Paint and RectF are used,
 * so the layout, hit tests and scrolling run on a desktop with stub classes.
 */
final class GtaMenu {

    /** What the rows do; TouchControlsView passes it to the game. */
    interface Host {
        /** A row was tapped (and its pack, if any, is on). */
        void run(Item item);

        /** A key of a grid tab goes down or up; a latch key stays down until tapped again. */
        void hold(Item item, boolean down);

        /** A row whose ModLoader pack is off was tapped. */
        void packOff(Item item);

        /** The menu closed: everything it held has been let go. */
        void closed();

        /** v1.0.0: the header was dragged (or reset): the menu's place is to be saved. */
        default void placementChanged(GtaMenu menu) {
        }

        /** v1.0.0: the header's gear (PENGATURAN LAUNCHER), on the menus that show it. */
        default void openSettings() {
        }
    }

    // what a row is
    static final int CHEAT = 0, KEYS = 1, PADS = 2, TYPE_CODE = 3, HOLD = 4, LATCH = 5, HEADING = 6;
    /** v1.0.0: a switch row with its own AKTIF / MATI badge (Madara Loncat Tinggi). */
    static final int TOGGLE = 7;
    /** v1.1.0 (56) P03: "[+]": the floating-shortcut dialog, filled with the row above (word: the keys, as typed). */
    static final int ADD_SHORTCUT = 8;
    /** v1.1.0 (56) P10: a native adapter's command (word: the number, cacmods_policy.h Command). */
    static final int ADAPTER = 9;
    private static final int SCRIPT_PAGE = 10;
    static final int SKIN = 11, WEATHER = 12, TIME = 13;
    static final String ADAPTER_TAB = "Cacmods";

    // the look (Phase 7E): a compact dark card with a hairline rim, GTA SA's gold as the amber accent, and greys
    static final int PANEL = 0xE610141A;
    static final int BORDER = 0xFF262D35;
    static final int DIVIDER = 0x14FFFFFF;
    static final int GOLD = 0xFFE8A838;
    static final int WHITE = 0xFFF2F2F2;
    static final int GREY = 0xFF9A9FA4;
    static final int DIM = 0xFF5C6166;
    static final int HIGHLIGHT = 0x2EE8A838;
    static final int PRESSED = 0x5CE8A838;
    static final int ACTIVE_TEXT = 0xFF9BD59B, ACTIVE_FILL = 0x3348A060;
    static final int OFF_TEXT = 0xFF1A1206, OFF_FILL = 0xFFE8A838;

    static final class Item {
        final String label, upper;
        final int kind;
        int[] keys = new int[0];
        int[] pads = new int[0];
        String word;      // a cheat's code
        String hint;      // the key, shown grey on the right
        String pack;      // the ModLoader folder that must be on, or null
        boolean packOff;
        Tab page;
        boolean on;       // a TOGGLE's state
        String source;    // v1.0.0: the script a row of the AUTO tab came from
        final RectF rect = new RectF();   // where it is, in the list's own coordinates

        Item(String label, int kind) {
            this.label = label;
            upper = label.toUpperCase();
            this.kind = kind;
        }

        boolean tappable() {
            return kind != HEADING;
        }
    }

    static final class Tab {
        final String name, upper;
        String help;
        final boolean grid;
        final List<Item[]> lines = new ArrayList<Item[]>();
        final RectF rect = new RectF();

        Tab(String name, boolean grid) {
            this.name = name;
            upper = name.toUpperCase();
            this.grid = grid;
        }

        Tab heading(String text) {
            lines.add(new Item[]{new Item(text, HEADING)});
            return this;
        }

        Tab row(Item item) {
            lines.add(new Item[]{item});
            return this;
        }

        Tab cells(Item... items) {
            lines.add(items);
            return this;
        }

        int count() {
            int count = 0;
            for (Item[] line : lines) {
                for (Item item : line) {
                    if (item.tappable())
                        count++;
                }
            }
            return count;
        }
    }

    static Item item(String label, int kind, String hint) {
        Item item = new Item(label, kind);
        item.hint = hint;
        return item;
    }

    private final Host host;
    private final String titleGold, titleWhite;
    final List<Tab> tabs = new ArrayList<Tab>();

    private int width, height;
    private float scale = 1f;
    private float unit;
    private float dp = 1f;  // pixels per dp, from the last layout

    // the layout, in screen pixels
    final RectF panel = new RectF();
    final RectF header = new RectF();
    final RectF closeRect = new RectF();
    // v1.0.0: the header's reset (back to the default place) and, on the CLEO menu, its gear (PENGATURAN LAUNCHER)
    final RectF resetRect = new RectF();
    final RectF gearRect = new RectF();
    /** The header's drag (v1.0.0): where the panel is, as an offset from its default place. */
    final PanelPlacement place = new PanelPlacement();
    private float[] insets = new float[4];
    private boolean settingsButton;
    private boolean downReset, downGear;
    final RectF list = new RectF();
    final RectF footer = new RectF();
    float rowHeight, headingHeight, textSize;

    int tab;
    float scroll, maxScroll, contentHeight;
    Item selected;

    // the fingers: all of them are the menu's while it is open
    private final Set<Integer> pointers = new HashSet<Integer>();
    private int listPointer = -1;
    private float downX, downY, lastY;
    private boolean dragging;
    private Item downItem;
    private int downTab = -1;
    private boolean downClose;
    private boolean downOutside;
    private final Map<Integer, Item> held = new HashMap<Integer, Item>();
    final Set<Item> latched = new HashSet<Item>();

    private Item flashItem;
    private long flashUntil;
    private boolean open;

    private final Paint measure = new Paint(Paint.ANTI_ALIAS_FLAG);

    GtaMenu(Host host, String titleGold, String titleWhite) {
        this.host = host;
        this.titleGold = titleGold;
        this.titleWhite = titleWhite;
        measure.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
    }

    boolean isOpen() {
        return open;
    }

    void open(int tabIndex) {
        open = true;
        tab = Math.max(0, Math.min(tabIndex, tabs.size() - 1));
        scroll = 0;
        selected = firstTappable();
        layout();
    }

    /** Closes the menu and lets go of every key it holds. */
    void close() {
        if (!open)
            return;
        open = false;
        releaseHeld();
        for (Item item : new ArrayList<Item>(latched))
            host.hold(item, false);
        latched.clear();
        pointers.clear();
        listPointer = -1;
        host.closed();
    }

    void setSize(int w, int h, float scale) {
        width = w;
        height = h;
        this.scale = Math.max(0.7f, Math.min(scale, 1.3f));
        layout();
    }

    /** v1.0.0: the display cutout's safe insets (fractions: left, right, top, bottom) the header keeps inside. */
    void setSafeInsets(float[] fractions) {
        insets = fractions == null ? new float[4] : fractions.clone();
        layout();
    }

    /** v1.0.0: the header shows a gear that opens PENGATURAN LAUNCHER (the CLEO menu's). */
    void setSettingsButton(boolean shown) {
        settingsButton = shown;
        layout();
    }

    /** v1.0.0: the panel back where it starts (the header's ↺ or a double tap). */
    void resetPlace() {
        place.reset();
        layout();
        host.placementChanged(this);
    }

    void setTab(int index) {
        if (index < 0 || index >= tabs.size() || index == tab)
            return;
        releaseHeld();
        tab = index;
        scroll = 0;
        selected = firstTappable();
        layout();
    }

    /** A row shows AKTIF for a moment after it was used. */
    void flash(Item item, long now) {
        flashItem = item;
        flashUntil = now + 1800;
    }

    boolean flashing(long now) {
        return flashItem != null && now < flashUntil;
    }

    private Item firstTappable() {
        if (tabs.isEmpty())
            return null;
        for (Item[] line : tabs.get(tab).lines) {
            for (Item item : line) {
                if (item.tappable())
                    return item;
            }
        }
        return null;
    }

    // ---- layout ----------------------------------------------------------

    void layout() {
        if (width <= 0 || height <= 0 || tabs.isEmpty())
            return;
        unit = Math.min(width, height);
        // Phase 7E: a centred card, at most 52% x 70% of the screen, rows 36-40 dp (MenuGeometry)
        MenuGeometry g = MenuGeometry.card(width, height, scale,
                android.content.res.Resources.getSystem().getDisplayMetrics().density);
        dp = g.dp;
        // v1.0.0: moved by the header's drag, the header kept on the screen (PanelPlacement)
        float[] offset = place.offsetPx(g.left, g.top, g.right, g.bottom, g.headerH, width, height, insets);
        panel.set(g.left + offset[0], g.top + offset[1], g.right + offset[0], g.bottom + offset[1]);

        float headerH = g.headerH;
        header.set(panel.left, panel.top, panel.right, panel.top + headerH);
        float closeSize = headerH * 0.78f;
        closeRect.set(header.right - closeSize - headerH * 0.11f, header.top + headerH * 0.11f,
                header.right - headerH * 0.11f, header.top + headerH * 0.11f + closeSize);
        // the reset left of the close, the gear left of the reset
        float step = closeSize + headerH * 0.12f;
        resetRect.set(closeRect.left - step, closeRect.top, closeRect.right - step, closeRect.bottom);
        if (settingsButton)
            gearRect.set(resetRect.left - step, resetRect.top, resetRect.right - step, resetRect.bottom);
        else
            gearRect.setEmpty();

        // the tabs as pills, wrapped onto a second row when they do not fit
        textSize = g.rowH * 0.40f;
        float tabH = g.tabH;
        float tabPad = 10f * dp;
        float tabGap = 6f * dp;
        measure.setTextSize(tabH * 0.46f);
        float x = panel.left + tabGap * 1.5f;
        float y = header.bottom + 6f * dp;
        for (Tab t : tabs) {
            t.help = t.grid ? "TAHAN TOMBOL UNTUK MENEKAN  ·  SHIFT/CTRL/ALT: KETUK UNTUK KUNCI"
                    : "KETUK UNTUK MEMILIH  ·  GESER UNTUK MENGGULIR  ·  " + t.count() + " ITEM";
            float w = measure.measureText(t.upper) + tabPad * 2f;
            if (x + w > panel.right - tabGap * 1.5f && x > panel.left + tabGap * 2f) {
                x = panel.left + tabGap * 1.5f;
                y += tabH + tabGap;
            }
            t.rect.set(x, y, Math.min(x + w, panel.right - tabGap * 1.5f), y + tabH);
            x += w + tabGap;
        }
        float tabsBottom = y + tabH + 6f * dp;

        float footerH = g.footerH;
        footer.set(panel.left, panel.bottom - footerH, panel.right, panel.bottom);
        list.set(panel.left, tabsBottom, panel.right, footer.top);

        rowHeight = g.rowH;
        headingHeight = g.headingH;
        Tab current = tabs.get(tab);
        float cy = 0;
        float inset = 6f * dp;
        for (Item[] line : current.lines) {
            boolean heading = line.length == 1 && line[0].kind == HEADING;
            float h = heading ? headingHeight : rowHeight;
            float cellW = (list.width() - inset * 2f) / line.length;
            for (int i = 0; i < line.length; i++) {
                line[i].rect.set(inset + cellW * i, cy, inset + cellW * (i + 1), cy + h);
            }
            cy += h;
        }
        contentHeight = cy + 4f * dp;
        maxScroll = Math.max(0f, contentHeight - list.height());
        scroll = Math.max(0f, Math.min(scroll, maxScroll));
    }

    /** The item at a screen point in the list, or null. */
    Item itemAt(float x, float y) {
        if (!list.contains(x, y) || tabs.isEmpty())
            return null;
        float lx = x - list.left;
        float ly = y - list.top + scroll;
        for (Item[] line : tabs.get(tab).lines) {
            for (Item item : line) {
                if (item.tappable() && item.rect.contains(lx, ly))
                    return item;
            }
        }
        return null;
    }

    int tabAt(float x, float y) {
        for (int i = 0; i < tabs.size(); i++) {
            if (tabs.get(i).rect.contains(x, y))
                return i;
        }
        return -1;
    }

    private float slop() {
        return unit * 0.03f;
    }

    // ---- touch -----------------------------------------------------------

    /** Every finger is the menu's while it is open. */
    boolean pointerDown(int id, float x, float y) {
        if (!open)
            return false;
        pointers.add(id);
        if (closeRect.contains(x, y)) {
            downClose = true;
            return true;
        }
        if (resetRect.contains(x, y)) {
            downReset = true;
            return true;
        }
        if (!gearRect.isEmpty() && gearRect.contains(x, y)) {
            downGear = true;
            return true;
        }
        // v1.0.0: the rest of the header drags the panel; a double tap puts it back
        if (header.contains(x, y)) {
            if (place.begin(id, x, y, (System.nanoTime() / 1000000L), unit)) {
                layout();
                host.placementChanged(this);
            }
            return true;
        }
        int t = tabAt(x, y);
        if (t >= 0) {
            downTab = t;
            return true;
        }
        if (!panel.contains(x, y)) {
            // a tap beside the panel closes it, as Back does
            downOutside = pointers.size() == 1;
            return true;
        }
        Item item = itemAt(x, y);
        if (item != null && (item.kind == HOLD || item.kind == LATCH)) {
            press(id, item);
            return true;
        }
        if (listPointer == -1 && list.contains(x, y)) {
            listPointer = id;
            downX = x;
            downY = y;
            lastY = y;
            dragging = false;
            downItem = item;
        }
        return true;
    }

    boolean owns(int id) {
        return pointers.contains(id);
    }

    List<Integer> ownedPointers() {
        return new ArrayList<Integer>(pointers);
    }

    /** True when the list moved (to redraw). */
    boolean pointerMove(int id, float x, float y) {
        if (place.owns(id)) {
            if (!place.move(id, x, y, width, height))
                return false;
            layout();
            return true;
        }
        if (id != listPointer)
            return false;
        if (!dragging && Math.hypot(x - downX, y - downY) > slop()) {
            dragging = true;
            downItem = null;
        }
        if (!dragging)
            return false;
        float before = scroll;
        scroll = Math.max(0f, Math.min(maxScroll, scroll - (y - lastY)));
        lastY = y;
        return scroll != before;
    }

    void pointerUp(int id, float x, float y) {
        if (!pointers.remove(id))
            return;
        Item heldItem = held.remove(id);
        if (heldItem != null) {
            if (heldItem.kind == HOLD)
                host.hold(heldItem, false);
            return;
        }
        if (place.owns(id)) {
            if (place.end(id, x, y, (System.nanoTime() / 1000000L)))
                host.placementChanged(this);
            return;
        }
        if (downClose && closeRect.contains(x, y)) {
            downClose = false;
            close();
            return;
        }
        if (downReset) {
            downReset = false;
            if (resetRect.contains(x, y))
                resetPlace();
            return;
        }
        if (downGear) {
            downGear = false;
            if (!gearRect.isEmpty() && gearRect.contains(x, y))
                host.openSettings();
            return;
        }
        if (downTab >= 0) {
            int t = tabAt(x, y);
            if (t == downTab)
                setTab(t);
            downTab = -1;
            return;
        }
        if (downOutside && !panel.contains(x, y) && pointers.isEmpty()) {
            downOutside = false;
            close();
            return;
        }
        if (id == listPointer) {
            listPointer = -1;
            Item item = downItem;
            downItem = null;
            if (!dragging && item != null && item == itemAt(x, y))
                tap(item);
            dragging = false;
        }
        if (pointers.isEmpty()) {
            downClose = false;
            downReset = false;
            downGear = false;
            downTab = -1;
            downOutside = false;
        }
    }

    /** A finger Android lost: what it held goes, nothing is tapped. */
    void pointerLost(int id) {
        pointers.remove(id);
        place.cancel(id);
        Item heldItem = held.remove(id);
        if (heldItem != null && heldItem.kind == HOLD)
            host.hold(heldItem, false);
        if (id == listPointer) {
            listPointer = -1;
            downItem = null;
            dragging = false;
        }
    }

    void tap(Item item) {
        if (item.kind == SCRIPT_PAGE && item.page != null) {
            releaseHeld();
            tabs.set(tab, item.page);
            scroll = 0;
            selected = firstTappable();
            layout();
            return;
        }
        selected = item;
        if (item.packOff) {
            host.packOff(item);
            return;
        }
        host.run(item);
    }

    private void press(int id, Item item) {
        selected = item;
        if (item.kind == LATCH) {
            boolean on = !latched.remove(item);
            if (on)
                latched.add(item);
            host.hold(item, on);
            return;
        }
        if (held.containsValue(item))
            return;
        held.put(id, item);
        host.hold(item, true);
    }

    /** A new gesture began with fingers still marked down: forget them and what they held. */
    void resetTouches() {
        releaseHeld();
        pointers.clear();
        listPointer = -1;
        downItem = null;
        dragging = false;
        downClose = false;
        downReset = false;
        downGear = false;
        place.cancelAll();
        downTab = -1;
        downOutside = false;
    }

    /** Lets go of the keys fingers hold (the latched ones stay). */
    void releaseHeld() {
        for (Item item : held.values()) {
            if (item.kind == HOLD)
                host.hold(item, false);
        }
        held.clear();
    }

    boolean isHeld(Item item) {
        return held.containsValue(item);
    }

    // ---- drawing ---------------------------------------------------------

    private static final class DrawCache {
        static final Typeface face = Typeface.create("sans-serif-condensed", Typeface.BOLD);
        static final RectF toast = new RectF();
    }
    private final RectF rowRect = new RectF(), detailRect = new RectF();

    void draw(Canvas canvas, Paint fill, Paint text, long now) {
        if (!open || tabs.isEmpty())
            return;
        text.setTypeface(DrawCache.face);
        text.setTextAlign(Paint.Align.LEFT);
        fill.setStyle(Paint.Style.FILL);
        float corner = 10f * dp;

        // the card and its 1 dp rim
        fill.setColor(PANEL);
        canvas.drawRoundRect(panel, corner, corner, fill);
        fill.setStyle(Paint.Style.STROKE);
        fill.setStrokeWidth(Math.max(1f, dp));
        fill.setColor(BORDER);
        canvas.drawRoundRect(panel, corner, corner, fill);
        fill.setStyle(Paint.Style.FILL);

        // the title: gold, then white, condensed capitals as GTA's own menus, over a hairline
        fill.setColor(BORDER);
        canvas.drawRect(header.left + corner * 0.5f, header.bottom - Math.max(1f, dp), header.right - corner * 0.5f,
                header.bottom, fill);
        float titleSize = header.height() * 0.46f;
        text.setTextSize(titleSize);
        float tx = header.left + header.height() * 0.32f;
        float baseline = centreBaseline(text, header.centerY());
        float firstButton = gearRect.isEmpty() ? resetRect.left : gearRect.left;
        float room = firstButton - tx - header.height() * 0.2f;
        float goldW = text.measureText(titleGold);
        float whiteW = text.measureText(titleWhite);
        if (goldW + whiteW > room) {
            text.setTextSize(titleSize * room / (goldW + whiteW));
            goldW = text.measureText(titleGold);
            baseline = centreBaseline(text, header.centerY());
        }
        text.setColor(GOLD);
        canvas.drawText(titleGold, tx, baseline, text);
        text.setColor(WHITE);
        canvas.drawText(titleWhite, tx + goldW, baseline, text);

        // the close cross
        fill.setStyle(Paint.Style.STROKE);
        fill.setStrokeWidth(Math.max(2f, unit * 0.004f));
        fill.setColor(downClose ? GOLD : WHITE);
        float c = closeRect.width() * 0.28f;
        canvas.drawLine(closeRect.centerX() - c, closeRect.centerY() - c,
                closeRect.centerX() + c, closeRect.centerY() + c, fill);
        canvas.drawLine(closeRect.centerX() + c, closeRect.centerY() - c,
                closeRect.centerX() - c, closeRect.centerY() + c, fill);
        // v1.0.0: the reset (an open circle with an arrow head) and the gear (PENGATURAN LAUNCHER)
        fill.setColor(downReset ? GOLD : (place.isDefault() ? DIM : WHITE));
        float rr = resetRect.width() * 0.26f;
        RectF arc = detailRect;
        arc.set(resetRect.centerX() - rr, resetRect.centerY() - rr, resetRect.centerX() + rr, resetRect.centerY() + rr);
        canvas.drawArc(arc, -60f, 300f, false, fill);
        float ax = resetRect.centerX() + rr * 0.5f, ay = resetRect.centerY() - rr * 0.866f;
        canvas.drawLine(ax, ay, ax - rr * 0.55f, ay - rr * 0.35f, fill);
        canvas.drawLine(ax, ay, ax - rr * 0.15f, ay + rr * 0.6f, fill);
        if (!gearRect.isEmpty()) {
            fill.setColor(downGear ? GOLD : WHITE);
            float gr = gearRect.width() * 0.2f;
            canvas.drawCircle(gearRect.centerX(), gearRect.centerY(), gr, fill);
            for (int i = 0; i < 8; i++) {
                double a = Math.PI * i / 4.0;
                float cx = gearRect.centerX(), cy = gearRect.centerY();
                canvas.drawLine(cx + (float) Math.cos(a) * gr, cy + (float) Math.sin(a) * gr,
                        cx + (float) Math.cos(a) * gr * 1.55f, cy + (float) Math.sin(a) * gr * 1.55f, fill);
            }
        }
        fill.setStyle(Paint.Style.FILL);

        // the tabs as pills: the open one amber with dark text, the others outlined
        for (int i = 0; i < tabs.size(); i++) {
            Tab t = tabs.get(i);
            boolean on = i == tab;
            float pill = t.rect.height() * 0.5f;
            if (on) {
                fill.setColor(GOLD);
                canvas.drawRoundRect(t.rect, pill, pill, fill);
            } else {
                fill.setStyle(Paint.Style.STROKE);
                fill.setStrokeWidth(Math.max(1f, dp));
                fill.setColor(i == downTab ? GOLD : BORDER);
                canvas.drawRoundRect(t.rect, pill, pill, fill);
                fill.setStyle(Paint.Style.FILL);
            }
            text.setTextSize(t.rect.height() * 0.46f);
            text.setTextAlign(Paint.Align.CENTER);
            text.setColor(on ? OFF_TEXT : (i == downTab ? WHITE : GREY));
            drawFitted(canvas, text, t.upper, t.rect.centerX(), t.rect.centerY(), t.rect.width() * 0.86f);
        }
        text.setTextAlign(Paint.Align.LEFT);
        fill.setColor(BORDER);
        canvas.drawRect(list.left, list.top - Math.max(1f, dp), list.right, list.top, fill);

        // the rows
        canvas.save();
        canvas.clipRect(list);
        Tab current = tabs.get(tab);
        for (int row = 0; row < current.lines.size(); row++) {
            for (Item item : current.lines.get(row)) {
                float top = list.top + item.rect.top - scroll;
                float bottom = list.top + item.rect.bottom - scroll;
                if (bottom < list.top || top > list.bottom)
                    continue;
                RectF r = rowRect;
                r.set(list.left + item.rect.left, top, list.left + item.rect.right, bottom);
                if (current.grid && item.kind != HEADING)
                    drawKey(canvas, fill, text, item, r);
                else
                    drawRow(canvas, fill, text, item, r, now);
            }
        }
        canvas.restore();

        // the scroll bar: a thin amber thumb on a faint track
        if (maxScroll > 0f) {
            float barH = Math.max(18f * dp, list.height() * list.height() / contentHeight);
            float barTop = list.top + (list.height() - barH) * (scroll / maxScroll);
            float barW = Math.max(2f, 3f * dp);
            float barX = list.right - barW - 3f * dp;
            fill.setColor(0x14FFFFFF);
            canvas.drawRoundRect(barX, list.top + 2f * dp, barX + barW, list.bottom - 2f * dp, barW, barW, fill);
            fill.setColor(GOLD);
            canvas.drawRoundRect(barX, barTop, barX + barW, barTop + barH, barW, barW, fill);
        }

        // the footer: how to use it
        text.setTextSize(footer.height() * 0.46f);
        text.setColor(DIM);
        String help = current.help;
        drawFitted(canvas, text, help, footer.left + header.height() * 0.32f, footer.centerY(),
                footer.width() - header.height() * 0.64f);
    }

    private void drawRow(Canvas canvas, Paint fill, Paint text, Item item, RectF r, long now) {
        float pad = 8f * dp;
        if (item.kind == HEADING) {
            text.setTextSize(r.height() * 0.50f);
            text.setColor(GOLD);
            drawFitted(canvas, text, item.upper, r.left + pad, r.centerY() + r.height() * 0.08f,
                    r.width() - pad * 2f);
            fill.setColor(0x33E8A838);
            canvas.drawRect(r.left + pad, r.bottom - 1.5f, r.right - pad, r.bottom, fill);
            return;
        }
        boolean pressed = item == downItem && !dragging;
        if (item.kind == TYPE_CODE) {
            // Phase 7E: "Ketik Kode", one tap to the keyboard: an amber outlined button across the row
            RectF button = detailRect;
            button.set(r.left + pad, r.top + 4f * dp, r.right - pad, r.bottom - 4f * dp);
            float round = button.height() * 0.5f;
            fill.setColor(pressed ? PRESSED : (item == selected ? HIGHLIGHT : 0x14E8A838));
            canvas.drawRoundRect(button, round, round, fill);
            fill.setStyle(Paint.Style.STROKE);
            fill.setStrokeWidth(Math.max(1f, dp));
            fill.setColor(GOLD);
            canvas.drawRoundRect(button, round, round, fill);
            fill.setStyle(Paint.Style.FILL);
            text.setTextSize(button.height() * 0.48f);
            text.setTextAlign(Paint.Align.CENTER);
            text.setColor(GOLD);
            drawFitted(canvas, text, item.upper, button.centerX(), button.centerY(),
                    button.width() - pad * 2f);
            text.setTextAlign(Paint.Align.LEFT);
            return;
        }
        if (pressed || item == selected) {
            float round = 6f * dp;
            fill.setColor(pressed ? PRESSED : HIGHLIGHT);
            canvas.drawRoundRect(r.left, r.top + 1f, r.right - 8f * dp, r.bottom - 1f, round, round, fill);
        }
        // a hairline between rows
        fill.setColor(DIVIDER);
        canvas.drawRect(r.left + pad, r.bottom - Math.max(1f, dp * 0.6f), r.right - pad * 1.6f, r.bottom, fill);

        // the tag on the right, then the key hint left of it
        String tag = null;
        int tagText = 0, tagFill = 0;
        if (item.packOff) {
            tag = "PACK OFF";
            tagText = OFF_TEXT;
            tagFill = OFF_FILL;
        } else if (item.kind == TOGGLE) {
            tag = item.on ? "AKTIF" : "MATI";
            tagText = item.on ? ACTIVE_TEXT : GREY;
            tagFill = item.on ? ACTIVE_FILL : 0x22FFFFFF;
        } else if (item == flashItem && now < flashUntil) {
            tag = "AKTIF";
            tagText = ACTIVE_TEXT;
            tagFill = ACTIVE_FILL;
        } else if (item.kind == CHEAT) {
            tag = "1-TAP";
            tagText = GREY;
            tagFill = 0x22FFFFFF;
        } else if (item.pack != null) {
            tag = "AKTIF";
            tagText = ACTIVE_TEXT;
            tagFill = ACTIVE_FILL;
        }
        float right = r.right - pad * 1.6f;
        float tagSize = r.height() * 0.34f;
        if (tag != null) {
            text.setTextSize(tagSize);
            float w = text.measureText(tag) + tagSize * 1.1f;
            RectF chip = detailRect;
            chip.set(right - w, r.centerY() - tagSize * 0.85f, right, r.centerY() + tagSize * 0.85f);
            fill.setColor(tagFill);
            canvas.drawRoundRect(chip, tagSize * 0.3f, tagSize * 0.3f, fill);
            text.setTextAlign(Paint.Align.CENTER);
            text.setColor(tagText);
            canvas.drawText(tag, chip.centerX(), centreBaseline(text, chip.centerY()), text);
            text.setTextAlign(Paint.Align.LEFT);
            right = chip.left - pad * 0.7f;
        }
        if (item.hint != null && item.hint.length() > 0) {
            text.setTextSize(r.height() * 0.38f);
            text.setTextAlign(Paint.Align.RIGHT);
            text.setColor(GREY);
            float maxW = (right - r.left) * 0.42f;
            String hint = item.hint;
            float w = text.measureText(hint);
            if (w > maxW)
                text.setTextSize(text.getTextSize() * maxW / w);
            canvas.drawText(hint, right, centreBaseline(text, r.centerY()), text);
            right -= Math.min(w, maxW) + pad;
            text.setTextAlign(Paint.Align.LEFT);
        }
        text.setTextSize(r.height() * 0.44f);
        text.setColor(item.packOff ? GREY : WHITE);
        drawFitted(canvas, text, item.label, r.left + pad * 1.4f, r.centerY(), right - r.left - pad * 1.6f);
    }

    private void drawKey(Canvas canvas, Paint fill, Paint text, Item item, RectF r) {
        float gap = unit * 0.006f;
        RectF key = detailRect;
        key.set(r.left + gap, r.top + gap, r.right - gap, r.bottom - gap);
        boolean on = isHeld(item) || latched.contains(item);
        fill.setColor(on ? PRESSED : 0x1FFFFFFF);
        canvas.drawRoundRect(key, unit * 0.006f, unit * 0.006f, fill);
        fill.setStyle(Paint.Style.STROKE);
        fill.setStrokeWidth(Math.max(1f, unit * 0.0018f));
        fill.setColor(on ? GOLD : 0x55FFFFFF);
        canvas.drawRoundRect(key, unit * 0.006f, unit * 0.006f, fill);
        fill.setStyle(Paint.Style.FILL);
        text.setTextAlign(Paint.Align.CENTER);
        text.setTextSize(key.height() * 0.42f);
        text.setColor(on ? GOLD : WHITE);
        drawFitted(canvas, text, item.label, key.centerX(), key.centerY(), key.width() * 0.9f);
        text.setTextAlign(Paint.Align.LEFT);
    }

    private static float centreBaseline(Paint paint, float centreY) {
        return centreY - (paint.ascent() + paint.descent()) * 0.5f;
    }

    /** Draws text no wider than maxWidth, centred on y; x as the paint aligns it. */
    private static void drawFitted(Canvas canvas, Paint paint, String value, float x, float y, float maxWidth) {
        float size = paint.getTextSize();
        float w = paint.measureText(value);
        if (w > maxWidth && maxWidth > 0)
            paint.setTextSize(size * maxWidth / w);
        canvas.drawText(value, x, centreBaseline(paint, y), paint);
        paint.setTextSize(size);
    }

    // ---- the two menus' contents -----------------------------------------

    /** The cheat tab names, in the order of the cheat table's group numbers. */
    static final String[] CHEAT_TABS = {"Kendaraan", "Senjata", "Uang & Status", "Pemain", "Dunia", "Orang & Mobil"};

    /** The cheats most used, on the first tab under the two entries. */
    static final String[] FEATURED = {"INEEDSOMEHELP", "IDOASIPLEASE", "NOONECANHURTME", "FULLCLIP", "PROFESSIONALSKIT",
            "ROCKETMAN", "TURNDOWNTHEHEAT", "TURNUPTHEHEAT", "TIMETOKICKASS", "SPEEDFREAK"};

    /**
     * The CHEAT menu: Utama (GTA IND's own cheat menu, typing a code, the favourites), then one tab per
     * group of the table, whose rows are {label, code, group number}.
     */
    static void fillCheats(GtaMenu menu, String[][] cheats) {
        menu.tabs.clear();
        Tab main = new Tab("Utama", false);
        Item native_ = item("Buka Cheat Menu Asli GTA IND", KEYS, "Ctrl+C");
        native_.keys = new int[]{ModControls.VK_CONTROL, 'C'};
        main.row(native_);
        main.row(item("Ketik Kode", TYPE_CODE, "keyboard"));
        main.heading("Favorit");
        for (String word : FEATURED) {
            for (String[] cheat : cheats) {
                if (cheat[1].equals(word)) {
                    main.row(cheatItem(cheat));
                    break;
                }
            }
        }
        menu.tabs.add(main);
        for (int group = 0; group < CHEAT_TABS.length; group++) {
            Tab tab = new Tab(CHEAT_TABS[group], false);
            for (String[] cheat : cheats) {
                if (Integer.parseInt(cheat[2]) == group)
                    tab.row(cheatItem(cheat));
            }
            if (!tab.lines.isEmpty())
                menu.tabs.add(tab);
        }
        menu.layout();
    }

    /** v1.1.0 (56) P10: the Cacmods tab (once), when the adapter runs this session. */
    static void addAdapterTab(GtaMenu menu) {
        for (Tab t : menu.tabs)
            if (ADAPTER_TAB.equals(t.name))
                return;
        Tab tab = new Tab(ADAPTER_TAB, false);
        tab.heading("Adapter native cacmods (file .asi tidak dijalankan)");
        for (String[] m : CacmodsSetting.MENU) {
            Item it = item(m[0], ADAPTER, "");
            it.word = m[1];
            tab.row(it);
        }
        menu.tabs.add(tab);
        menu.layout();
    }

    private static Item cheatItem(String[] cheat) {
        Item item = item(cheat[0], CHEAT, cheat[1]);
        item.word = cheat[1];
        return item;
    }

    /** Which CLEO tab a controls_cleo.ini group goes on: 0 Utama, 1 Mod Pack, 2 Jutsu, -1 Custom. */
    static int cleoTabOf(ModControls.Group group) {
        String name = group.name.toLowerCase();
        String pack = group.pack == null ? "" : group.pack.toLowerCase();
        if (name.equals("menus") || name.equals("mods") || name.equals("utama"))
            return 0;
        if (pack.contains("madara") || name.contains("jutsu") || name.contains("susano"))
            return 2;
        if (group.pack != null || name.equals("selfie") || name.equals("sholat") || name.equals("balap pocong")
                || name.equals("speedometer") || name.equals("mod pack"))
            return 1;
        return -1;
    }

    /**
     * The CLEO menu: controls_cleo.ini's groups on Utama, Mod Pack, Jutsu (and Custom for a group of the
     * player's own), each group a heading. offPacks: packs that are off.
     */
    static void fillCleo(GtaMenu menu, ModControls.Config config, Set<String> offPacks) {
        fillCleo(menu, config, offPacks, null);
    }

    /** v1.0.0: what the CLEO menu shows besides controls_cleo.ini's rows. */
    static final class CleoExtras {
        boolean madaraShown;   // the Madara pack is in the game and on: the Jutsu tab starts with its switch
        boolean madaraOn;      // salto.cs runs (off at every start)
        Set<String> present;   // the scripts the game loads (lower case), or null: every row shows
        List<CleoAutoScanner.Script> auto = new ArrayList<CleoAutoScanner.Script>();
    }

    static final String MADARA_LABEL = "Madara Loncat Tinggi (salto.cs)";
    static final String AUTO_TAB = "Auto";

    /**
     * The CLEO menu: controls_cleo.ini's groups on Utama, Mod Pack, Jutsu (and Custom for a group of the player's
     * own), each group a heading; v1.0.0: a row whose script is not in the game hides (a heading left empty goes too),
     * the Jutsu tab starts with the Madara jump's switch, and AUTO lists what CleoAutoScanner found in the scripts the
     * ini does not cover. v1.0.0 (v45): the Tombol keypad tab is removed (covered by the dedicated keyboard panel).
     */
    static void fillCleo(GtaMenu menu, ModControls.Config config, Set<String> offPacks, CleoExtras extras) {
        menu.tabs.clear();
        Tab[] fixed = {new Tab("Utama", false), new Tab("Mod Pack", false), new Tab("Jutsu", false)};
        Tab custom = new Tab("Custom", false);
        fixed[0].heading("Dunia game");
        fixed[0].row(item("Ganti skin", SKIN, "Ped / CJ  ›"));
        fixed[0].row(item("Ganti cuaca", WEATHER, "›"));
        fixed[0].row(item("Atur waktu", TIME, "Jam & menit  ›"));
        Set<String> present = extras != null ? extras.present : null;
        if (extras != null && extras.madaraShown) {
            Item madara = item(MADARA_LABEL, TOGGLE, "");
            madara.on = extras.madaraOn;
            madara.source = "salto.cs";
            fixed[2].row(madara);
        }
        for (ModControls.Group group : config.groups) {
            if (group.items.isEmpty())
                continue;
            int which = cleoTabOf(group);
            Tab tab = which < 0 ? custom : fixed[which];
            boolean off = group.pack != null && offPacks.contains(group.pack);
            List<Item> rows = new ArrayList<Item>();
            for (ModControls.Shortcut shortcut : group.items) {
                if (!ModControls.sourcePresent(ModControls.sourceOf(group, shortcut), present))
                    continue;
                Item item = shortcutItem(shortcut);
                item.pack = group.pack;
                item.packOff = off;
                rows.add(item);
            }
            if (rows.isEmpty())
                continue;
            tab.heading(group.name + (group.pack != null ? "  ·  " + group.pack : ""));
            for (Item item : rows)
                tab.row(item);
        }
        for (Tab tab : fixed) {
            if (!tab.lines.isEmpty())
                menu.tabs.add(tab);
        }
        if (!custom.lines.isEmpty())
            menu.tabs.add(custom);
        if (extras != null && !extras.auto.isEmpty()) {
            // Keep a single scrollable index. Arbitrarily many header pills would cover the list.
            Tab index = new Tab(AUTO_TAB, false);
            for (CleoAutoScanner.Script script : extras.auto) {
                if (script.actionCount() == 0)
                    continue;
                Tab auto = new Tab(AUTO_TAB, false);
                Item link = item(script.title().replace('_', ' '), SCRIPT_PAGE, script.actionCount() + " aksi  ›");
                link.page = auto;
                index.row(link);
                Item back = item("‹  Semua skrip", SCRIPT_PAGE, "");
                back.page = index;
                auto.row(back);
                fillAutoScript(auto, script);
            }
            if (!index.lines.isEmpty())
                menu.tabs.add(index);
        }
        if (menu.tabs.isEmpty()) {
            Tab empty = new Tab("Utama", false);
            empty.heading("Tidak ada script CLEO aktif");
            menu.tabs.add(empty);
        }
        menu.tab = Math.min(menu.tab, menu.tabs.size() - 1);
        menu.layout();
    }

    /** Context keys are separate from named actions. Never offer a release wait or partial pattern. */
    static void fillAutoScript(Tab auto, CleoAutoScanner.Script script) {
        auto.heading(script.title().replace('_', ' '));
        int order = 0, count = script.actionCount();
        for (int i = 0; i < script.rows.size(); i++) {
            ModControls.Shortcut shortcut = script.rows.get(i);
            if (!shortcut.detectedAction)
                continue;
            Item action = shortcutItem(shortcut, shortcut.documented ? shortcut.label : script.rowKinds.get(i).label
                    + (count > 1 ? " " + (++order) : ""));
            action.source = shortcut.source;
            auto.row(action);
            Item add = addShortcutItem(shortcut);
            if (add != null)
                auto.row(add);
        }
        boolean heading = false;
        for (ModControls.Shortcut key : script.extra) {
            if (!key.candidate) continue;
            if (!heading) auto.heading("Tombol terdeteksi · tergantung kondisi");
            heading = true;
            Item action = shortcutItem(key, "Tombol " + key.hint);
            action.source = key.source;
            auto.row(action);
            Item add = addShortcutItem(key);
            if (add != null) auto.row(add);
        }
        for (String conflict : script.conflicts)
            auto.heading("Konflik  ·  " + conflict);
    }

    /** "[+]" for a key, combo or cheat row (a pad combo has no floating shortcut); null for none */
    static Item addShortcutItem(ModControls.Shortcut shortcut) {
        String keys = CleoAutoScanner.shortcutKeys(shortcut);
        if (keys == null)
            return null;
        Item add = item("[+] Shortcut melayang", ADD_SHORTCUT, keys);
        add.word = keys;
        add.source = shortcut.source;
        return add;
    }

    private static Item shortcutItem(ModControls.Shortcut shortcut, String label) {
        Item item = shortcutItem(shortcut);
        Item named = item(label, item.kind, item.hint);
        named.keys = item.keys;
        named.pads = item.pads;
        named.word = item.word;
        return named;
    }

    private static Item shortcutItem(ModControls.Shortcut shortcut) {
        int kind = shortcut.type == ModControls.CHEAT ? CHEAT
                : shortcut.type == ModControls.PAD ? PADS : KEYS;
        Item item = item(shortcut.label, kind, shortcut.hint);
        if (kind == PADS)
            item.pads = shortcut.codes;
        else if (kind == KEYS)
            item.keys = shortcut.codes;
        else
            item.word = shortcut.word;
        return item;
    }

    /** The toast for a row whose pack is off. */
    static String packOffMessage(String pack) {
        return "PACK OFF — aktifkan \"" + pack + "\" di Launcher → ModLoader Manager";
    }

    // ---- toast -----------------------------------------------------------

    /** A dark GTA-style notice, bottom centre, as the game's help box. */
    static void drawToast(Canvas canvas, Paint fill, Paint text, String message, int width, int height) {
        float unit = Math.min(width, height);
        text.setTypeface(DrawCache.face);
        text.setTextAlign(Paint.Align.LEFT);
        float size = unit * 0.036f;
        text.setTextSize(size);
        float maxW = width * 0.62f;
        float w = Math.min(maxW, text.measureText(message));
        if (text.measureText(message) > maxW)
            text.setTextSize(size * maxW / text.measureText(message));
        float padX = unit * 0.03f, padY = unit * 0.022f;
        float h = size + padY * 2f;
        RectF box = DrawCache.toast;
        box.set((width - w) * 0.5f - padX, height * 0.60f, (width + w) * 0.5f + padX,
                height * 0.60f + h);
        fill.setStyle(Paint.Style.FILL);
        fill.setColor(PANEL);
        canvas.drawRoundRect(box, unit * 0.006f, unit * 0.006f, fill);
        fill.setColor(GOLD);
        canvas.drawRect(box.left, box.top, box.left + Math.max(3f, unit * 0.006f), box.bottom, fill);
        text.setColor(WHITE);
        canvas.drawText(message, box.left + padX, centreBaseline(text, box.centerY()), text);
    }
}
