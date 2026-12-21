package mu.alma.gtasa.port;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;

/**
 * v1.1.0 (55) P12 (REG-200, XF-06, XF-40): each installation of the Game Library keeps its own port.log. Up to 54 the
 * game opened port.log in the default gtaind folder before it read the launcher's folder, so another installation's
 * sessions were written there; ABOUT's KIRIM PORT.LOG then sent whichever file was longer. Now the log opens in the
 * active installation's folder (the default one only when that cannot be written) and ABOUT sends the active one.
 */
public class InstallationLogTest {
    static final String SRC = System.getProperty("gtaind.javasrc", "port/android/app/src/main/java");

    static String read(String path) throws Exception {
        return new String(Files.readAllBytes(Paths.get(path)), StandardCharsets.UTF_8).replace("\r\n", "\n");
    }

    public static void main(String[] args) throws Exception {
        Check.begin("the game opens port.log in the active installation's folder", "REG-200,XF-06");
        String main = read("port/android/app/src/main/cpp/main.c");
        int conf = main.indexOf("read_launcher_conf(internal, game, sizeof(game));");
        int chosen = main.indexOf("dir = game[0] ? game : GAME_DIR;", conf);
        int active = main.indexOf("port_log_open(dir);", chosen);
        int fallback = main.indexOf("port_log_open(GAME_DIR);", chosen);
        int first = main.indexOf("port_log_open(", main.indexOf("static void port_log_open(const char *dir)") + 40);
        Check.that(conf > 0 && chosen > conf && active > chosen, "after launcher.conf names the folder");
        Check.that(fallback > active, "the default folder only as the fallback, after the active one");
        Check.eq(first, active, "no port_log_open before the folder is known");
        int open = main.indexOf("static void port_log_open(const char *dir)");
        Check.that(main.indexOf("    if (port_log)\n        return;", open) < main.indexOf("port_log = fopen(", open),
                "a second open never moves an open log");

        Check.begin("ABOUT sends the active installation's port.log", "REG-200,XF-40");
        String gate = read(SRC + "/mu/alma/gtasa/port/GateActivity.java");
        int at = gate.indexOf("private File logFile() {");
        String body = gate.substring(at, gate.indexOf("\n    }\n", at));
        Check.that(body.contains("File inGame = new File(currentDir(), \"port.log\");"), "the active folder's file");
        Check.that(body.contains("if (inGame.isFile() && inGame.length() > 0)\n            return inGame;"),
                "used whenever it has anything");
        Check.that(!body.contains("inGame.length() >= fallback.length()"), "never the longer file of another folder");
        Check.that(gate.contains("report.setOnClickListener(v -> sendLog());"), "ABOUT still sends the log");
        Check.finish("InstallationLogTest");
    }
}
