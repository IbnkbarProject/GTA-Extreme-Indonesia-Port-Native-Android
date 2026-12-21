// PRODUCTION: AsiProfile.java AsiInspector.java AsiAdapterRegistry.java AsiVisuals.java ModFiles.java MiniJson.java AtomicText.java PluginPolicyFile.java PluginScanner.java RuntimeStatus.java CompatibilityReport.java LaunchConfiguration.java GameInstallationRegistry.java GameFolder.java ModControls.java ModManifest.java ModArchive.java ModInstallPlanner.java
package mu.alma.gtasa.port;

import java.io.File;
import java.nio.file.Files;
import java.util.List;

public class AsiProfileTest {
    static void reject(byte[] bytes) {
        boolean rejected=false;
        try { AsiVisuals.profile(bytes); } catch (IllegalArgumentException ex) { rejected=true; }
        Check.that(rejected,"unsupported profile");
    }

    static void put(byte[] b,int i,int value) {
        for (int j=0;j<4;j++) b[i+j]=(byte)(value>>>(8*j));
    }
    static byte[] fixture(boolean wide) throws Exception {
        byte[] b=new byte[1024];
        put(b,0,0x5a4d); put(b,60,128); put(b,128,0x4550);
        put(b,132,0x10000|(wide?0x8664:0x14c)); put(b,148,wide?240:224);
        put(b,152,wide?0x20b:0x10b);
        int dir=152+(wide?112:96), sec=dir+128;
        put(b,dir-4,16); put(b,dir,512); put(b,dir+4,128);
        put(b,sec+12,512); put(b,sec+16,512); put(b,sec+20,512); put(b,sec+36,0x60000020);
        put(b,532,1); put(b,536,1); put(b,540,560); put(b,544,564); put(b,548,568);
        put(b,560,640); put(b,564,580);
        System.arraycopy("GtaIndProfile".getBytes("US-ASCII"),0,b,580,13);
        byte[] query={(byte)0xb8,0x44,0x4e,0x49,0x47,(byte)0x85,(byte)0xc9,0x74,5,(byte)0xb8,1,0,0,0,(byte)0xc3};
        System.arraycopy(query,0,b,640,query.length);
        return b;
    }
    public static void main(String[] args) throws Exception {
        Check.begin("visual profile reader and opt-in", "REG-ASI-63");
        for (boolean wide:new boolean[]{false,true}) {
            byte[] b=fixture(wide);
            Check.that(AsiVisuals.profile(b).hud,"valid PE profile");
            for (int value:new int[]{0x8b,0xe8,0xeb,0x90}) {
                byte[] copy=b.clone(); copy[640]=(byte)value; copy[641]=(byte)0xfe; reject(copy);
            }
            put(b,152+(wide?112:96)+8,512); reject(b);
        }
        String path=System.getenv("GTAIND_ASI_FIXTURE");
        if (path!=null) {
            File root=new File(path);
            PluginPolicyFile policy=PluginPolicyFile.read(root);
            List<PluginScanner.Item> items=PluginScanner.scan(root,true,true);
            for (int bits:new int[]{32,64}) {
                File file=new File(root,"profile"+bits+".asi");
                AsiInspector.Report report=AsiInspector.inspect(file,true);
                Check.that(report.exports.contains("GtaIndProfile"),"PE export "+bits);
                String auth=file.getName()+"\n"+report.sha256;
                AsiVisuals v=AsiVisuals.resolve(root,items,policy,false,false,false,auth);
                Check.that(v.hud && v.aim && v.rgb[1]==0x459eff && v.weapons[16][0]==1454,"read "+bits);
                Check.that(AsiVisuals.resolve(root,items,policy,true,false,false,auth).conf().isEmpty(),"safe mode");
                Check.that(AsiVisuals.resolve(root,items,policy,false,false,false,auth+"1").conf().isEmpty(),"changed");
                policy.disabled.add(file.getName());
                Check.that(AsiVisuals.resolve(root,items,policy,false,false,false,auth).conf().isEmpty(),"disabled");
                policy.disabled.clear();
            }
            if (new File(root,"V_HUD_.asi").isFile()) {
                AsiVisuals v=AsiVisuals.resolve(root,items,policy,false,true,false,"");
                Check.that(v.hud && !v.aim && v.rgb[0]==0x359a47,"known user HUD");
                reject(Files.readAllBytes(new File(root,"V_HUD_.asi").toPath()));
            }
        }
        Check.finish("AsiProfileTest");
    }
}
