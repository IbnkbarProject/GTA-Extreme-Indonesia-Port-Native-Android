// PRODUCTION: Api24FileUtil.java PcAsiTransfer.java AsiProfile.java AsiInspector.java AsiAdapterRegistry.java AsiVisuals.java ModFiles.java MiniJson.java AtomicText.java PluginPolicyFile.java PluginScanner.java RuntimeStatus.java CompatibilityReport.java LaunchConfiguration.java GameInstallationRegistry.java GameFolder.java ModControls.java ModManifest.java ModArchive.java ModInstallPlanner.java
package mu.alma.gtasa.port;

import java.io.File;
import java.io.IOException;
import java.nio.file.Files;

public final class PcAsiTransferTest {
    static byte[] image(boolean dll,boolean x64) {
        byte[] b=new byte[512];
        b[0]='M';b[1]='Z';b[60]=64;b[64]='P';b[65]='E';
        b[68]=(byte)(x64?0x64:0x4c);b[69]=(byte)(x64?0x86:1);
        b[86]=2;b[87]=(byte)(dll?32:0);b[88]=11;b[89]=(byte)(x64?2:1);
        return b;
    }
    static void reject(File active,File pc,File plugin,String hash) {
        boolean rejected=false;
        try {new PcAsiTransfer(active,pc,plugin,hash);} catch(IOException ex) { rejected=true; }
        Check.that(rejected,"unsafe or incompatible PC transfer refused");
    }
    public static void main(String[] args) throws Exception {
        Check.begin("separate PC installation and no overwrite", "REG-ASI-64");
        File t=Files.createTempDirectory("asi64-").toFile();
        try {
            exercise(t);
        } finally {
            try (java.util.stream.Stream<java.nio.file.Path> files=Files.walk(t.toPath())) {
                for (java.nio.file.Path f:files.sorted(java.util.Comparator.reverseOrder())
                        .toArray(java.nio.file.Path[]::new)) Files.deleteIfExists(f);
            }
        }
        Check.finish("PcAsiTransferTest");
    }
    static void exercise(File t) throws Exception {
        File active=new File(t,"android"),pc=new File(t,"pc");
        File pack=new File(active,"modloader/Example");
        Check.that(pack.mkdirs() && pc.mkdirs(),"scratch");
        File asi=new File(pack,"TestPlugin.asi"),ini=new File(pack,"TestPlugin.ini");
        File exe=new File(pc,"gta_sa.exe");
        String reference=System.getenv("GTAIND_PC_EXE");
        if (reference==null) Files.write(exe.toPath(),image(false,false));
        else Files.copy(new File(reference).toPath(),exe.toPath()); // Read-only input, scratch destination.
        Files.write(asi.toPath(),image(true,true));
        reject(active,pc,asi,ModFiles.sha256(asi));
        Files.write(asi.toPath(),image(true,false));
        Files.write(ini.toPath(),new byte[]{7});
        reject(active,active,asi,ModFiles.sha256(asi));
        reject(active,pc,asi,"stale");
        String sha=ModFiles.sha256(asi);
        PcAsiTransfer plan=new PcAsiTransfer(active,pc,asi,sha);
        Check.that(plan.ready() && plan.preview().contains("TestPlugin.ini"),"paired config");
        plan.copy();
        Check.that(ModFiles.sha256(new File(pc,"TestPlugin.asi")).equals(sha),"exact bytes");
        Check.that(!new PcAsiTransfer(active,pc,asi,sha).ready(),"repeat is harmless");
        Files.write(ini.toPath(),new byte[]{1,2});
        reject(active,pc,asi,sha);
        Check.that(!ModFiles.sha256(new File(pc,"TestPlugin.ini")).equals(ModFiles.sha256(ini)),
                "prior config remains intact");
    }
}
