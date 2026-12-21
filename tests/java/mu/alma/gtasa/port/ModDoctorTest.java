// PRODUCTION: ModDoctor.java ModDoctorScan.java ModProfiles.java ModConflicts.java ModArchive.java ModInstallPlanner.java ModManifest.java ModFiles.java AsiInspector.java AsiAdapterRegistry.java LuaScanner.java CleoDependencyScanner.java PluginScanner.java PluginPolicyFile.java RuntimeStatus.java CompatibilityReport.java MiniJson.java AtomicText.java GameFolder.java ModControls.java
package mu.alma.gtasa.port;

import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.util.*;
import mu.alma.gtasa.port.ModDoctor.Case;
import mu.alma.gtasa.port.ModDoctor.Fix;

public class ModDoctorTest {
    private static final String START="[session] gtaind EOL (65)\n[cleo] running RZL-Trainer\n";
    private static final String STOP="[cleo] RZL-Trainer: library \"CLEO.asi\" (0AA2) is not available on Android; script stopped\n"
            +"[cleo] RZL-Trainer: stopped by a command\n";
    private static Case trainer(String log, boolean unique) {
        Case c=new Case("CLEO","untrusted.cs");
        new ModDoctor.Log(log).cleo(c,"rzl-trainer",unique);
        c.finish();
        return c;
    }
    private static void blocked(Case c) {
        Check.that(c.severity==3 && c.fixes.get(0)==Fix.WINDOWS && c.facts.get(0).contains("CLEO.asi"),"first stop retained");
        Check.that(c.prompt().contains("0AA2") && !c.prompt().contains("untrusted") && !c.prompt().contains("CLEO.asi"),"sanitized AI context");
    }
    public static void main(String[] args) throws Exception {
        Check.begin("runtime evidence, recency and duplicate names","REG-DOCTOR-1");
        Case c=trainer(START.replace("(65)","(67)")+STOP,true);
        blocked(c);
        String path=System.getenv("GTAIND_RZL_LOG");
        Case old=trainer(path==null?START+STOP:new String(Files.readAllBytes(Paths.get(path)),StandardCharsets.ISO_8859_1),true);
        Check.that(old.fixes.contains(Fix.RZL) && old.severity==1 && old.facts.get(0).contains("0AA2"),"v65 log prompts retest");
        String targetStop="[cleo] RZL-Trainer: opcode 0AD2 (targeted actor) is not supported; script stopped\n"
                +"[cleo] RZL-Trainer: stopped by a command\n";
        String v67=System.getenv("GTAIND_RZL_V67");
        Case previous=trainer(v67==null?START.replace("(65)","(67)")+targetStop:
                new String(Files.readAllBytes(Paths.get(v67)),StandardCharsets.ISO_8859_1),true);
        Check.that(previous.severity==1 && previous.fixes.contains(Fix.RZL) && previous.facts.get(0).contains("0AD2"),
                "v67 targeted actor stop recorded for retest");
        Check.that(trainer(START.replace("(65)","(68)")+targetStop,true).severity==3,"current failure remains blocking");
        String ended="[cleo] RZL-Trainer: script ended\n[cleo] RZL-Trainer: stopped by a command\n";
        Case done=trainer(START+ended,true);
        Check.that(done.severity==0 && done.codes.contains("NORMAL_END") && !done.fixes.contains(Fix.INPUT),"normal end pair");
        Check.that(!trainer(START+ended+START,true).codes.contains("NORMAL_END"),"new start resets end");
        blocked(trainer(START.replace("(65)","(70)")+STOP+ended,true));
        Check.that(c.recommendation("{\"cause\":7,\"first\":0,\"next\":1}").isEmpty(),"invalid cause");
        CleoDependencyScanner.Walk w=new CleoDependencyScanner.Walk();
        w.complete=true;
        for(int id:new int[]{0x014B,0x014C,0x0A93,0x0A95}) {
            CleoDependencyScanner.Use u=new CleoDependencyScanner.Use(id,0);
            u.count=id<0x0200?45:1;
            w.uses.add(u);
        }
        Case parking=new Case("CLEO","untrusted.cs");
        ModDoctorScan.inspectCommands(parking,w);
        Check.that(parking.fixes.get(0)==Fix.SPAWN && parking.prompt().contains("generators=45"),"parking generator");
        w.uses.add(new CleoDependencyScanner.Use(0x0AB0,32));
        Case keyed=new Case("CLEO","untrusted.cs");
        ModDoctorScan.inspectCommands(keyed,w);
        Check.that(!keyed.fixes.contains(Fix.SPAWN) && keyed.prompt().contains("0AB0"),"keyed script not parking only");
        Check.that(trainer(START+STOP+START,true).severity==0,"old stop ignored");
        Check.that(trainer(STOP,true).severity==0,"truncated session ignored");
        Check.that(trainer(START+"[cleo] RZL-Trainer: stopped by a command\n",true).severity==1,"end alone is not an error");
        Check.that(trainer(START+STOP,false).fixes.get(0)==Fix.CONFLICT,"ambiguous attribution");
        Check.begin("constrained offline recommendations","REG-DOCTOR-2");
        Check.that(c.grammar().startsWith("root ::= \"{\\\"cause\\\":\"") && c.grammar().contains("pair ::="),"grammar");
        Check.that(c.recommendation("{\"cause\":0,\"first\":1,\"next\":0}").contains(Fix.WINDOWS.text),"valid ordering");
        for(String bad:new String[]{"null","{}","{\"cause\":0,\"first\":0,\"next\":0}","{\"cause\":0,\"first\":0,\"next\":7}","{\"cause\":0,\"first\":1,\"next\":0} run"})
            Check.that(c.recommendation(bad).isEmpty(),"reject unsafe model answer");
        Check.begin("diagnose Lua, DYOM and CLEO from independent evidence","REG-DOCTOR-3");
        LuaScanner.Report lua=new LuaScanner.Report();
        lua.missingModules.add("private_module");
        lua.unsupported.put("custom_fn","unknown");
        Case script=new Case("LUA","custom.lua");
        ModDoctorScan.inspectLua(script,lua);
        Check.that(script.fixes.contains(Fix.MODULE) && script.fixes.contains(Fix.PORT)
                && !script.prompt().contains("private_module"),"Lua dependencies and privacy");
        String[] errors={"module missing: private_module","unsupported module imgui: EXPERIMENTAL, off",
                "frame budget exceeded","Lua bytecode","unexpected symbol near '?'", "attempt to call a nil value"};
        Fix[] expected={Fix.MODULE,Fix.IMGUI,Fix.BUDGET,Fix.SOURCE,Fix.SYNTAX,Fix.LUA};
        for(int i=0;i<errors.length;i++) {
            Case item=new Case("LUA","test.lua");
            ModDoctorScan.luaFailure(item,"Failed ("+errors[i]+")");
            ModDoctorScan.inspectLua(item,lua);
            item.finish();
            Check.that(item.severity==3 && item.fixes.get(0)==expected[i] && !item.prompt().contains("private_module"),
                    "actual error outranks static "+i);
        }
        Path root=Files.createTempDirectory("doctor");
        Path pack=root.resolve("user/MPACK/MPACK5"), slot=root.resolve("user/DYOM1.dat"), cleo=root.resolve("CLEO/RZL-Trainer.cs");
        try {
            Files.createDirectories(pack);
            Files.createFile(slot);
            Files.createDirectories(cleo.getParent());
            Files.createFile(cleo);
            CompatibilityReport r=CompatibilityReport.build(PluginScanner.scan(root.toFile(),true,true),
                    PluginPolicyFile.parse(null),RuntimeStatus.none());
            List<Case> all=ModDoctorScan.build(root.toFile(),r,Collections.emptyMap(),Collections.emptyMap(),
                    START.replace("(65)","(67)")+STOP+"[dyom-model] terminal_broken actor\n");
            Set<Fix> fixes=new HashSet<>();
            for(Case item:all) fixes.addAll(item.fixes);
            Check.that(fixes.containsAll(Arrays.asList(Fix.PACK,Fix.PED,Fix.MISSION)),"DYOM actor, script and save");
            Check.that(all.get(0).fixes.get(0)==Fix.WINDOWS,"concrete failure first");
            CompatibilityReport invalid=CompatibilityReport.build(PluginScanner.scan(root.toFile(),true,true),
                    PluginPolicyFile.parse(""),RuntimeStatus.none());
            List<Case> restricted=ModDoctorScan.build(root.toFile(),invalid,Collections.emptyMap(),Collections.emptyMap(),START+STOP);
            Check.that(restricted.stream().anyMatch(it->it.group.equals("CLEO") && it.fixes.get(0)==Fix.POLICY
                    && !it.codes.contains("LIBRARY_UNAVAILABLE_0AA2")),"invalid policy overrides old log");
            Check.that(Files.size(slot)==0 && Files.size(cleo)==0 && !Files.exists(pack.resolve("scr.scm")),"read only");
        } finally {
            Files.deleteIfExists(cleo);
            Files.deleteIfExists(cleo.getParent());
            Files.deleteIfExists(slot);
            Files.deleteIfExists(pack);
            Files.deleteIfExists(pack.getParent());
            Files.deleteIfExists(slot.getParent());
            Files.deleteIfExists(root);
        }
        Check.finish("ModDoctorTest");
    }
}
