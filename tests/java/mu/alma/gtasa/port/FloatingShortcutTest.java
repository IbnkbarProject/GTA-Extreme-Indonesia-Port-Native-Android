// PRODUCTION: FloatingShortcut.java
package mu.alma.gtasa.port;

import java.util.ArrayList;
import java.util.List;

/** REG-047 Floating shortcuts, REG-048 Keyboard shortcuts, REG-076 legacy shortcut migration (serialized types kept). */
public final class FloatingShortcutTest {
    public static void main(String[] args) {
        Check.begin("mouse buttons and pinned combinations", "REG-047");
        for (String key : new String[]{"LMB", "rmb", "RMB+LMB", "RMB+X", "CTRL+LMB"}) {
            FloatingShortcut pin = FloatingShortcut.parseAuto(key, "", 0.5f, 0.5f).shortcut;
            Check.that(pin != null, key);
            if (pin == null) continue;
            Check.eq(pin.type, key.contains("+") ? FloatingShortcut.COMBO : FloatingShortcut.SINGLE, key);
            Check.eq(pin.keys[0], key.startsWith("CTRL") ? 17 : key.startsWith("L") ? 1 : 2, key);
            if (key.endsWith("+LMB")) Check.eq(pin.keys[1], 1, key);
            FloatingShortcut loaded = FloatingShortcut.deserialize(pin.serialize());
            Check.that(loaded != null && loaded.type == pin.type &&
                    java.util.Arrays.equals(pin.keys, loaded.keys), "reload " + key);
        }
        Check.begin("sequence letters, combo, single and NUM+ tokens", "REG-047,REG-048");
        FloatingShortcut.Result r = FloatingShortcut.parse(FloatingShortcut.SEQUENCE, "STM", "", 0.5f, 0.5f);
        Check.that(r.shortcut != null && r.shortcut.keys.length == 3, "STM is three keys");
        Check.eq(r.shortcut.type, FloatingShortcut.SEQUENCE, "STM type");
        r = FloatingShortcut.parse(FloatingShortcut.COMBO, "Z+1", "", 0.5f, 0.5f);
        Check.that(r.shortcut != null && r.shortcut.keys.length == 2, "Z+1 is two keys");
        r = FloatingShortcut.parse(FloatingShortcut.SINGLE, "NUM5", "", 0.5f, 0.5f);
        Check.that(r.shortcut != null && r.shortcut.keys.length == 1, "NUM5 single");
        List<String> t = FloatingShortcut.tokens("NUM+ + 1");
        Check.eq(t.size(), 2, "NUM+ + 1 tokens");
        Check.eq(t.get(0), "NUM+", "NUM+ kept whole");

        Check.begin("errors: empty, unknown key, duplicate in combo, too many keys", "REG-047");
        Check.that(FloatingShortcut.parse(FloatingShortcut.SEQUENCE, "  ", "", 0, 0).error != null, "empty");
        Check.that(FloatingShortcut.parse(FloatingShortcut.COMBO, "Z+QQQ", "", 0, 0).error != null, "unknown");
        Check.that(FloatingShortcut.parse(FloatingShortcut.COMBO, "Z+Z", "", 0, 0).error != null, "duplicate");
        Check.that(FloatingShortcut.parse(FloatingShortcut.SINGLE, "A+B", "", 0, 0).error != null, "single of two");
        StringBuilder many = new StringBuilder();
        for (int i = 0; i < FloatingShortcut.MAX_SEQUENCE + 1; i++)
            many.append('A');
        Check.that(FloatingShortcut.parse(FloatingShortcut.SEQUENCE, many.toString(), "", 0, 0).error != null,
                "sequence over its limit");

        Check.begin("labels are cleaned and cut", "REG-047");
        Check.eq(FloatingShortcut.cleanLabel("a|b\nc"), "abc", "separators dropped");
        Check.that(FloatingShortcut.cleanLabel("0123456789ABCDEF").length() <= FloatingShortcut.MAX_LABEL, "cut");

        Check.begin("serialize/deserialize keeps type, keys, label and place", "REG-047,REG-076");
        FloatingShortcut s = FloatingShortcut.parse(FloatingShortcut.COMBO, "SHIFT+F", "Lari", 0.25f, 0.75f).shortcut;
        FloatingShortcut back = FloatingShortcut.deserialize(s.serialize());
        Check.that(back != null, "round trip");
        Check.eq(back.type, FloatingShortcut.COMBO, "type kept");
        Check.eq(back.label, "Lari", "label kept");
        Check.that(Math.abs(back.x - 0.25f) < 1e-3 && Math.abs(back.y - 0.75f) < 1e-3, "place kept");
        Check.that(java.util.Arrays.equals(back.keys, s.keys), "keys kept");

        Check.begin("legacy lines: the stored type is kept, broken lines are dropped", "REG-076");
        FloatingShortcut seq = FloatingShortcut.deserialize("0|0.5000|0.5000|STM|83,84,77");
        Check.that(seq != null && seq.type == FloatingShortcut.SEQUENCE, "legacy sequence stays a sequence");
        Check.that(FloatingShortcut.deserialize("7|0.5|0.5|X|65") == null, "unknown type");
        Check.that(FloatingShortcut.deserialize("2|NaN|0.5|X|65") == null, "NaN place");
        Check.that(FloatingShortcut.deserialize("2|0.5|0.5|X|65,66") == null, "single with two keys");
        Check.that(FloatingShortcut.deserialize("2|0.5|0.5|X|999") == null, "key out of range");
        Check.that(FloatingShortcut.deserialize("garbage") == null, "garbage");
        FloatingShortcut clamped = FloatingShortcut.deserialize("2|1.7|-3|X|65");
        Check.that(clamped != null && clamped.x == 1f && clamped.y == 0f, "place clamped to the screen");

        Check.begin("list round trip of the shortcuts the limit allows", "REG-047");
        List<FloatingShortcut> list = new ArrayList<FloatingShortcut>();
        for (int i = 0; i < 10; i++)
            list.add(FloatingShortcut.parse(FloatingShortcut.SINGLE, "F" + (i + 1), "", 0.1f * i, 0.5f).shortcut);
        List<FloatingShortcut> decoded = FloatingShortcut.decodeList(FloatingShortcut.encodeList(list));
        Check.eq(decoded.size(), 10, "ten kept");
        Check.eq(FloatingShortcut.decodeList("bad\n" + list.get(0).serialize()).size(), 1, "a broken line skipped");
        Check.eq(FloatingShortcut.decodeList(null).size(), 0, "null text");

        Check.finish("FloatingShortcutTest");
    }
}
