// PRODUCTION: Api24FileUtil.java ModInstallPlanner.java ModFiles.java MiniJson.java AtomicText.java PluginPolicyFile.java GameFolder.java ModControls.java ModManifest.java ModArchive.java RadarShapeSetting.java
package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.Map;

/**
 * EOL 73 P03: Verifies minSdk 24 (Android 7/8) file utilities and ensures GateActivity & PcAsiTransfer
 * contain zero unguarded java.nio.file / File.toPath() calls.
 */
public final class Api24CompatTest {
    static final String SRC = System.getProperty("gtaind.javasrc", "port/android/app/src/main/java");

    private static void writeFile(File f, byte[] data) throws Exception {
        f.getParentFile().mkdirs();
        try (FileOutputStream out = new FileOutputStream(f)) {
            out.write(data);
        }
    }

    private static void deleteTree(File f) {
        if (f == null || !f.exists())
            return;
        if (f.isDirectory() && !Api24FileUtil.isSymbolicLink(f)) {
            File[] kids = f.listFiles();
            if (kids != null) {
                for (File k : kids)
                    deleteTree(k);
            }
        }
        f.delete();
    }

    public static void main(String[] args) throws Exception {
        File tmp = Files.createTempDirectory("gtaind-api24-test").toFile();
        try {
            Check.begin("Api24FileUtil.readBoundedUtf8 reads radar cache and enforces size cap", "API24-01");
            File cache = new File(tmp, "user/radar_shape.txt");
            writeFile(cache, "configured=auto\nresolved=square\nreason=radardisc\n".getBytes(StandardCharsets.UTF_8));
            String text = Api24FileUtil.readBoundedUtf8(cache, 4096);
            Check.that(text != null && text.contains("resolved=square"), "cache read");
            Map<String, String> parsed = RadarShapeSetting.parseCache(text);
            Check.that(parsed != null, "parsed radar cache non-null");
            Check.eq(parsed.get("resolved"), "square", "parsed radar shape");

            File empty = new File(tmp, "empty.txt");
            writeFile(empty, new byte[0]);
            Check.eq(Api24FileUtil.readBoundedUtf8(empty, 4096), "", "empty file returns empty string");

            File big = new File(tmp, "oversized.txt");
            writeFile(big, new byte[5000]);
            Check.that(Api24FileUtil.readBoundedUtf8(big, 4096) == null, "oversized file rejected");
            Check.that(Api24FileUtil.readBoundedUtf8(new File(tmp, "missing.txt"), 4096) == null, "missing returns null");

            Check.begin("Api24FileUtil.folderSize counts bytes/entries and enforces file & depth caps", "API24-02");
            File game = new File(tmp, "game");
            writeFile(new File(game, "a.dat"), new byte[120]);
            writeFile(new File(game, "sub/b.dat"), new byte[380]);
            writeFile(new File(game, "sub/deep/c.dat"), new byte[500]);
            long[] full = Api24FileUtil.folderSize(game, 200000, 24);
            Check.eq(full[0], 1000L, "total bytes across nested dirs");
            Check.that(full[1] >= 5L, "counted files and subdirs");

            long[] cappedFiles = Api24FileUtil.folderSize(game, 2, 24);
            Check.that(cappedFiles[1] <= 3L, "file count cap respected");

            long[] cappedDepth = Api24FileUtil.folderSize(game, 200000, 0);
            Check.eq(cappedDepth[0], 120L, "depth 0 only counts direct children");

            Check.begin("GateActivity and PcAsiTransfer contain zero unguarded java.nio.file / toPath calls", "API24-03");
            String gateSrc = new String(Files.readAllBytes(Paths.get(SRC + "/mu/alma/gtasa/port/GateActivity.java")),
                    StandardCharsets.UTF_8);
            String transferSrc = new String(Files.readAllBytes(Paths.get(SRC + "/mu/alma/gtasa/port/PcAsiTransfer.java")),
                    StandardCharsets.UTF_8);
            Check.that(!gateSrc.contains("java.nio.file"), "GateActivity has no java.nio.file");
            Check.that(!gateSrc.contains(".toPath("), "GateActivity has no File.toPath()");
            Check.that(gateSrc.contains("Api24FileUtil.readBoundedUtf8"), "GateActivity uses Api24FileUtil.readBoundedUtf8");
            Check.that(gateSrc.contains("Api24FileUtil.folderSize"), "GateActivity uses Api24FileUtil.folderSize");
            Check.that(!transferSrc.contains("java.nio.file"), "PcAsiTransfer has no java.nio.file");
            Check.that(!transferSrc.contains(".toPath("), "PcAsiTransfer has no File.toPath()");
        } finally {
            deleteTree(tmp);
        }
        Check.finish("Api24CompatTest");
    }
}
