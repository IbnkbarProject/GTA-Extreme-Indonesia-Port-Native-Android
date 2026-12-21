package mu.alma.gtasa.port;

import java.util.*;
import java.util.regex.*;

/** Offline evidence and bounded repair choices. No paths, plugin text or log lines go to the model. */
final class ModDoctor {
    static final String SYSTEM = "Offline GTA mod diagnosis. Pick the strongest supported cause index, then two"
            + " distinct action indices (specific fix first, verification next). Prefer runtime evidence. JSON only. /no_think";
    static final class Case {
        final String group, name;
        final List<String> facts = new ArrayList<>();
        final List<Fix> fixes = new ArrayList<>();
        final List<String> codes = new ArrayList<>();
        final List<String> causes = new ArrayList<>();
        final List<String> evidence = new ArrayList<>();
        String metrics = "", disabledRel;
        int severity;
        Case(String group, String name) { this.group = group; this.name = clean(name); }
        Case note(String note) {
            if (note != null && !note.isEmpty() && facts.size()<9) facts.add(clean(note));
            return this;
        }
        Case issue(int priority, String code, String evidence, Fix... suggestions) {
            if(priority>severity) { fixes.clear(); causes.clear(); this.evidence.clear(); }
            boolean primary=priority>=severity;
            severity=Math.max(priority,severity);
            if (!codes.contains(code)) codes.add(code);
            note(evidence);
            if (primary && !causes.contains(code) && causes.size()<8) {
                causes.add(code);
                this.evidence.add(clean(evidence));
            }
            if(primary) for (Fix f:suggestions) if (!fixes.contains(f) && fixes.size()<8) fixes.add(f);
            return this;
        }
        void finish() {
            if (fixes.isEmpty()) issue(0,"NO_CONFIRMED_FAILURE",
                    "Belum ada penyebab pasti. Deteksi file saja belum membuktikan fungsi berjalan.",Fix.RETEST,
                    group.equals("DYOM")?Fix.MISSION:group.equals("ASI")?Fix.ASI:Fix.INPUT);
            if (fixes.size()==1) fixes.add(Fix.RETEST);
        }
        String prompt() {
            StringBuilder b=new StringBuilder(group).append(" severity ").append(severity)
                    .append(" (3 stopped,2 blocker,1 warning,0 info) ").append(metrics).append("\nCauses:");
            for(int i=0;i<causes.size();i++) b.append(' ').append(i).append('=').append(causes.get(i));
            b.append("\nActions:");
            for(int i=0;i<fixes.size();i++) b.append(' ').append(i).append('=').append(fixes.get(i).name());
            return b.toString();
        }
        String grammar() {
            StringBuilder g=new StringBuilder("root ::= \"{\\\"cause\\\":\" [0-")
                    .append(causes.size()-1).append("] pair\npair ::= ");
            for(int a=0;a<fixes.size();a++) for(int b=0;b<fixes.size();b++) if(a!=b) {
                if(a!=0 || b!=1) g.append(" | ");
                g.append("\",\\\"first\\\":").append(a).append(",\\\"next\\\":").append(b).append("}\"");
            }
            return g.append('\n').toString();
        }
        String recommendation(String json) {
            if(json==null || json.length()>80) return "";
            Matcher m=Pattern.compile("\\{\"cause\":([0-7]),\"first\":([0-7]),\"next\":([0-7])\\}").matcher(json.trim());
            if(!m.matches()) return "";
            int cause=m.group(1).charAt(0)-'0', a=m.group(2).charAt(0)-'0', b=m.group(3).charAt(0)-'0';
            if(cause>=causes.size() || a==b || a>=fixes.size() || b>=fixes.size()) return "";
            return evidence.get(cause)+"\n\n1. "+fixes.get(a).text+"\n2. "+fixes.get(b).text;
        }
    }
    enum Fix {
        SPAWN("Periksa titik parkir mod. Menjauh lalu kembali saat kondisi spawn sesuai. Generator kendaraan tidak memerlukan tombol aktivasi."),
        EFFECT("Periksa perubahan di dunia game setelah memuat save. Skrip sekali jalan bisa selesai tanpa menampilkan menu."),
        RETEST("Uji sekali lagi, keluar normal lalu pindai ulang agar laporan sesuai sesi terakhir."),
        RZL("Gunakan skrip asli di CLEO. Coba F2 atau Ctrl+R setelah memilih bahasa. Ctrl+C milik Cheat Indonesia. Jangan salin DLL PC."),
        INPUT("Aktifkan Diagnostik input di Plugin Manager, uji tombol di luar menu, lalu periksa port.log."),
        POLICY("Periksa Safe Mode, status pack dan izin file di Plugin Manager. Tinjau ulang jika file berubah."),
        WINDOWS("Cari varian skrip yang memakai API native Android. Menyalin DLL Windows atau mengganti tombol tidak menyediakan API tersebut."),
        PORT("Untuk pengembang mod, sesuaikan fungsi yang dilaporkan dengan API port dan uji ulang sebelum melanjutkan."),
        OPCODE("Cocokkan opcode yang dilaporkan dengan daftar dukungan CLEO di Plugin Manager. Pilih varian tanpa opcode yang belum tersedia."),
        MODULE("Pulihkan modul dari paket asli yang cocok di folder moonloader atau lib, termasuk kapitalisasi dan dependensinya."),
        LUA("Buka detail MoonLoader. Cocokkan nama API, baris error dan versi skrip dengan tabel dukungan launcher."),
        IMGUI("Periksa sakelar ImGui di Mods & Engine > MoonLoader. Uji mode eksperimental jika skrip tepercaya memang membutuhkannya."),
        BUDGET("Skrip melewati batas waktu atau sumber daya. Uji sendiri di profil terpisah. Pengembang perlu membagi pekerjaan berat antar-frame dan memeriksa loop tanpa wait."),
        SYNTAX("Cek baris error dan versi sintaks Lua. Gunakan sumber yang kompatibel dengan Lua 5.1 dan pastikan unduhan lengkap."),
        SOURCE("Gunakan skrip Lua sumber yang utuh sesuai batas ukuran loader, tanpa bytecode PC."),
        PACK("Pulihkan scr.scm dari paket DYOM yang sesuai di user/MPACK/MPACK5 atau MPACK9. Jangan menimpa save."),
        MISSION("Salin cadangan misi yang utuh ke slot DYOM yang kosong. Bandingkan dengan satu misi lain yang berfungsi."),
        PED("Periksa DFF dan TXD aktor dari paket misi. Coba tanpa pack pengganti skin di profil uji."),
        CONFLICT("Buka Profil & Konflik. Uji satu pack per giliran pada profil terpisah dan periksa prioritas file."),
        ASI("Periksa adaptor di ASI (Eksperimental) atau gunakan AI Native ASI Porter untuk profil fitur yang didukung."),
        ABI("Gunakan plugin native tepercaya dengan ABI yang sama dengan game. Periksa pustaka pendampingnya."),
        PAIR("Periksa struktur arsip dan nama file. Teks pendamping saja tidak menjalankan skrip."),
        TRACE("Reproduksi masalah dan periksa laporan runtime terakhir untuk menemukan perintah pertama yang gagal.");
        final String text;
        Fix(String text) { this.text=text; }
    }

    static String clean(String s) {
        s=s==null?"":s;
        return s.substring(0,Math.min(300,s.length())).replaceAll("[\\p{Cntrl}\\u202a-\\u202e\\u2066-\\u2069]"," ");
    }
    static final class Log {
        final Map<String,String> stops=new HashMap<>();
        final Set<String> started=new HashSet<>(), ended=new HashSet<>();
        String dyom="";
        boolean session, oldLibraryApi, oldTargetApi;
        Log(String raw) {
            if(raw==null) return;
            int from=raw.lastIndexOf("\n[session] gtaind ");
            session=from>=0 || raw.startsWith("[session] gtaind ");
            if(!session) return;
            oldLibraryApi=Pattern.compile("^\\[session\\] gtaind [^\\r\\n]*\\((?:65|66)\\)").matcher(raw.substring(from+1,
                    Math.min(raw.length(),from+201))).find();
            oldTargetApi=Pattern.compile("^\\[session\\] gtaind [^\\r\\n]*\\(67\\)").matcher(raw.substring(from+1,
                    Math.min(raw.length(),from+201))).find();
            for(String s:raw.substring(from+1).split("\n")) {
                s=s.trim();
                if(s.startsWith("[dyom-model] ") && (s.contains("terminal_broken") || s.contains("fallback=") || s.contains("recovery_failed")))
                    dyom=clean(s);
                if(!s.startsWith("[cleo] ")) continue;
                s=s.substring(7);
                if(s.startsWith("running ")) { String n=s.substring(8).toLowerCase(Locale.ROOT); started.add(n); stops.remove(n); ended.remove(n); }
                int i=s.indexOf(": ");
                if(i<=0) continue;
                String key=s.substring(0,i).toLowerCase(Locale.ROOT), why=s.substring(i+2);
                if(!started.contains(key) || stops.containsKey(key)) continue;
                if(why.equals("script ended")) { ended.add(key); continue; }
                if(ended.contains(key) && why.equals("stopped by a command")) continue;
                if(why.contains("script stopped") || why.contains("stopped by a command")
                        || why.contains("run past the end of the script")) stops.put(key,clean(why));
            }
        }
        void cleo(Case c, String key, boolean unique) {
            if(!unique) {c.issue(2,"DUPLICATE_NAME","Nama skrip ganda. Log berbasis nama tidak dapat dipastikan.",Fix.CONFLICT);return;}
            String stop=stops.get(key);
            if(stop==null) {
                if(ended.contains(key))
                    c.issue(0,"NORMAL_END","Log mencatat perintah akhir skrip (0A93/004E). Tidak ada error sebelum akhir.",Fix.EFFECT,Fix.RETEST);
                else if(started.contains(key)) c.note("Log terakhir mencatat skrip mulai berjalan.");
                return;
            }
            if(oldLibraryApi && stop.contains("0AA2") && stop.toLowerCase(Locale.ROOT).contains("cleo.asi")
                    && key.equals("rzl-trainer")) {
                c.issue(1,"OLD_CLEO_LOG","Log lama sebelum dukungan kueri versi di EOL 67 · "+stop,Fix.RZL,Fix.RETEST);
            } else if(oldTargetApi && stop.contains("opcode 0AD2") && stop.contains("not supported")) {
                c.issue(1,"OLD_TARGET_LOG","Log EOL 67 mencatat skrip berhenti saat membaca target (0AD2). "
                        +"Dukungan ditambahkan di EOL 68. Jalankan ulang dan periksa log terbaru.",
                        key.equals("rzl-trainer") ? Fix.RZL : Fix.TRACE,Fix.RETEST);
            } else if(stop.contains("0AA2")) c.issue(3,"LIBRARY_UNAVAILABLE_0AA2","Skrip mulai lalu berhenti di port.log · "+stop,Fix.WINDOWS,Fix.PORT);
            else if(stop.contains("opcode")) c.issue(3,"OPCODE_STOP","port.log · "+stop,Fix.OPCODE,Fix.PORT);
            else if(stop.equals("stopped by a command"))
                c.issue(1,"ENDED","Skrip berakhir atas perintah. Penyebab belum pasti.",Fix.TRACE,Fix.INPUT);
            else c.issue(3,"STOPPED","port.log · "+stop,Fix.TRACE,Fix.PAIR);
        }
    }
}
