package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.List;
import java.util.Locale;

/** One installation, one launch. Resolve user data on the plugin scan worker. */
final class AsiVisuals {
    final int[] rgb={0x359a47,0x5db6e5,0xebec27};
    final int[][] weapons=new int[17][3];
    int alpha=150;
    boolean hud,aim;
    String message="";

    AsiVisuals() {
        for (int[] w:weapons) { w[0]=1470; w[1]=390; w[2]=100; }
    }

    static byte[] read(File f,int limit) throws IOException {
        long len=f.length();
        if (!f.isFile() || len<1 || len>limit) throw new IOException("Ukuran file tidak valid");
        byte[] d=new byte[(int)len];
        try (FileInputStream in=new FileInputStream(f)) {
            for (int at=0;at<d.length;) {
                int n=in.read(d,at,d.length-at);
                if (n<=0) throw new IOException("File terpotong");
                at+=n;
            }
            if (in.read()!=-1) throw new IOException("File berubah");
        }
        return d;
    }

    static String[] lines(File f) {
        try {
            return new String(read(f,65536),StandardCharsets.UTF_8).replace("\ufeff","").split("\n");
        } catch (IOException e) { return new String[0]; }
    }

    void colors(File folder) {
        for (String line:lines(GameFolder.child(folder,"hudcolor.dat"))) {
            String[] part=line.trim().split("\\s+");
            if (part.length<4) continue;
            int idx=part[0].equals("HUD_COLOUR_RADAR_HEALTH") ? 0 :
                    part[0].equals("HUD_COLOUR_RADAR_ARMOUR") ? 1 :
                    part[0].equals("HUD_COLOUR_RADAR_BREATH") ? 2 : -1;
            if (idx<0) continue;
            try {
                int r=Integer.parseInt(part[1]),g=Integer.parseInt(part[2]),b=Integer.parseInt(part[3]);
                if (((r|g|b)&~255)==0) rgb[idx]=(r<<16)|(g<<8)|b;
            } catch (NumberFormatException ignored) {}
        }
        File ini=GameFolder.child(folder,"V_HUDmode.ini");
        if (!ini.isFile()) ini=GameFolder.child(folder,"V_HUD_by_DK22Pac.ini");
        boolean p1=false;
        for (String line:lines(ini)) {
            String s=line.split(";",2)[0].trim();
            if (s.startsWith("[")) p1=s.equalsIgnoreCase("[RADAR_BAR_P1]");
            String[] kv=s.split("=",2);
            if (p1 && kv.length==2 && kv[0].trim().equalsIgnoreCase("BackgroundRect.Color.iA")) {
                try {
                    int value=Integer.parseInt(kv[1].trim());
                    if (value>=0 && value<=255) alpha=value;
                } catch (NumberFormatException ignored) {}
            }
        }
    }

    // Read named legacy rows and numeric weapon IDs. Leave unknown fields at the native preset.
    void offsets(File f) {
        String[] names={"COLT45","SILENCED","DESERTEAGLE","CHROMEGUN","SAWNOFF","SHOTGSPA",
                        "MICROUZI","MP5","AK47","M4","TEC9","CUNTGUN","SNIPER","ROCKETLA","HEATSEEK","FLAME","MINIGUN"};
        for (String line:lines(f)) {
            String[] parts=line.split("[#;/]",2)[0].trim().split("[\\s,=]+");
            if (parts.length!=4) continue;
            int index=-1;
            String name=parts[0].toUpperCase(Locale.ROOT);
            for (int i=0;i<names.length;i++)
                if (name.equals(names[i]) || name.equals(Integer.toString(i+22))) index=i;
            if (index<0) continue;
            try {
                float x=Math.abs(Float.parseFloat(parts[1])), y=Float.parseFloat(parts[2]), z=Float.parseFloat(parts[3]);
                if (!(x<=0.8f && y>=-1.5f && y<=0.8f && z>=-0.35f && z<=0.5f)) continue;
                weapons[index]=new int[]{Math.round(1470-y*1000),Math.round(x*1000),Math.round(z*1000)};
            } catch (NumberFormatException ignored) {}
        }
    }

    static AsiVisuals profile(byte[] bytes) {
        AsiProfile p=new AsiProfile(bytes);
        int flags=p.query(1);
        if (flags<1 || flags>3) throw new IllegalArgumentException("Mode profil tidak valid");
        AsiVisuals result=new AsiVisuals();
        result.hud=(flags&1)!=0;
        result.aim=(flags&2)!=0;
        if (result.hud) for (int i=0;i<3;i++) {
            int color=p.query(2+i);
            if ((color&0xff000000)!=0) throw new IllegalArgumentException("Warna di luar batas");
            result.rgb[i]=color;
        }
        if (result.aim) for (int i=0;i<result.weapons.length;i++) {
            int distance=p.query(i+22);
            if (distance==0) continue;
            if (distance<650 || distance>4000) throw new IllegalArgumentException("Jarak kamera di luar batas");
            result.weapons[i][0]=distance;
        }
        result.message="Profil "+(p.bits==32?"x86":"x64")+" terbaca";
        return result;
    }

    static AsiVisuals resolve(File root,List<PluginScanner.Item> items,PluginPolicyFile policy,
                              boolean safe,boolean vhud,boolean shoulder,String approved) {
        AsiVisuals result=new AsiVisuals();
        if (safe || policy.safeMode || (policy.present && !policy.valid)) return result;
        result.aim=shoulder;
        if (!vhud && !shoulder && approved.isEmpty()) return result;
        for (PluginScanner.Item it:items) {
            if (it.kind!=PluginScanner.Kind.ASI || policy.disabled.contains(it.rel) || !it.rel.endsWith(".asi")) continue;
            File f=it.file;
            String name=f.getName().toLowerCase(Locale.ROOT);
            if (shoulder && (name.equals("imcamaim.sa.asi") || name.equals("imcamaim.asi")))
                result.offsets(GameFolder.child(f.getParentFile(),"aimingSets.dat"));
            if (vhud && !result.hud && f.length()==AsiAdapterRegistry.VHUD.size &&
                    AsiAdapterRegistry.VHUD.sha256.equals(ModFiles.sha256(f))) {
                result.hud=true;
                for (String folder:new String[]{"GTAVHudmode","GTAVHud_by_DK22Pac"}) {
                    File dir=GameFolder.child(root,folder);
                    if (!dir.isDirectory() && GameFolder.isModEnabled(root,folder))
                        dir=GameFolder.resolve(root,"modloader/"+folder);
                    if (dir.isDirectory()) { result.colors(dir); break; }
                }
            }
            if (!approved.isEmpty() && approved.startsWith(it.rel+"\n")) {
                try {
                    byte[] bytes=read(f,AsiProfile.MAX_BYTES);
                    if (!approved.equals(it.rel+"\n"+AsiInspector.sha256(bytes))) {
                        result.message="Profil ASI berubah. Periksa ulang di menu ASI.";
                        continue;
                    }
                    return profile(bytes);
                } catch (IOException | RuntimeException | LinkageError e) {
                    result.message="Profil ASI tidak bisa dibaca. Periksa detail di menu ASI.";
                }
            }
        }
        return result;
    }

    String conf() {
        if (!hud && !aim) return "";
        StringBuilder b=new StringBuilder("asi_visuals=").append((hud?1:0)|(aim?2:0));
        for (int color:rgb) b.append(',').append(color);
        b.append(',').append(alpha);
        for (int[] w:weapons) for (int value:w) b.append(',').append(value);
        return b.append('\n').toString();
    }
}
