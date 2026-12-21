package mu.alma.gtasa.port;

import java.io.File;
import java.util.*;
import mu.alma.gtasa.port.ModDoctor.Case;
import mu.alma.gtasa.port.ModDoctor.Fix;

/** Read-only. Reuse the active installation's scanner results on the library worker. */
final class ModDoctorScan {
    private static String stem(File f) {
        String s=f.getName().toLowerCase(Locale.ROOT);
        int dot=s.lastIndexOf('.');
        return dot>0?s.substring(0,dot):s;
    }

    static List<Case> build(File dir, CompatibilityReport report, Map<String,LuaScanner.Report> lua,
                            Map<String,AsiInspector.Report> asi, String tail) {
        List<Case> out=new ArrayList<>();
        ModDoctor.Log log=new ModDoctor.Log(tail);
        boolean current=report.status.freshness==RuntimeStatus.Freshness.CURRENT;
        Set<String> seen=new HashSet<>(), duplicates=new HashSet<>();
        for(CompatibilityReport.Row row:report.rows)
            if(row.item.kind==PluginScanner.Kind.CLEO && !seen.add(stem(row.item.file)))
                duplicates.add(stem(row.item.file));
        for(CompatibilityReport.Row row:report.rows) {
            PluginScanner.Item it=row.item;
            String group=it.kind==PluginScanner.Kind.WINDOWS?"ASI":
                    it.kind==PluginScanner.Kind.TEXT_ORPHAN?"CLEO":it.kind.name();
            Case c=new Case(group,it.shown);
            out.add(c);
            String stemKey=stem(it.file);
            boolean traced=it.kind==PluginScanner.Kind.CLEO && !duplicates.contains(stemKey)
                    && (log.ended.contains(stemKey) || log.stops.containsKey(stemKey));
            if(!traced || !row.runtime.startsWith("Running")) c.note(row.runtime.isEmpty()?"Belum ada status runtime.":"Runtime · "+row.runtime);
            if(row.decision!=null && row.decision!=PluginPolicyFile.Decision.LOAD) {
                if(row.decision==PluginPolicyFile.Decision.DISABLED &&
                        (it.kind==PluginScanner.Kind.CLEO || it.kind==PluginScanner.Kind.LUA)) c.disabledRel=it.rel;
                c.issue(row.decision==PluginPolicyFile.Decision.DISABLED?1:2,"POLICY_"+row.decision.name(),
                        PluginPolicyFile.describe(row.decision),Fix.POLICY);
                continue;
            }
            if(current && report.status.safeMode && row.decision!=null) {
                c.issue(2,"SAFE_MODE","Sesi terakhir memakai Safe Mode.",Fix.POLICY);
                continue;
            }
            if(current && (row.runtime.startsWith("Failed") || row.runtime.startsWith("Runtime Error")
                    || row.runtime.startsWith("Unsupported"))) {
                if(it.kind==PluginScanner.Kind.LUA) luaFailure(c,row.runtime);
                else c.issue(2,"RUNTIME_ERROR","Ada kegagalan pada sesi terakhir.",Fix.TRACE);
            }
            switch(it.kind) {
                case CLEO:
                    String key=stemKey;
                    if(row.cleo!=null && row.cleo.walk!=null) inspectCommands(c,row.cleo.walk);
                    log.cleo(c,key,!duplicates.contains(key));
                    if(!log.session) c.note("Awal sesi tidak ditemukan di bagian akhir port.log.");
                    if(key.equals("rzl-trainer") && it.file.length()==3171913 &&
                            "1b2bdb2dbe3d74ac94cea4c0755c7e316a2abadb98b8cb751cac1dae5136ff04".equals(PluginScanner.sha256(it.file)))
                        c.note("RZL 5.0.1 / F2 atau Ctrl+R. Ctrl+C membuka Cheat Indonesia. Versi CLEO, timer dan pembacaan target (0AD2) tersedia. Uji lagi setelah masuk ulang.");
                    if(row.cleo==null) c.issue(1,"SCAN_UNAVAILABLE","Tabel CLEO tidak tersedia.",Fix.TRACE);
                    else switch(row.cleo.verdict) {
                        case UNSUPPORTED_COMMAND_DETECTED: c.issue(2,"UNSUPPORTED_OPCODE",row.cleo.line(),Fix.OPCODE,Fix.PORT); break;
                        case ANALYSIS_INCOMPLETE: c.issue(1,"PARTIAL_SCAN",row.cleo.line(),Fix.TRACE); break;
                        case NATIVE_PARTIAL: c.issue(1,"PARTIAL_NATIVE",row.cleo.line(),Fix.TRACE,Fix.OPCODE); break;
                        default: c.note(row.cleo.line());
                    }
                    break;
                case LUA: inspectLua(c,lua.get(it.rel)); break;
                case TEXT_ORPHAN: c.issue(1,"ORPHAN_TEXT",it.detail,Fix.PAIR); break;
                default:
                    AsiInspector.Report a=asi.get(it.rel);
                    if(a==null) c.issue(1,"SCAN_UNAVAILABLE",it.detail,Fix.TRACE);
                    else if(a.verdict==AsiInspector.Verdict.WINDOWS_PE) {
                        if(AsiAdapterRegistry.find(a.sha256)!=null || !a.builtIn.isEmpty())
                            c.issue(1,"CHECK_ADAPTER",a.summary(),Fix.ASI,Fix.TRACE);
                        else c.issue(2,"PE_WINDOWS",a.summary(),Fix.ASI,Fix.WINDOWS);
                    } else if(a.verdict==AsiInspector.Verdict.NATIVE_API || a.verdict==AsiInspector.Verdict.NATIVE_ASI)
                        c.note(a.summary());
                    else c.issue(2,"ELF_"+a.verdict.name(),a.summary(),Fix.ABI,Fix.PAIR);
            }
        }
        dyom(out,dir,log);
        String ini=ModProfiles.read(dir);
        if(ini!=null) {
            ModConflicts.Report cr=ModConflicts.scan(dir,ini,null);
            int count=0;
            for(ModConflicts.Conflict conflict:cr.conflicts) {
                if(++count>40) {
                    out.add(new Case("PACK","Konflik lainnya").issue(1,"TRUNCATED",
                            "Lihat daftar lengkap di Profil & Konflik.",Fix.CONFLICT));
                    break;
                }
                out.add(new Case("PACK",conflict.key).issue(conflict.confirmed?2:1,
                        conflict.confirmed?"OVERRIDE":"POSSIBLE_CONFLICT",conflict.line(),Fix.CONFLICT,Fix.PAIR));
            }
        }
        for(Case c:out) c.finish();
        Collections.sort(out,(a,b)->b.severity-a.severity);
        return out;
    }

    // Only scanner-generated counts and numeric ids are passed to the model.
    static void inspectCommands(Case c, CleoDependencyScanner.Walk w) {
        int create=0, toggle=0;
        boolean ends=false, generatorsOnly=true;
        StringBuilder inputs=new StringBuilder();
        for(CleoDependencyScanner.Use u:w.uses) {
            switch(u.id) {
                case 0x014B: create=u.count; break;
                case 0x014C: toggle=u.count; break;
                case 0x004E: case 0x0A93: ends=true; break;
                case 0x0A95: case 0x0000: case 0x0001: break;
                default:
                    generatorsOnly=false;
                    if(u.id==0x0AB0 || u.id==0x00E1 || u.id==0x0ADC || u.id==0x0A8D || u.id==0x0AA2)
                        inputs.append(' ').append(CleoDependencyScanner.hex4(u.id)).append('x').append(u.count)
                                .append("@0x").append(Integer.toHexString(u.first));
            }
        }
        c.metrics="instructions="+w.instructions+" complete="+w.complete+inputs;
        c.note("Terbaca "+w.instructions+" instruksi"+(w.complete?"":" (sebagian)")
                +(inputs.length()==0?"":". Opcode, jumlah dan offset awal"+inputs));
        if(w.complete && generatorsOnly && ends && create>0 && toggle>0) {
            c.metrics+=" generators="+create+" switches="+toggle;
            c.issue(0,"PARKING_GENERATORS","Skrip sekali jalan. Ada "+create+" perintah generator kendaraan (014B) dan "
                    +toggle+" pengaturan generator (014C).",Fix.SPAWN,Fix.RETEST);
        }
    }

    // Only classify reasons from a failed entry of the active installation's last PLAY.
    static void luaFailure(Case c,String runtime) {
        String s=runtime.toLowerCase(Locale.ROOT);
        if(s.contains("module missing:"))
            c.issue(3,"RUNTIME_MODULE_MISSING","Modul hilang saat require dipanggil.",Fix.MODULE,Fix.LUA,Fix.PAIR);
        else if(s.contains("experimental, off") && s.contains("imgui"))
            c.issue(3,"RUNTIME_IMGUI_OFF","ImGui dimatikan saat skrip memerlukannya.",Fix.IMGUI,Fix.LUA);
        else if(s.contains("budget exceeded") || s.contains("thread limit") || s.contains("not enough memory"))
            c.issue(3,"RUNTIME_LIMIT","Batas sumber daya Lua tercapai.",Fix.BUDGET,Fix.TRACE,Fix.PORT);
        else if(s.contains("lua bytecode") || s.contains("over 256 kib"))
            c.issue(3,"RUNTIME_LUA_FILE","Loader memerlukan sumber Lua di bawah 256 KiB.",Fix.SOURCE,Fix.PAIR);
        else if(s.contains("syntax error") || s.contains("unexpected symbol") || s.contains("near '<eof>'"))
            c.issue(3,"RUNTIME_SYNTAX","Loader gagal membaca sintaks.",Fix.SYNTAX,Fix.SOURCE);
        else if(s.contains("unsupported module") || s.contains("nil value") || s.contains("unsupported command"))
            c.issue(3,"RUNTIME_API","Periksa fungsi atau modul pada baris yang gagal.",Fix.LUA,Fix.PORT,Fix.TRACE);
        else c.issue(2,"RUNTIME_ERROR","Ada kegagalan pada sesi terakhir.",Fix.LUA,Fix.TRACE);
    }

    static void inspectLua(Case c,LuaScanner.Report l) {
        if(l==null) {c.issue(1,"SCAN_UNAVAILABLE","Tabel API Lua tidak tersedia.",Fix.TRACE); return;}
        c.metrics="calls="+l.used.size()+" imports="+l.requires.size()+" missing="+l.missingModules.size()
                +" unsupported="+l.unsupported.size()+" partial="+l.partial.size();
        c.note(l.summary());
        if(l.verdict==LuaScanner.Verdict.UNSUPPORTED_FILE)
            c.issue(2,"LUA_FILE","Periksa format dan ukuran skrip.",Fix.SOURCE);
        if(l.verdict==LuaScanner.Verdict.ANALYSIS_INCOMPLETE)
            c.issue(1,"PARTIAL_SCAN","Pemeriksaan statis tidak lengkap.",Fix.TRACE,Fix.LUA);
        if(!l.missingModules.isEmpty()) c.issue(2,"MISSING_MODULE","Modul tidak ditemukan "+l.missingModules,Fix.MODULE,Fix.LUA);
        if(!l.unsupported.isEmpty()) c.issue(2,"UNSUPPORTED_LUA","API tidak tersedia "+l.unsupported,Fix.LUA,Fix.PORT);
        if(l.ffi || l.samp || l.win32) c.issue(1,"EXTERNAL_API","Cek kebutuhan FFI, SA-MP atau Windows.",Fix.LUA,Fix.PORT);
        if(!l.unknown.isEmpty()) c.issue(1,"UNKNOWN_API","Belum dikenali "+l.unknown,Fix.LUA,Fix.TRACE);
        if(!l.partial.isEmpty()) c.issue(1,"PARTIAL_API","Dukungan sebagian "+l.partial,Fix.LUA,Fix.TRACE);
        if(l.verdict==LuaScanner.Verdict.NEEDS_IMGUI) c.issue(1,"IMGUI","Periksa pengaturan Lua ImGui.",Fix.IMGUI,Fix.LUA);
    }

    static void dyom(List<Case> out, File dir, ModDoctor.Log log) {
        File user=GameFolder.child(dir,"user");
        for(int n:new int[]{5,9}) {
            File pack=GameFolder.resolve(user,"MPACK/MPACK"+n);
            if(!pack.isDirectory()) continue;
            File scm=GameFolder.child(pack,"scr.scm");
            Case c=new Case("DYOM","MPACK"+n+" / scr.scm");
            if(!scm.isFile() || !scm.canRead() || scm.length()==0)
                c.issue(2,"MISSING_SCM","Skrip tidak ditemukan, kosong, atau tidak terbaca.",Fix.PACK,Fix.MISSION);
            else c.note("Skrip tersedia. Isi misi belum diuji.");
            out.add(c);
        }
        File[] slots=user.listFiles();
        if(slots!=null) for(File f:slots) if(f.getName().matches("(?i)dyom[0-9]{1,2}\\.dat")) {
            Case c=new Case("DYOM",f.getName());
            if(!f.isFile() || !f.canRead() || f.length()==0)
                c.issue(2,"BAD_SLOT","Slot kosong atau tidak terbaca.",Fix.MISSION,Fix.TRACE);
            else c.note("Slot terbaca. Validitas isi belum diuji.");
            out.add(c);
        }
        if(!log.dyom.isEmpty()) out.add(new Case("DYOM","Model aktor di port.log")
                .issue(2,"MODEL_FALLBACK",log.dyom,Fix.PED,Fix.MISSION,Fix.CONFLICT));
    }
}
