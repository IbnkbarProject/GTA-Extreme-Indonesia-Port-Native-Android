package mu.alma.gtasa.port;

import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;

/**
 * v1.0.3: a floating keyboard shortcut (FloatingShortcutOverlay draws and touches it): a PC mod's keys (Saitama's
 * STM, Z+1, 5, X held, G) as one button on the game's screen, so the QWERTY panel can stay shut. The keyboard panel's
 * header + PIN makes one (GameActivity's dialog). No Android classes here: the host tests run it as it is.
 *
 * Three kinds:
 * - SEQUENCE ("STM", "S+T+M"): the keys one after another, into PC's cheat string and CLEO's 0AB0, on a tap;
 * - COMBO ("Z+1", "SHIFT+CTRL+F"): every key down together while the finger stays (a tap is at least ~55 ms);
 * - SINGLE ("5", "X", "NUM5", "F4"): one key, down while the finger stays (Saitama's charge on X).
 *
 * Saved as one line each ("type|x|y|label|vk,vk"), x and y the button's centre as fractions of the screen.
 */
final class FloatingShortcut {

    static final int SEQUENCE = 0, COMBO = 1, SINGLE = 2;
    // v1.1.0 (55) P03: no cap on how many shortcuts there are (v1.0.3-v1.0.4 kept 16 and cut the rest silently)
    static final int MAX_LABEL = 10;
    static final int MAX_SEQUENCE = 32;
    /** nativePulseKeyCombo takes 8 keys. */
    static final int MAX_COMBO = 8;

    final int type;
    final int[] keys;
    final String label;
    float x, y;
    // v1.1.0 (55) P03: FloatingShortcutOverlay's measure of the label, kept while the button's height is the same
    // (the label never changes): no measureText per frame however many shortcuts there are
    float measuredForH = -1f, measuredHalfW, measuredTextW;
    // v1.1.0 (55) P03: how the overlay draws it this frame (set once a frame from the touches)
    boolean drawPressed, drawMoving;

    FloatingShortcut(int type, int[] keys, String label, float x, float y) {
        this.type = type;
        this.keys = keys.clone();
        this.label = label;
        this.x = x;
        this.y = y;
    }

    // ---- the PC keys by name --------------------------------------------------------------------------------------

    private static final Map<String, Integer> NAMES = new LinkedHashMap<String, Integer>();
    private static final Map<Integer, String> LABELS = new LinkedHashMap<Integer, String>();

    private static void name(String name, int vk, boolean label) {
        NAMES.put(name, vk);
        if (label && !LABELS.containsKey(vk))
            LABELS.put(vk, name);
    }

    static {
        name("LMB", 0x01, true);
        name("RMB", 0x02, true);
        for (char c = 'A'; c <= 'Z'; c++)
            name(String.valueOf(c), c, true);
        for (char c = '0'; c <= '9'; c++)
            name(String.valueOf(c), c, true);
        for (int i = 1; i <= 12; i++)
            name("F" + i, 0x6F + i, true);
        for (int i = 0; i <= 9; i++)
            name("NUM" + i, 0x60 + i, true);
        name("NUM+", 0x6B, true);
        name("NUM-", 0x6D, true);
        name("NUM*", 0x6A, true);
        name("NUM/", 0x6F, true);
        name("NUM.", 0x6E, true);
        name("INS", 0x2D, true);
        name("INSERT", 0x2D, false);
        name("DEL", 0x2E, true);
        name("DELETE", 0x2E, false);
        name("HOME", 0x24, true);
        name("END", 0x23, true);
        name("PGUP", 0x21, true);
        name("PAGEUP", 0x21, false);
        name("PGDN", 0x22, true);
        name("PAGEDOWN", 0x22, false);
        name("SHIFT", 0x10, true);
        name("CTRL", 0x11, true);
        name("CONTROL", 0x11, false);
        name("ALT", 0x12, true);
        name("TAB", 0x09, true);
        name("SPACE", 0x20, true);
        name("SPASI", 0x20, false);
        name("ENTER", 0x0D, true);
        name("RETURN", 0x0D, false);
        name("ENT", 0x0D, false);
        name("BACK", 0x08, true);
        name("BACKSPACE", 0x08, false);
        name("ESC", 0x1B, true);
        name("ESCAPE", 0x1B, false);
        name("CAPS", 0x14, true);
        name("CAPSLOCK", 0x14, false);
        name("UP", 0x26, true);
        name("DOWN", 0x28, true);
        name("LEFT", 0x25, true);
        name("RIGHT", 0x27, true);
        name("`", 0xC0, true);
        name("-", 0xBD, true);
        name("=", 0xBB, true);
        name("[", 0xDB, true);
        name("]", 0xDD, true);
        name("\\", 0xDC, true);
        name(";", 0xBA, true);
        name("'", 0xDE, true);
        name(",", 0xBC, true);
        name(".", 0xBE, true);
        name("/", 0xBF, true);
    }

    /** A key's virtual key code by its name (any case), or -1. */
    static int keyCode(String token) {
        if (token == null)
            return -1;
        Integer vk = NAMES.get(token.trim().toUpperCase(Locale.ROOT));
        return vk == null ? -1 : vk;
    }

    /** A virtual key's short name ("NUM5", "F4", "SHIFT"), or "?" */
    static String keyName(int vk) {
        String name = LABELS.get(vk);
        return name == null ? "?" : name;
    }

    /**
     * The tokens of a key text: split at '+' and spaces, except NUM+ (and a lone '+' after NUM). "S+T+M" and "S T M"
     * give S, T, M; "NUM+ + 1" gives NUM+, 1.
     */
    static List<String> tokens(String text) {
        List<String> out = new ArrayList<String>();
        if (text == null)
            return out;
        StringBuilder current = new StringBuilder();
        for (int i = 0; i < text.length(); i++) {
            char c = text.charAt(i);
            if (c == '+' && current.toString().toUpperCase(Locale.ROOT).equals("NUM")) {
                current.append(c);
                continue;
            }
            if (c == '+' || Character.isWhitespace(c)) {
                if (current.length() > 0)
                    out.add(current.toString());
                current.setLength(0);
                continue;
            }
            current.append(c);
        }
        if (current.length() > 0)
            out.add(current.toString());
        return out;
    }

    /** What went wrong with the last parse (shown in the dialog), or null. */
    static final class Result {
        final FloatingShortcut shortcut;
        final String error;

        Result(FloatingShortcut shortcut, String error) {
            this.shortcut = shortcut;
            this.error = error;
        }
    }

    /**
     * The dialog's fields as a shortcut at (x, y), or the reason they are not one. A SEQUENCE without '+' or spaces is
     * read letter by letter ("STM"); one with them by key names ("S+T+M", "F4 + 1").
     */
    static Result parse(int type, String keysText, String labelText, float x, float y) {
        String text = keysText == null ? "" : keysText.trim();
        if (text.isEmpty())
            return new Result(null, "Isi tombolnya dulu (contoh: STM, Z+1, 5, NUM5, F4)");
        List<String> names;
        if (type == SEQUENCE && text.indexOf('+') < 0 && !hasSpace(text) && keyCode(text) == -1) {
            names = new ArrayList<String>();
            for (int i = 0; i < text.length(); i++)
                names.add(String.valueOf(text.charAt(i)));
        } else {
            names = tokens(text);
        }
        if (names.isEmpty())
            return new Result(null, "Isi tombolnya dulu (contoh: STM, Z+1, 5, NUM5, F4)");
        if (type == SINGLE && names.size() != 1)
            return new Result(null, "Tombol Tunggal hanya satu tombol (pakai Combo untuk " + text + ")");
        int limit = type == SEQUENCE ? MAX_SEQUENCE : type == COMBO ? MAX_COMBO : 1;
        if (names.size() > limit)
            return new Result(null, "Paling banyak " + limit + " tombol");
        int[] keys = new int[names.size()];
        for (int i = 0; i < keys.length; i++) {
            keys[i] = keyCode(names.get(i));
            if (keys[i] < 0)
                return new Result(null, "Tombol tidak dikenal: " + names.get(i));
        }
        if (type == COMBO) {
            for (int i = 0; i < keys.length; i++)
                for (int j = i + 1; j < keys.length; j++)
                    if (keys[i] == keys[j])
                        return new Result(null, "Combo berisi tombol yang sama dua kali: " + keyName(keys[i]));
        }
        String label = cleanLabel(labelText);
        if (label.isEmpty())
            label = defaultLabel(type, keys);
        return new Result(new FloatingShortcut(type == SEQUENCE || type == COMBO ? type : SINGLE, keys, label, x, y),
                null);
    }

    /**
     * v1.1.0 (55) P03: the dialog's one field, the kind read from the text itself:
     * 1. one key's name (Z, 5, F4, NUM5, SHIFT, NUM+, ENTER): SINGLE, held while the finger stays;
     * 2. key names joined by '+' (Z+1, SHIFT+F, CTRL+P, S+T+M): COMBO, pressed together;
     * 3. letters and digits only (STM, NEONON, HESOYAM): SEQUENCE typed one by one;
     * 4. key names apart by spaces (F4 F5, S T M): SEQUENCE.
     * A shortcut saved by an older launcher keeps its saved kind (deserialize): its text is never read again here.
     */
    static Result parseAuto(String keysText, String labelText, float x, float y) {
        String text = keysText == null ? "" : keysText.trim();
        if (text.isEmpty())
            return new Result(null, "Isi tombolnya dulu (contoh: STM, NEONON, Z, SHIFT+F)");
        if (keyCode(text) != -1)
            return parse(SINGLE, text, labelText, x, y);
        if (text.indexOf('+') >= 0)
            return parse(COMBO, text, labelText, x, y);
        return parse(SEQUENCE, text, labelText, x, y);
    }

    private static boolean hasSpace(String text) {
        for (int i = 0; i < text.length(); i++)
            if (Character.isWhitespace(text.charAt(i)))
                return true;
        return false;
    }

    /** A label as the button shows it: no '|' or line breaks, at most MAX_LABEL characters. */
    static String cleanLabel(String text) {
        if (text == null)
            return "";
        StringBuilder out = new StringBuilder();
        for (int i = 0; i < text.length() && out.length() < MAX_LABEL; i++) {
            char c = text.charAt(i);
            if (c == '|' || c == '\n' || c == '\r' || c == '\t')
                continue;
            out.append(c);
        }
        return out.toString().trim();
    }

    /** STM for a sequence of letters, Z+1 for a combo, NUM5 for a single key; cut to MAX_LABEL. */
    static String defaultLabel(int type, int[] keys) {
        StringBuilder out = new StringBuilder();
        for (int i = 0; i < keys.length; i++) {
            String name = keyName(keys[i]);
            if (type == COMBO && i > 0)
                out.append('+');
            else if (type == SEQUENCE && i > 0 && (name.length() > 1 || keyName(keys[i - 1]).length() > 1))
                out.append(' ');
            out.append(name);
        }
        String label = out.toString();
        return label.length() > MAX_LABEL ? label.substring(0, MAX_LABEL) : label;
    }

    // ---- saving ---------------------------------------------------------------------------------------------------

    String serialize() {
        StringBuilder out = new StringBuilder();
        out.append(type).append('|').append(fraction(x)).append('|').append(fraction(y)).append('|')
                .append(cleanLabel(label)).append('|');
        for (int i = 0; i < keys.length; i++) {
            if (i > 0)
                out.append(',');
            out.append(keys[i]);
        }
        return out.toString();
    }

    private static String fraction(float v) {
        return String.format(Locale.ROOT, "%.4f", v);
    }

    /** One saved line, or null for a broken one. */
    static FloatingShortcut deserialize(String line) {
        if (line == null)
            return null;
        String[] parts = line.trim().split("\\|", -1);
        if (parts.length != 5)
            return null;
        try {
            int type = Integer.parseInt(parts[0].trim());
            if (type != SEQUENCE && type != COMBO && type != SINGLE)
                return null;
            float x = Float.parseFloat(parts[1].trim()), y = Float.parseFloat(parts[2].trim());
            if (Float.isNaN(x) || Float.isNaN(y))
                return null;
            String[] codes = parts[4].trim().split(",");
            int limit = type == SEQUENCE ? MAX_SEQUENCE : type == COMBO ? MAX_COMBO : 1;
            if (codes.length == 0 || codes.length > limit || parts[4].trim().isEmpty())
                return null;
            int[] keys = new int[codes.length];
            for (int i = 0; i < codes.length; i++) {
                keys[i] = Integer.parseInt(codes[i].trim());
                if (keys[i] <= 0 || keys[i] > 0xFF)
                    return null;
            }
            String label = cleanLabel(parts[3]);
            if (label.isEmpty())
                label = defaultLabel(type, keys);
            return new FloatingShortcut(type, keys, label, clamp01(x), clamp01(y));
        } catch (NumberFormatException e) {
            return null;
        }
    }

    /** The prefs' value: one shortcut a line, every one of them (v1.1.0: no cap). */
    static String encodeList(List<FloatingShortcut> list) {
        StringBuilder out = new StringBuilder();
        for (FloatingShortcut s : list) {
            if (out.length() > 0)
                out.append('\n');
            out.append(s.serialize());
        }
        return out.toString();
    }

    /** Every readable line, in order (v1.1.0: no cap); a broken line is skipped, the rest kept (brokenLines). */
    static List<FloatingShortcut> decodeList(String text) {
        List<FloatingShortcut> out = new ArrayList<FloatingShortcut>();
        if (text == null)
            return out;
        for (String line : text.split("\n")) {
            FloatingShortcut s = deserialize(line);
            if (s != null)
                out.add(s);
        }
        return out;
    }

    /** v1.1.0 (55): the non-empty lines decodeList skipped as broken (reported, never silently dropped). */
    static int brokenLines(String text) {
        if (text == null)
            return 0;
        int broken = 0;
        for (String line : text.split("\n"))
            if (!line.trim().isEmpty() && deserialize(line) == null)
                broken++;
        return broken;
    }

    // ---- geometry (fractions and pixels; FloatingShortcutOverlay draws with these) ----------------------------------

    static float clamp01(float v) {
        return v < 0f ? 0f : v > 1f ? 1f : v;
    }

    /**
     * A centre (px) kept on the screen: halfW / halfH the button's half size, the left and right safe insets
     * (fractions of the width) kept clear. Returns {x, y} in pixels.
     */
    static float[] clampCentre(float x, float y, float halfW, float halfH, float w, float h, float insetLeft,
                               float insetRight) {
        float minX = insetLeft * w + halfW, maxX = w - insetRight * w - halfW;
        float minY = halfH, maxY = h - halfH;
        if (minX > maxX)
            minX = maxX = w * 0.5f;
        if (minY > maxY)
            minY = maxY = h * 0.5f;
        return new float[]{Math.max(minX, Math.min(maxX, x)), Math.max(minY, Math.min(maxY, y))};
    }

    /** The trash's centre and radius (px) on a w x h screen: top middle, under the camera and pause buttons. */
    static float[] trash(float w, float h) {
        float unit = Math.min(w, h);
        return new float[]{w * 0.5f, h * 0.24f, unit * 0.075f};
    }

    /** A finger at (x, y) is over the trash (a little past its edge counts, for a thumb). */
    static boolean overTrash(float x, float y, float w, float h) {
        float[] t = trash(w, h);
        float dx = x - t[0], dy = y - t[1], r = t[2] * 1.35f;
        return dx * dx + dy * dy <= r * r;
    }

    /** A finger has moved far enough from where it landed to drag the button rather than press it. */
    static boolean pastDragSlop(float downX, float downY, float x, float y, float unit) {
        float slop = unit * 0.025f;
        float dx = x - downX, dy = y - downY;
        return dx * dx + dy * dy > slop * slop;
    }
}
