package mu.alma.gtasa.port;

/**
 * The launcher home's words, kept apart from the views so a host test can read them: the title, the by-line, the
 * cards' lines, the footer and the PLAY button's label, and the credits.
 */
final class LauncherText {
    static final String TITLE = "GTA EXTREME INDONESIA";
    static final String BYLINE = "by IbnkbarProject";
    static final String CARD_MODS = "MODS";
    static final String CARD_SETTINGS = "SETTINGS";

    /** ABOUT's credits: who made what, nothing else. */
    static final String[][] CREDITS = {
            {"IbnkbarProject", "Modder Launcher & Android Port"},
            {"Naufal Irfan", "GTA Extreme Indonesia v7.1"},
            {"Base on Launcher", "github.com/Yexclsv25/gtasa-pc-matching"},
    };

    private LauncherText() {
    }

    /** The footer's first line: "v1.0.0 • Launcher GTAIND". */
    static String footerVersion(String version) {
        return ("EOL".equals(version) ? "EOL (End of Life)" : "v" + version) + " • Launcher GTAIND";
    }

    /** The footer's second line: "Ready • 75 CLEO • 7 packs", or what setup still needs. */
    static String footerStatus(boolean access, boolean files, int cleo, int packsOn) {
        if (files)
            return "Ready • " + cleo + " CLEO • " + packsOn + (packsOn == 1 ? " pack" : " packs");
        return access ? "Game folder not found: set it in SETTINGS" : "Storage access needed to find the game";
    }

    /** The MODS card: "7/8 Packs • 75 CLEO". */
    static String modsCard(boolean files, int packsOn, int packsTotal, int cleo) {
        return files ? packsOn + "/" + packsTotal + " Packs • " + cleo + " CLEO" : "Game folder not set up";
    }

    /** The SETTINGS card: "DYOM Ready • 320 MB" (the streaming budget the game will run with). */
    static String settingsCard(boolean files, boolean dyom, int streamingMb) {
        if (!files)
            return "Streaming " + streamingMb + " MB";
        return (dyom ? "DYOM Ready" : "DYOM missing") + " • " + streamingMb + " MB";
    }

    /** The only button on the home's bottom bar. */
    static String playLabel(boolean access, boolean files) {
        return files ? "PLAY" : access ? "SET FOLDER" : "GRANT ACCESS";
    }
}
