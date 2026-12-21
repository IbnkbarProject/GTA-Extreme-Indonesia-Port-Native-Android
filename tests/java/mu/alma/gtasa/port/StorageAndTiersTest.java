// PRODUCTION: GameFolder.java HudBackupStore.java LauncherSettings.java ModControls.java
package mu.alma.gtasa.port;

import java.io.File;
import java.nio.file.Files;
import java.util.HashMap;
import java.util.Map;
import java.util.TreeMap;

/** REG-044 Android Go tier, REG-049 HUD backup and restore, REG-070 upgrade from the old launcher (prefs kept). */
public final class StorageAndTiersTest {
    public static void main(String[] args) throws Exception {
        final long MB = 1024L * 1024L;

        Check.begin("streaming tiers: Go 192, <=4 GiB 256, <5 GiB 384, >=5 GiB 512", "REG-044");
        Check.eq(GameFolder.defaultStreamingMemory(3794 * MB, true), 192, "Go");
        Check.eq(GameFolder.defaultStreamingMemory(3794 * MB, false), 256, "4 GB");
        Check.eq(GameFolder.defaultStreamingMemory(4600 * MB, false), 384, "between");
        Check.eq(GameFolder.defaultStreamingMemory(5637 * MB, false), 512, "6 GB (Xiaomi 23021RAA2Y)");
        Check.eq(GameFolder.defaultStreamingMemory(0, false), 384, "unknown");

        Check.begin("backup keeps only layout keys", "REG-049");
        Map<String, Object> prefs = new HashMap<String, Object>();
        prefs.put("layout.gta_mobile.v2.btn_fire", "0.1,0.2");
        prefs.put(HudBackupStore.KEY_FLOATING, "0|0.5|0.5|STM|83,84,77");
        prefs.put("game_dir", "/storage/emulated/0/gtaind");
        Map<String, String> picked = HudBackupStore.pick(prefs);
        Check.that(picked.containsKey(HudBackupStore.KEY_FLOATING), "shortcuts kept");
        Check.that(!picked.containsKey("game_dir"), "other settings not kept");

        Check.begin("format/parse round trip with escapes", "REG-049");
        Map<String, String> values = new TreeMap<String, String>();
        values.put(HudBackupStore.KEY_FLOATING, "0|0.5|0.5|A=B|83\n2|0.1|0.1|X|65");
        values.put("layout.classic_ps", "x\\y");
        Map<String, String> parsed = HudBackupStore.parse(HudBackupStore.format(values));
        Check.eq(parsed, values, "round trip");

        Check.begin("write is atomic and read rejects oversized files", "REG-049");
        File dir = Files.createTempDirectory("gtaind_hud").toFile();
        try {
            File f = HudBackupStore.fileIn(dir);
            Check.that(HudBackupStore.write(f, values), "written");
            Check.eq(HudBackupStore.read(f), values, "read back");
            Check.that(!new File(f.getParentFile(), f.getName() + ".tmp").exists(), "no temporary left");
            // valid lines past 1 MiB: parsable content, so only the size limit can refuse it
            File big = new File(dir, "big.ini");
            StringBuilder text = new StringBuilder(HudBackupStore.HEADER + "\n");
            int i = 0;
            while (text.length() <= (1 << 20))
                text.append("layout.gta_mobile.v2.k").append(i++).append("=0.5,0.5\n");
            Files.write(big.toPath(), text.toString().getBytes(java.nio.charset.StandardCharsets.UTF_8));
            Check.that(big.length() > (1 << 20), "fixture is over 1 MiB");
            Check.that(HudBackupStore.read(big).isEmpty(), "over 1 MiB ignored");
            File small = new File(dir, "small.ini");
            Files.write(small.toPath(), (HudBackupStore.HEADER + "\nlayout.classic_ps=1\n")
                    .getBytes(java.nio.charset.StandardCharsets.UTF_8));
            Check.eq(HudBackupStore.read(small).get("layout.classic_ps"), "1", "a small valid file is read");
        } finally {
            deleteTree(dir);
        }

        Check.finish("StorageAndTiersTest");
    }

    static void deleteTree(File f) {
        File[] children = f.listFiles();
        if (children != null)
            for (File c : children)
                deleteTree(c);
        //noinspection ResultOfMethodCallIgnored
        f.delete();
    }
}
