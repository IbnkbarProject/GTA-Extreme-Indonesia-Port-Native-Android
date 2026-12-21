package mu.alma.gtasa.port;

/**
 * v1.1.0 (55) P03: the keyboard panel's two layouts, QWERTY (the default) and NUM/FN. RINGKAS ("compact") is gone:
 * every key it had is on QWERTY or NUM/FN (Y and N still answer DYOM's menu through the D-pad, ModToolbar.letters),
 * and its two one-tap combinations (Y+N, CTRL+P) are a floating shortcut away ("Y+N", "CTRL+P" in + PIN). A saved
 * "compact", an empty or an unknown value all read as QWERTY. Pure: host-tested.
 */
final class KeyboardModes {
    static final String QWERTY = "qwerty", EXT = "ext";
    /** v1.0.0-v1.0.4's RINGKAS, only ever read (normalize) to move it to QWERTY. */
    static final String LEGACY_COMPACT = "compact";

    /** The layout a saved value means: NUM/FN for "ext", QWERTY for anything else. Idempotent. */
    static String normalize(String saved) {
        return EXT.equals(saved) ? EXT : QWERTY;
    }

    /** A saved value that must be written back as its normal form (once, at the launcher's start). */
    static boolean needsRewrite(String saved) {
        return saved != null && !saved.equals(normalize(saved));
    }

    private KeyboardModes() {
    }
}
