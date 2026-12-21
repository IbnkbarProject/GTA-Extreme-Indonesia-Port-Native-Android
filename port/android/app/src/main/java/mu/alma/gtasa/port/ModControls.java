package mu.alma.gtasa.port;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/**
 * The shortcuts of the CLEO drawer (controls_cleo.ini), the key names they use, and what
 * DYOM's text input can take. Plain Java, no Android classes.
 *
 * <pre>
 * [Group]
 * pack = modloader folder        (optional)
 * file = script.cs, other.cs     (optional, v1.0.0: the rows hide when none of these scripts is in the game)
 * Label = CTRL+C                 keys held together
 * Label = pad:L1+L2              pad buttons held together
 * Label = cheat:SUSANO           a word typed into the game's cheat string
 * </pre>
 */
final class ModControls {

    static final String FILE = "controls_cleo.ini";

    static final int KEYS = 0, PAD = 1, CHEAT = 2;

    // Windows virtual keys
    static final int VK_RBUTTON = 0x02, VK_BACK = 0x08, VK_TAB = 0x09, VK_RETURN = 0x0D;
    static final int VK_SHIFT = 0x10, VK_CONTROL = 0x11, VK_CAPITAL = 0x14, VK_SPACE = 0x20;
    static final int VK_END = 0x23, VK_LEFT = 0x25, VK_UP = 0x26, VK_RIGHT = 0x27, VK_DOWN = 0x28;

    // pad buttons, numbered as the scripts number them (00E1)
    /** skin_o.cs's two combos (its @2 -= 1 and += 1), as rows of the CLEO menu. */
    static final String SKIN_PREVIOUS_LABEL = "Skin Sebelumnya (L1+L2)", SKIN_NEXT_LABEL = "Skin Berikutnya (L1+R2)";
    static final String SKIN_PREVIOUS = SKIN_PREVIOUS_LABEL + " = pad:L1+L2";
    static final String SKIN_NEXT = SKIN_NEXT_LABEL + " = pad:L1+R2";
    /**
     * v1.0.1: skin_o.cs's skin screen. Its 0x0FB2 test (L1 and L2) goes to 0x12D1: wait 0, then 0x12D8 tests L2 and R2
     * and jumps to 0x1609, the full screen selector (its camera, then Cross, Circle, Square, Triangle, L3 and R3 from
     * 0x16A5 on; it never tests L1, L2 or R2, so the three held a little longer do nothing there).
     */
    static final String SKIN_SELECTOR_LABEL = "Skin Selector Menu (L1+L2+R2)";
    static final String SKIN_SELECTOR = SKIN_SELECTOR_LABEL + " = pad:L1+L2+R2";
    /** What fix 3 seeded for the same two rows, renamed in a seeded file (GameFolder.seedControls). */
    static final String[][] RENAMED_ROWS = {
            {"Skin menu L1+L2 = pad:L1+L2", SKIN_PREVIOUS},
            {"Skin menu L1+R2 = pad:L1+R2", SKIN_NEXT},
    };

    static final int L1 = 4, L2 = 5, R1 = 6, R2 = 7, DPAD_UP = 8, DPAD_DOWN = 9, DPAD_LEFT = 10,
            DPAD_RIGHT = 11, SQUARE = 14, TRIANGLE = 15, CROSS = 16, CIRCLE = 17, L3 = 18, R3 = 19;

    private static final String[] PAD_NAMES = {
            "L1", "L2", "R1", "R2", "UP", "DOWN", "LEFT", "RIGHT",
            "SQUARE", "TRIANGLE", "CROSS", "CIRCLE", "L3", "R3",
    };
    private static final int[] PAD_IDS = {
            L1, L2, R1, R2, DPAD_UP, DPAD_DOWN, DPAD_LEFT, DPAD_RIGHT,
            SQUARE, TRIANGLE, CROSS, CIRCLE, L3, R3,
    };

    private static final String[] KEY_NAMES = {
            "LMB", "RMB", "MMB", "BACKSPACE", "TAB", "ENTER", "SHIFT", "CTRL", "ALT", "CAPS",
            "ESC", "SPACE", "PAGEUP", "PAGEDOWN", "END", "HOME", "LEFT", "UP", "RIGHT", "DOWN",
            "INSERT", "DELETE", "COMMA", "PERIOD", "TILDE",
    };
    private static final int[] KEY_CODES = {
            0x01, 0x02, 0x04, 0x08, 0x09, 0x0D, 0x10, 0x11, 0x12, 0x14,
            0x1B, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28,
            0x2D, 0x2E, 0xBC, 0xBE, 0xC0,
    };

    static final int MAX_PARTS = 8;

    static final class Shortcut {
        final String label;
        final int type;
        final int[] codes;   // virtual keys or pad buttons
        boolean detectedAction; // positive switch in a complete walk or a documented binding
        boolean candidate; // positive contextual keyboard read, purpose unknown
        boolean documented;
        final String word;   // the cheat word
        String hint = "";    // the keys as the menu shows them: "Ctrl+C", "L1+L2", "kode BALAP"
        String source;       // v1.0.0: the script that reads it (lower case), or null when not known

        Shortcut(String label, int type, int[] codes, String word) {
            this.label = label;
            this.type = type;
            this.codes = codes;
            this.word = word;
        }
    }

    static final class Group {
        final String name;
        String pack;         // the modloader folder the scripts are in, or null
        String file;         // v1.0.0: "file =", the scripts the group's rows need (lower case, comma separated)
        final List<Shortcut> items = new ArrayList<Shortcut>();

        Group(String name) {
            this.name = name;
        }
    }

    static final class Config {
        final List<Group> groups = new ArrayList<Group>();
        final List<String> errors = new ArrayList<String>();

        int count() {
            int count = 0;
            for (Group group : groups)
                count += group.items.size();
            return count;
        }
    }

    private ModControls() {
    }

    /** The virtual key a name stands for: a letter, a digit, F1-F12, 0xNN or a KEY_NAMES one; or -1. */
    static int keyCode(String name) {
        String key = name.trim().toUpperCase(Locale.ROOT);
        if (key.length() == 1) {
            char c = key.charAt(0);
            return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ? c : -1;
        }
        for (int i = 0; i < KEY_NAMES.length; i++) {
            if (KEY_NAMES[i].equals(key))
                return KEY_CODES[i];
        }
        try {
            if (key.startsWith("0X")) {
                int code = Integer.parseInt(key.substring(2), 16);
                return code > 0 && code < 256 ? code : -1;
            }
            if (key.startsWith("F")) {
                int number = Integer.parseInt(key.substring(1));
                return number >= 1 && number <= 12 ? 0x6F + number : -1;
            }
        } catch (NumberFormatException e) {
            return -1;
        }
        return -1;
    }

    static int padButton(String name) {
        String key = name.trim().toUpperCase(Locale.ROOT);
        for (int i = 0; i < PAD_NAMES.length; i++) {
            if (PAD_NAMES[i].equals(key))
                return PAD_IDS[i];
        }
        return -1;
    }

    static Config parse(String text) {
        Config config = new Config();
        Group group = null;
        int number = 0;
        if (text.startsWith("﻿"))
            text = text.substring(1);
        for (String raw : text.split("\n", -1)) {
            number++;
            String line = raw.trim();
            if (line.isEmpty() || line.startsWith(";") || line.startsWith("#"))
                continue;
            if (line.startsWith("[")) {
                int end = line.indexOf(']');
                if (end < 2) {
                    config.errors.add("line " + number + ": bad group");
                    group = null;
                } else {
                    group = new Group(line.substring(1, end).trim());
                    config.groups.add(group);
                }
                continue;
            }
            int equals = line.indexOf('=');
            String label = equals < 0 ? "" : line.substring(0, equals).trim();
            String value = equals < 0 ? "" : line.substring(equals + 1).trim();
            if (label.isEmpty() || value.isEmpty()) {
                config.errors.add("line " + number + ": not \"Label = keys\"");
                continue;
            }
            if (group == null) {
                config.errors.add("line " + number + ": no [group] above it");
                continue;
            }
            if (label.equalsIgnoreCase("pack")) {
                group.pack = value;
                continue;
            }
            if (label.equalsIgnoreCase("file")) {
                group.file = value.toLowerCase(Locale.ROOT);
                continue;
            }
            Shortcut shortcut = shortcut(label, value);
            if (shortcut == null)
                config.errors.add("line " + number + ": unknown action \"" + value + "\"");
            else
                group.items.add(shortcut);
        }
        return config;
    }

    static Shortcut shortcut(String label, String value) {
        String lower = value.toLowerCase(Locale.ROOT);
        if (lower.startsWith("cheat:")) {
            String word = value.substring(6).trim().toUpperCase(Locale.ROOT);
            // the game keeps 29 typed characters
            if (!word.matches("[A-Z0-9]{1,29}"))
                return null;
            Shortcut cheat = new Shortcut(label, CHEAT, new int[0], word);
            cheat.hint = "kode " + word;
            return cheat;
        }
        boolean pad = lower.startsWith("pad:");
        String[] parts = (pad ? value.substring(4) : value).split("\\+", -1);
        if (parts.length > MAX_PARTS)
            return null;
        int[] codes = new int[parts.length];
        for (int i = 0; i < parts.length; i++) {
            codes[i] = pad ? padButton(parts[i]) : keyCode(parts[i]);
            if (codes[i] < 0)
                return null;
        }
        Shortcut made = new Shortcut(label, pad ? PAD : KEYS, codes, null);
        StringBuilder hint = new StringBuilder();
        for (String part : parts) {
            if (hint.length() > 0)
                hint.append('+');
            hint.append(prettyKey(part.trim(), pad));
        }
        made.hint = hint.toString();
        return made;
    }

    /** v1.0.0: a virtual key's name as controls_cleo.ini writes it (CTRL, A, F5, 0x5B). */
    static String keyName(int code) {
        if ((code >= 'A' && code <= 'Z') || (code >= '0' && code <= '9'))
            return String.valueOf((char) code);
        if (code >= 0x70 && code <= 0x7B)
            return "F" + (code - 0x6F);
        for (int i = 0; i < KEY_CODES.length; i++) {
            if (KEY_CODES[i] == code)
                return KEY_NAMES[i];
        }
        if (code == 0xA0 || code == 0xA1)
            return "SHIFT";
        if (code == 0xA2 || code == 0xA3)
            return "CTRL";
        if (code == 0xA4 || code == 0xA5)
            return "ALT";
        return String.format(Locale.ROOT, "0x%02X", code);
    }

    /** v1.0.0: a pad button's name as controls_cleo.ini writes it (L1, CROSS), or null. */
    static String padName(int button) {
        for (int i = 0; i < PAD_IDS.length; i++) {
            if (PAD_IDS[i] == button)
                return PAD_NAMES[i];
        }
        return null;
    }

    /**
     * v1.0.0: the v7.1 script each built-in row of defaultText() is read from (CleoAutoScanner found the same key
     * test in that script of the v7.1 folder). A row whose script is gone from the game hides; a row not listed here
     * always shows, so nothing is hidden by a guess. Labels are the rows' own.
     */
    static final String[][] DEFAULT_SOURCES = {
            {"Cheat menu", "cheat indonesia.cs"},
            {"Mission selector (on foot)", "mission selector.cs"},
            {"Abort mission (hold 3 s)", "mission selector.cs"},
            {"Vehicle spawner (on foot)", "vehiclespawner.cs"},
            {"Teleport to marker", "teleport_to_marker.cs"},
            {"Skin Sebelumnya (L1+L2)", "skin_o.cs"},
            {"Skin Berikutnya (L1+R2)", "skin_o.cs"},
            {SKIN_SELECTOR_LABEL, "skin_o.cs"},
            {"Laptop (holding the bat)", "laptop 1.cs,laptop 2.cs"},
            {"Tawuran", "tawuran.cs"},
            {"Tawuran select", "tawuran.cs"},
            {"Horse", "kuda.cs"},
            {"Warp into car", "into_car.cs"},
            {"Remove weapon", "hapus senjata.cs"},
            {"Super cars (in car)", "carssuper.cs"},
            {"Prototype power", "prototype by naufal irfan.cs"},
            {"Prototype TAB", "prototype by naufal irfan.cs"},
            {"Prototype CTRL", "prototype by naufal irfan.cs"},
            {"Contrail AT400", "ai - at400 contrail.cs"},
            {"Contrail Andromeda", "ai - andromeda contrail.cs"},
            {"Contrail Shamal", "ai - shamal contrail.cs"},
            {"Chibaku tensei", "chibaku tensei.cs,chibaku tense.cs"},
    };

    /** The scripts a row needs (lower case, comma separated): its own source, its group's "file =", or null. */
    static String sourceOf(Group group, Shortcut shortcut) {
        if (shortcut.source != null)
            return shortcut.source;
        if (group.file != null && !group.file.isEmpty())
            return group.file;
        for (String[] row : DEFAULT_SOURCES) {
            if (row[0].equalsIgnoreCase(shortcut.label))
                return row[1];
        }
        return null;
    }

    /**
     * Whether a row shows: true unless its scripts are known and none of them is in present (lower-case file names of
     * the scripts the game loads). present null: the folder could not be read, so everything shows.
     */
    static boolean sourcePresent(String sources, java.util.Set<String> present) {
        if (sources == null || present == null)
            return true;
        for (String one : sources.split(",")) {
            if (present.contains(one.trim().toLowerCase(Locale.ROOT)))
                return true;
        }
        return false;
    }

    /**
     * v1.0.1: the text with SKIN_SELECTOR added under the skin rows of a file an older launcher seeded, once: nothing
     * when a row of that label, or any pad:L1+L2+R2 row in any order, is there already (commented out too), or when
     * neither skin row of the [Menus] seed (by label) is (the player took them out). The new line goes right after the last of the two skin rows, with
     * the file's own line ending; every other line stays as it is. Returns text itself when nothing is added.
     */
    static String withSkinSelector(String text) {
        String[] lines = text.split("\n", -1);
        int after = -1;
        for (int i = 0; i < lines.length; i++) {
            String line = lines[i].trim();
            if (line.startsWith("\uFEFF"))
                line = line.substring(1).trim();
            // a row the player commented out (; or #) counts as there: it stays off
            boolean comment = line.startsWith(";") || line.startsWith("#");
            if (comment)
                line = line.substring(1).trim();
            int equals = line.indexOf('=');
            if (equals <= 0)
                continue;
            String label = line.substring(0, equals).trim();
            String value = line.substring(equals + 1).trim();
            if (label.equalsIgnoreCase(SKIN_SELECTOR_LABEL) || isSelectorCombo(value))
                return text;
            if (!comment && (label.equalsIgnoreCase(SKIN_PREVIOUS_LABEL) || label.equalsIgnoreCase(SKIN_NEXT_LABEL)))
                after = i;
        }
        if (after < 0)
            return text;
        boolean last = after == lines.length - 1;
        // the skin row's own ending; the file's when that row is the last line and has none
        String ending = lines[after].endsWith("\r") || (last && text.contains("\r\n")) ? "\r\n" : "\n";
        StringBuilder out = new StringBuilder(text.length() + SKIN_SELECTOR.length() + 2);
        for (int i = 0; i < lines.length; i++) {
            if (i > 0)
                out.append('\n');
            out.append(lines[i]);
            if (i != after)
                continue;
            if (last)
                out.append(ending).append(SKIN_SELECTOR);
            else
                out.append('\n').append(SKIN_SELECTOR).append(ending.length() == 2 ? "\r" : "");
        }
        return out.toString();
    }

    /** Whether a row's value is pad:L1+L2+R2, in any order and case. */
    private static boolean isSelectorCombo(String value) {
        Shortcut shortcut = shortcut("x", value);
        if (shortcut == null || shortcut.type != PAD || shortcut.codes.length != 3)
            return false;
        boolean l1 = false, l2 = false, r2 = false;
        for (int code : shortcut.codes) {
            l1 |= code == L1;
            l2 |= code == L2;
            r2 |= code == R2;
        }
        return l1 && l2 && r2;
    }

    /** "CTRL" as "Ctrl", "c" as "C", pad names as they are (L1, R2, CROSS). */
    static String prettyKey(String name, boolean pad) {
        String upper = name.toUpperCase(Locale.ROOT);
        if (pad || upper.length() <= 1 || upper.matches("F[0-9]+|0X[0-9A-F]+|LMB|RMB|MMB|ESC"))
            return upper;
        return upper.charAt(0) + upper.substring(1).toLowerCase(Locale.ROOT);
    }

    /** What DYOM's input loop can write: the rest of a text is left out. */
    private static final String DYOM_SYMBOLS = " )!+?$%:/'(,.~";

    static boolean dyomTypeable(char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                || DYOM_SYMBOLS.indexOf(c) >= 0;
    }

    /** text without what DYOM cannot write; the characters left out are added to dropped once each. */
    static String dyomText(String text, StringBuilder dropped) {
        StringBuilder out = new StringBuilder();
        for (int i = 0; i < text.length(); i++) {
            char c = text.charAt(i);
            if (c == '\n' || c == '\r' || c == '\t')
                c = ' ';
            if (dyomTypeable(c))
                out.append(c);
            else if (dropped.indexOf(String.valueOf(c)) < 0)
                dropped.append(c);
        }
        return out.toString();
    }

    /*
     * The file written when the game folder has none. Every entry is the condition the v7.1
     * script itself tests (0AB0, 00E1 or 0ADC), read from its code.
     */
    static String defaultText() {
        String[] lines = {
                "; Shortcuts for the CLEO button of the on-screen controls.",
                "; Label = keys held together (CTRL+C), pad:buttons (pad:L1+L2) or cheat:WORD.",
                "; Keys: A-Z 0-9 F1-F12 CTRL SHIFT ALT TAB ENTER BACKSPACE SPACE END HOME CAPS",
                ";       UP DOWN LEFT RIGHT RMB LMB COMMA PERIOD ESC, or 0x41 style.",
                "; \"pack =\" names the modloader folder that must be on. Delete this file to get it back.",
                "",
                "[Menus]",
                "Cheat menu = CTRL+C",
                "Mission selector (on foot) = CTRL+M",
                "Abort mission (hold 3 s) = END",
                "Vehicle spawner (on foot) = 7",
                "Teleport to marker = Y+X",
                // skin_o.cs: L1+L2 then L2 let go is the previous skin, L1+R2 then R2 the next
                SKIN_PREVIOUS,
                SKIN_NEXT,
                // v1.0.1: L1+L2 with R2 as well, held over two frames, is its skin screen
                SKIN_SELECTOR,
                "",
                "[Selfie]",
                "pack = Mod Selfie",
                "Selfie = END",
                "Screenshot = HOME",
                "",
                "[Sholat]",
                "pack = SPBU + Sholat",
                "Sholat = J+M",
                "",
                "[Balap Pocong]",
                "pack = Balap Pocong",
                "Start race = cheat:BALAP",
                "",
                "[Mods]",
                "Laptop (holding the bat) = ALT",
                "Tawuran = T+U",
                "Tawuran select = SHIFT",
                "Horse = TAB+K",
                "Warp into car = U",
                "Remove weapon = 9",
                "Super cars (in car) = 2+3",
                "Prototype power = E",
                "Prototype TAB = TAB",
                "Prototype CTRL = CTRL",
                "Contrail AT400 = H+1",
                "Contrail Andromeda = H+2",
                "Contrail Shamal = H+4",
                "",
                "[Speedometer]",
                "pack = Spedometer Indo",
                "Speedometer switch = C+ALT",
                "",
                "[Jutsu]",
                "pack = Madara Uchia Jutsu Pack",
                "Katon 1 = 1",
                "Katon 2 = 2",
                "Katon 3 / Ivkyo = 3",
                "Triple air katon = 4",
                "Doton = 5",
                "Suiton = 6",
                "Raiton = 7",
                "Katon = 8",
                "Fuuton = 9",
                "Fuuton T = T",
                "Gouka mekkyaku 2 = BACKSPACE",
                "Air katon = RMB+X",
                "Katon clones = RMB+C",
                "Gouka mekkyaku = RMB+J",
                "Mokuton jukai = RMB+V",
                "Mokuton kajukai = RMB+K",
                "Mokuton mass = RMB+G",
                "Doton tensei = RMB+Z",
                "Tengai shinsei RMB = RMB",
                "Tengai shinsei H = H",
                "Shinra tensei = COMMA",
                "Shinra tensei 2 = PERIOD",
                "Bansho tein = B",
                "Bansho tein TAB = TAB",
                "Bijuudama = 0",
                "",
                "[Susano and combos]",
                "pack = Madara Uchia Jutsu Pack",
                "Susano start = cheat:SUSANO",
                "Susano F = F",
                "Susano G = G",
                "Susano H = H",
                "Susano R = R",
                "Susano 2 = M+N",
                "Chibaku tensei = I+O",
                "Chibaku (word) = cheat:TO",
                "Combo mode = cheat:COMBO",
                "Combo attack R = R",
                "Kami no chikara = cheat:JKL",
                "Volar = cheat:VOLAR",
        };
        StringBuilder out = new StringBuilder();
        for (String line : lines)
            out.append(line).append("\r\n");
        return out.toString();
    }
}
