// PRODUCTION: InputContract.java
package mu.alma.gtasa.port;

import java.io.IOException;
import java.lang.reflect.Field;
import java.lang.reflect.Modifier;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * REG-212: InputContract.java holds the native headers' numbers (native_state.h, native_actions.h, pad_owner.h);
 * REG-213: a snapshot's legacy word and capabilities are applied together, never an older frame (v56 correction 4).
 */
public final class InputContractTest {

    private static String read(String rel) {
        try {
            return new String(Files.readAllBytes(Paths.get(rel)), StandardCharsets.UTF_8).replace("\r", "");
        } catch (IOException e) {
            return "";
        }
    }

    /** "NAME = value" pairs of a C++ enum body: 1u << n, plain numbers, or one more than the last. */
    private static Map<String, Long> cppEnum(String header, String enumName) {
        Map<String, Long> out = new LinkedHashMap<String, Long>();
        int at = header.indexOf("enum " + enumName + "\n");
        if (at < 0)
            return out;
        int open = header.indexOf('{', at), close = header.indexOf("};", open);
        long next = 0;
        String body = header.substring(open + 1, close).replaceAll("//[^\n]*", "");
        for (String raw : body.split(",")) {
            String item = raw.trim();
            if (item.isEmpty())
                continue;
            String name = item, value = null;
            int eq = item.indexOf('=');
            if (eq >= 0) {
                name = item.substring(0, eq).trim();
                value = item.substring(eq + 1).trim();
            }
            long v = next;
            if (value != null) {
                Matcher shift = Pattern.compile("1u\\s*<<\\s*(\\d+)").matcher(value);
                if (shift.matches())
                    v = 1L << Integer.parseInt(shift.group(1));
                else
                    v = Long.parseLong(value);
            }
            out.put(name, v);
            next = v + 1;
        }
        return out;
    }

    private static int javaConst(String name) {
        try {
            Field f = InputContract.class.getDeclaredField(name);
            if (!Modifier.isStatic(f.getModifiers()))
                return Integer.MIN_VALUE;
            f.setAccessible(true);
            return f.getInt(null);
        } catch (ReflectiveOperationException e) {
            return Integer.MIN_VALUE;
        }
    }

    private static void sameNumbers(Map<String, Long> cpp, String javaPrefix, String cppPrefix, int expectCount) {
        Check.eq(cpp.size(), expectCount, cppPrefix + "* entries in the header");
        for (Map.Entry<String, Long> e : cpp.entrySet()) {
            String javaName = javaPrefix + e.getKey().substring(cppPrefix.length());
            Check.eq((long) javaConst(javaName), e.getValue(), javaName + " == native " + e.getKey());
        }
    }

    private static int[] fields(int version, int seq, int legacy, int caps, int category, int model) {
        return new int[]{version, seq, legacy, caps, category, model};
    }

    public static void main(String[] args) {
        String state = read("port/linux/platform/native_state.h");
        String actions = read("port/linux/platform/native_actions.h");
        String owners = read("port/linux/platform/pad_owner.h");

        Check.begin("InputContract.java matches the native headers", "REG-212");
        Check.that(!state.isEmpty() && !actions.isEmpty() && !owners.isEmpty(), "the three headers read");
        sameNumbers(cppEnum(state, "Cap"), "CAP_", "CAP_", 30);
        sameNumbers(cppEnum(state, "Category"), "CAT_", "CAT_", 10);
        sameNumbers(cppEnum(actions, "Action"), "ACT_", "ACT_", 32);
        sameNumbers(cppEnum(owners, "Owner"), "OWNER_", "OWNER_", 7);
        Check.that(state.contains("const int kVersion = " + InputContract.SNAPSHOT_VERSION + ";"), "snapshot version");
        Check.that(state.contains("const int kFields = " + InputContract.SNAPSHOT_FIELDS + ";"), "snapshot fields");
        Check.that(state.contains("const unsigned kLegacyMask = (1u << 18) - 1;"), "legacy bits 0-17");
        Check.eq(InputContract.LEGACY_MASK, (1 << 18) - 1, "Java legacy mask");
        // the field order Publisher writes
        String publish = state.substring(state.indexOf("Change Publish(const Snapshot &s)"));
        Check.that(publish.indexOf("&fields_[0], (int)kVersion") < publish.indexOf("&fields_[2], (int)s.legacy") &&
                publish.indexOf("&fields_[2], (int)s.legacy") < publish.indexOf("&fields_[3], (int)s.caps") &&
                publish.indexOf("&fields_[3], (int)s.caps") < publish.indexOf("&fields_[4], s.category") &&
                publish.indexOf("&fields_[4], s.category") < publish.indexOf("&fields_[5], s.model"), "field order");
        Check.eq(InputContract.F_VERSION, 0, "F_VERSION");
        Check.eq(InputContract.F_SEQ, 1, "F_SEQ");
        Check.eq(InputContract.F_LEGACY, 2, "F_LEGACY");
        Check.eq(InputContract.F_CAPS, 3, "F_CAPS");
        Check.eq(InputContract.F_CATEGORY, 4, "F_CATEGORY");
        Check.eq(InputContract.F_MODEL, 5, "F_MODEL");
        Check.eq(InputContract.MSG_LEGACY_STATE, 0x8001, "0x8001");
        Check.eq(InputContract.MSG_NATIVE_STATE, 0x8006, "0x8006");

        Check.begin("a snapshot's legacy word and capabilities come from one frame; older frames are dropped",
                "REG-213");
        InputContract.Snapshot s = InputContract.Snapshot.parse(
                fields(1, 7, 1 | (1 << 20), InputContract.CAP_DRIVER | InputContract.CAP_NOS, InputContract.CAT_CAR,
                        411));
        Check.that(s != null, "parsed");
        Check.eq(s.legacy, 1, "legacy bits above 17 dropped");
        Check.that(s.has(InputContract.CAP_NOS) && s.has(InputContract.CAP_DRIVER), "caps of the same frame");
        Check.that(!s.has(InputContract.CAP_JETPACK), "no jetpack");
        Check.eq(s.model, 411, "model");
        Check.that(InputContract.Snapshot.parse(fields(2, 7, 0, 0, 0, 0)) == null, "another version: not read");
        Check.that(InputContract.Snapshot.parse(new int[5]) == null, "a short array: not read");
        Check.that(InputContract.Snapshot.parse(null) == null, "null");

        InputContract.SnapshotGate gate = new InputContract.SnapshotGate();
        Check.that(gate.accept(s), "the first snapshot applies");
        Check.that(!gate.accept(s), "the same frame again: not twice");
        InputContract.Snapshot older = InputContract.Snapshot.parse(fields(1, 6, 0, 0, 0, -1));
        Check.that(!gate.accept(older), "an older frame (a message handled late) never comes back");
        InputContract.Snapshot newer = InputContract.Snapshot.parse(fields(1, 8, 0, InputContract.CAP_ON_FOOT, 0, -1));
        Check.that(gate.accept(newer), "a newer frame applies");
        InputContract.Snapshot wrapped = InputContract.Snapshot.parse(fields(1, Integer.MIN_VALUE, 0, 0, 0, -1));
        InputContract.SnapshotGate wrapGate = new InputContract.SnapshotGate();
        Check.that(wrapGate.accept(InputContract.Snapshot.parse(fields(1, Integer.MAX_VALUE, 0, 0, 0, -1))), "max");
        Check.that(wrapGate.accept(wrapped), "the sequence number wrapping is newer");
        InputContract.Snapshot only = InputContract.Snapshot.legacyOnly(8 | (1 << 25));
        Check.eq(only.legacy, 8, "legacy only: masked");
        Check.eq(only.caps, 0, "legacy only: nothing contextual");
        Check.that(gate.accept(only), "legacy only always applies");
        Check.that(gate.accept(newer), "and the next real snapshot applies after it, whatever its number");
        gate.reset();
        Check.that(gate.accept(older), "after a reset any number applies");

        Check.finish("InputContract");
    }
}
