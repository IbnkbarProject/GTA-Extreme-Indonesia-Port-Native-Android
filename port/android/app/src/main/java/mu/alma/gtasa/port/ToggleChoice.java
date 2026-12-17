package mu.alma.gtasa.port;

/**
 * v1.0.0 (v41): a row of chips in the in-game settings (InGameSettingsDialog): one of them is on. A switch is NYALA |
 * MATI, two chips as bright as a choice's (an android.widget.Switch drew almost nothing under the game's
 * Theme.NoTitleBar). A tap on the chip that is already on changes nothing. Pure Java, so the host tests run it.
 */
final class ToggleChoice {

    static final String ON = "1", OFF = "0";
    static final String[] LABELS = {"NYALA", "MATI"};
    static final String[] VALUES = {ON, OFF};

    private String current;

    ToggleChoice(String current) {
        this.current = current;
    }

    static ToggleChoice of(boolean on) {
        return new ToggleChoice(valueOf(on));
    }

    static String valueOf(boolean on) {
        return on ? ON : OFF;
    }

    static boolean isOn(String value) {
        return ON.equals(value);
    }

    String current() {
        return current;
    }

    /** A chip tapped: true when that changed the choice (then the setting is applied), false for the one on already. */
    boolean select(String value) {
        if (value == null || value.equals(current))
            return false;
        current = value;
        return true;
    }

    /** Whether the chip for value is drawn on. */
    boolean isSelected(String value) {
        return value != null && value.equals(current);
    }
}
