package mu.alma.gtasa.port;

/**
 * Phase 7E: the CLEO and cheat menus' card (GtaMenu), sized in dp as a compact mobile panel: centred, at most 52% of
 * the screen's width and 70% of its height, its rows 36 to 40 dp tall whatever the player's size setting. Pure Java,
 * for the host tests.
 */
final class MenuGeometry {

    static final float MAX_WIDTH = 0.52f, MAX_HEIGHT = 0.70f;
    static final float ROW_DP = 38f, ROW_MIN_DP = 36f, ROW_MAX_DP = 40f;
    static final float HEADER_DP = 34f, TAB_DP = 26f, FOOTER_DP = 18f, HEADING_DP = 24f;
    static final float CARD_DP = 460f;  // the widest the card gets on a large screen

    final float left, top, right, bottom;
    final float headerH, tabH, rowH, headingH, footerH, dp;

    private MenuGeometry(float left, float top, float right, float bottom, float headerH, float tabH, float rowH,
                         float headingH, float footerH, float dp) {
        this.left = left;
        this.top = top;
        this.right = right;
        this.bottom = bottom;
        this.headerH = headerH;
        this.tabH = tabH;
        this.rowH = rowH;
        this.headingH = headingH;
        this.footerH = footerH;
        this.dp = dp;
    }

    /** The card on a w x h screen; scale is the player's size setting, density pixels per dp (0: from the size). */
    static MenuGeometry card(float w, float h, float scale, float density) {
        float s = Math.max(0.7f, Math.min(1.3f, scale));
        float dp = density > 0f ? density : Math.min(w, h) / 360f;
        float width = Math.min(w * MAX_WIDTH, CARD_DP * dp * s);
        float height = h * MAX_HEIGHT;
        float left = (w - width) * 0.5f, top = (h - height) * 0.5f;
        float row = Math.max(ROW_MIN_DP, Math.min(ROW_MAX_DP, ROW_DP * s)) * dp;
        // a short screen (or a huge density) still shows a header, a tab row, a footer and three rows
        float header = HEADER_DP * dp, tab = TAB_DP * dp, footer = FOOTER_DP * dp, heading = HEADING_DP * dp;
        float fixed = header + tab + footer + row * 3f;
        if (fixed > height) {
            float k = height / fixed;
            header *= k;
            tab *= k;
            footer *= k;
            heading *= k;
            row *= k;
        }
        return new MenuGeometry(left, top, left + width, top + height, header, tab, row, heading, footer, dp);
    }
}
