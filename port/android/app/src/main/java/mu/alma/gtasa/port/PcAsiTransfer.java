package mu.alma.gtasa.port;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/** User-initiated transfer to an existing, separate PC install. No DLL is loaded by this class. Pure java.io (API 24+). */
final class PcAsiTransfer {
    private final File root;
    private final List<File> inputs = new ArrayList<>();
    private final List<String> hashes = new ArrayList<>();
    final String loader;

    private static boolean pe32(File file, boolean dll) throws IOException {
        if (!file.isFile() || file.length()<128) return false;
        try (RandomAccessFile f=new RandomAccessFile(file,"r")) {
            if (f.readUnsignedShort()!=0x4d5a) return false;
            f.seek(60);
            long pe=Integer.reverseBytes(f.readInt()) & 0xffffffffL;
            if (pe<64 || pe>f.length()-26) return false;
            f.seek(pe);
            if (f.readInt()!=0x50450000 || f.readUnsignedShort()!=0x4c01) return false;
            f.seek(pe+22);
            int flags=Short.reverseBytes(f.readShort()) & 65535;
            return (flags&2)!=0 && ((flags&8192)!=0)==dll && f.readUnsignedShort()==0x0b01;
        }
    }

    private static boolean under(File file,File base) {
        return file.equals(base) || file.getPath().startsWith(base.getPath()+File.separator);
    }

    private static void check(boolean ok,String error) throws IOException {
        if (!ok) throw new IOException(error);
    }

    PcAsiTransfer(File active,File pc,File plugin,String approvedHash) throws IOException {
        root=pc.getCanonicalFile();
        File source=active.getCanonicalFile();
        check(pc.isAbsolute() && root.isDirectory() && !under(root,source) && !under(source,root),
                "Pilih folder GTA PC yang terpisah dari instalasi Android.");
        check(pe32(GameFolder.child(root,"gta_sa.exe"),false),"Folder tujuan perlu gta_sa.exe Windows 32-bit.");
        String found="";
        for (String name:new String[]{"dinput8.dll","vorbisFile.dll","dsound.dll","winmm.dll","version.dll"}) {
            if (pe32(GameFolder.child(root,name),true)) {found=name; break;}
        }
        loader=found;
        String name=plugin.getName();
        check(name.toLowerCase(Locale.ROOT).endsWith(".asi") && name.length()>4
                && !name.matches("(?s).*[\\x00-\\x1f<>:\"/\\\\|?*].*") && plugin.length()<=AsiInspector.MAX_BYTES
                && pe32(plugin,true),"Perlu plugin .asi Windows x86 yang sesuai dengan GTA SA 32-bit.");
        String stem=name.substring(0,name.length()-4);
        for (String suffix:new String[]{".ini",".cfg",".dat",".json",".xml"}) {
            File data=GameFolder.child(plugin.getParentFile(),stem+suffix);
            if (data.isFile()) add(source,data,null);
        }
        check(approvedHash!=null && approvedHash.length()==64,"Pindai ulang ASI sebelum menyalin.");
        add(source,plugin,approvedHash); // Publish the plugin last, after its settings.
    }

    private void add(File source,File file,String expected) throws IOException {
        check(under(file.getCanonicalFile(),source) && !Api24FileUtil.isSymbolicLink(file)
                && file.length()<=AsiInspector.MAX_BYTES,"File di luar folder game atau terlalu besar.");
        String hash=ModFiles.sha256(file);
        check(hash!=null && hash.length()==64 && (expected==null || expected.equals(hash)),
                "File berubah atau tidak terbaca. Pindai ulang.");
        File old=GameFolder.child(root,file.getName());
        if (old.exists()) {
            check(!Api24FileUtil.isSymbolicLink(old) && old.length()==file.length() && hash.equals(ModFiles.sha256(old)),
                    "File berbeda sudah ada, tidak ditimpa: "+old.getName());
            return;
        }
        inputs.add(file);
        hashes.add(hash);
    }

    String preview() {
        StringBuilder out=new StringBuilder(root.getAbsolutePath());
        for (File file:inputs) out.append('\n').append("• ").append(file.getName());
        return out.toString();
    }
    boolean ready() { return !inputs.isEmpty(); }

    void copy() throws IOException {
        for (int i=0;i<inputs.size();i++) {
            File f=inputs.get(i);
            check(root.equals(root.getCanonicalFile()) && !GameFolder.child(root,f.getName()).exists(),
                    "Tujuan berubah. Cek ulang folder PC.");
            File temp=File.createTempFile("gtaind-", ".part",root);
            try {
                try (java.io.InputStream in=new FileInputStream(f);
                     java.io.OutputStream out=new FileOutputStream(temp)) {
                    byte[] buf=new byte[65536];
                    int n,total=0;
                    while ((n=in.read(buf))!=-1) {
                        total+=n;
                        check(total<=AsiInspector.MAX_BYTES,"Ukuran file berubah.");
                        out.write(buf,0,n);
                    }
                }
                check(hashes.get(i).equals(ModFiles.sha256(temp)),"Isi file berubah. Pindai ulang.");
                File dest=new File(root,f.getName());
                check(!dest.exists() && temp.renameTo(dest),"Gagal memindahkan file ke folder PC.");
            } finally {
                if (temp.exists()) temp.delete();
            }
        }
    }
}
