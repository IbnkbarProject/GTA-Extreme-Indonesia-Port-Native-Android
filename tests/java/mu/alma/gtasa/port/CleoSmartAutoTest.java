// PRODUCTION: CleoAutoScanner.java CleoInputAnalyzer.java CleoDependencyScanner.java PluginScanner.java PluginPolicyFile.java RuntimeStatus.java CompatibilityReport.java MiniJson.java AtomicText.java GameFolder.java ModControls.java FloatingShortcut.java
package mu.alma.gtasa.port;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;

/**
 * v1.1.0 (56) P03 (REG-230..236): CLEO Smart Auto Controls. The walked reading of a script (CleoInputAnalyzer):
 * 8AB0 = 0AB0 negated (raw &amp; 0x7FFF, flag 0x8000) is never a switch; the six classes; IF groups; a key in a
 * variable; CPad's keyboard memory; user32; no v55 caps; the pattern scan as the fallback; the cache; conflicts; the
 * [+] keys; and over the v7.1 folder's own scripts (read-only) every v55 row is still there.
 */
public class CleoSmartAutoTest {
    static final String ASSETS = "port/android/app/src/main/assets/";
    static final String GAME = "C:/Program Files (x86)/GTAind Naufal/GTA Extreme Indonesia v7.1/";
    static final String JAVA = "port/android/app/src/main/java/mu/alma/gtasa/port/";
    static File scratch;
    static CleoDependencyScanner tables;
    static CleoInputAnalyzer analyzer;

    static String read(String path) throws IOException {
        return new String(Files.readAllBytes(Paths.get(path)), StandardCharsets.UTF_8);
    }

    // ---- a tiny assembler ------------------------------------------------------------------------------------------

    static final class Code {
        final ByteArrayOutputStream out = new ByteArrayOutputStream();

        int at() {
            return out.size();
        }

        Code op(int opcode) {
            out.write(opcode & 0xFF);
            out.write((opcode >> 8) & 0xFF);
            return this;
        }

        Code i8(int v) {
            out.write(0x04);
            out.write(v & 0xFF);
            return this;
        }

        Code i16(int v) {
            out.write(0x05);
            out.write(v & 0xFF);
            out.write((v >> 8) & 0xFF);
            return this;
        }

        Code i32(int v) {
            out.write(0x01);
            for (int k = 0; k < 4; k++)
                out.write((v >> (8 * k)) & 0xFF);
            return this;
        }

        Code local(int index) {
            out.write(0x03);
            out.write(index & 0xFF);
            out.write((index >> 8) & 0xFF);
            return this;
        }

        Code global(int offset) {
            out.write(0x02);
            out.write(offset & 0xFF);
            out.write((offset >> 8) & 0xFF);
            return this;
        }

        Code str8(String s) {
            out.write(0x09);
            byte[] b = Arrays.copyOf(s.getBytes(StandardCharsets.ISO_8859_1), 8);
            out.write(b, 0, 8);
            return this;
        }

        Code str(String s) {
            out.write(0x0E);
            out.write(s.length());
            byte[] b = s.getBytes(StandardCharsets.ISO_8859_1);
            out.write(b, 0, b.length);
            return this;
        }

        Code end0() {
            out.write(0);
            return this;
        }

        // the commands the tests use
        Code ifOp(int n) { return op(0x00D6).i8(n); }
        Code key(int vk) { return op(0x0AB0).i8(vk); }
        Code keyNot(int vk) { return op(0x8AB0).i8(vk); }
        Code pad(int pad, int button) { return op(0x00E1).i8(pad).i8(button); }
        Code inCar() { return op(0x00DF).global(8); }
        Code cheat(String w) { return op(0x0ADC).str8(w); }
        Code wait0() { return op(0x0001).i8(0); }
        Code end() { return op(0x0A93); }

        byte[] bytes() {
            return out.toByteArray();
        }
    }

    static CleoInputAnalyzer.Result run(Code c) {
        return analyzer.analyse(c.bytes());
    }

    static String kinds(CleoInputAnalyzer.Result r) {
        StringBuilder b = new StringBuilder();
        for (CleoInputAnalyzer.Finding f : r.findings)
            b.append(b.length() == 0 ? "" : " ").append(f.kind.name()).append(':').append(f.value)
                    .append(f.negatedOnly ? "(lepas)" : "");
        return b.toString();
    }

    static void deleteTree(File f) {
        File[] kids = f.listFiles();
        if (kids != null)
            for (File k : kids)
                deleteTree(k);
        f.delete();
    }

    public static void main(String[] args) throws Exception {
        scratch = Files.createTempDirectory("gtaind_p03_").toFile();
        try {
            tables = CleoDependencyScanner.parse(read(ASSETS + "cleo_opcode_table.tsv"),
                    read(ASSETS + "cleo_ext_registry.tsv"));
            analyzer = new CleoInputAnalyzer(tables);
            negation();
            classes();
            variables();
            pcPaths();
            noCaps();
            fallbackCacheConflicts();
            realScripts();
            wiring();
        } finally {
            deleteTree(scratch);
        }
        Check.finish("CleoSmartAuto");
    }

    static void negation() {
        Check.begin("8AB0 is 0AB0 negated (raw & 0x7FFF, 0x8000 the flag): decoded as one instruction, never a switch",
                "REG-230");
        CleoDependencyScanner.Instruction in = new CleoDependencyScanner.Instruction();
        in.capture = true;
        byte[] not = new Code().keyNot(0x4B).bytes();
        Check.that(tables.decodeOne(not, not.length, 0, in), "8AB0 decodes");
        Check.eq(in.id, 0x0AB0, "id = raw & 0x7FFF");
        Check.that(in.negated, "the 0x8000 flag");
        Check.eq(in.length, 4, "8AB0 + int8: 4 bytes");
        Check.eq(in.count, 1, "one operand");
        Check.eq(in.values[0], 0x4B, "vk K");
        byte[] yes = new Code().key(0x4B).bytes();
        tables.decodeOne(yes, yes.length, 0, in);
        Check.that(!in.negated && in.id == 0x0AB0, "0AB0 not negated");
        // a script that waits for K to go up, switched by T: T the switch, K a control (lepas)
        CleoInputAnalyzer.Result r = run(new Code().wait0().ifOp(0).key('T').ifOp(0).keyNot('K').end());
        Check.that(r.complete, r.describe());
        Check.eq(kinds(r), "ACTIVATION:T CONTROLS:K(lepas)", "negated: not an activation");
        // only negated: no activation at all
        r = run(new Code().ifOp(0).keyNot('K').ifOp(0).keyNot('L').end());
        Check.eq(kinds(r), "CONTROLS:K(lepas) CONTROLS:L(lepas)", "negated only");
        Check.eq(CleoAutoScanner.scan("release.cs",
                new Code().ifOp(0).keyNot('K').end().bytes(), analyzer).actionCount(), 0, "hide release-only");
        Check.eq(CleoAutoScanner.scan("skill.cs",
                new Code().ifOp(1).key('J').key('K').end().bytes(), analyzer).actionCount(), 1, "one combo");
        Check.eq(CleoAutoScanner.scan("wait.cs",
                new Code().op(0x8ADC).str8("DBALL").end().bytes(), analyzer).actionCount(), 1, "typed activation");
        Check.eq(CleoAutoScanner.scan("unknown.cs",
                new Code().ifOp(0).key('T').end().bytes()).actionCount(), 0, "no fallback guess");
        // a key tested both ways counts as pressed (its positive use wins)
        r = run(new Code().ifOp(0).keyNot('K').ifOp(0).key('K').end());
        Check.eq(kinds(r), "ACTIVATION:K", "positive wins over negated");
        // a negated cheat (8ADC, DBALL Z's wait) is a cheat
        r = run(new Code().op(0x8ADC).str8("DBALL").end());
        Check.eq(kinds(r), "CHEAT:cheat:DBALL", "8ADC is a cheat");
        // 8AB0 in an "and" is not one of the combo's keys
        r = run(new Code().ifOp(1).key('T').keyNot('K').end());
        Check.eq(kinds(r), "ACTIVATION:T CONTROLS:K(lepas)", "and with a negated key: no combo");
    }

    static void classes() {
        Check.begin("the classes: COMBINATION, CONTEXTUAL, ACTIVATION (or alternatives), CHEAT, pad combos, sticks",
                "REG-231");
        CleoInputAnalyzer.Result r = run(new Code().ifOp(1).key(0x09).key('K').end());
        Check.eq(kinds(r), "COMBINATION:TAB+K", "and of two keys");
        r = run(new Code().ifOp(2).key(0x11).key(0x10).key('M').end());
        Check.eq(kinds(r), "COMBINATION:CTRL+SHIFT+M", "and of three, modifiers first");
        r = run(new Code().ifOp(1).inCar().key('H').end());
        Check.eq(kinds(r), "CONTEXTUAL:H", "a key with a state condition");
        r = run(new Code().ifOp(21).key('K').key('L').end());
        Check.eq(kinds(r), "ACTIVATION:K ACTIVATION:L", "or: alternatives, each a switch");
        r = run(new Code().ifOp(21).key(0x09).key('K').end());
        Check.eq(kinds(r), "ACTIVATION:TAB ACTIVATION:K", "or of two keys: no combo");
        r = run(new Code().ifOp(21).inCar().key('H').end());
        Check.eq(kinds(r), "ACTIVATION:H", "or with a state: the key alone switches it (not contextual)");
        r = run(new Code().cheat("STM").ifOp(0).key('Z').end());
        Check.eq(kinds(r), "CHEAT:cheat:STM CONTROLS:Z", "a cheat: the single keys are controls");
        r = run(new Code().ifOp(1).pad(0, 4).pad(0, 5).end());
        Check.eq(kinds(r), "COMBINATION:pad:L1+L2", "pad combo");
        r = run(new Code().ifOp(0).pad(0, 16).end());
        Check.eq(kinds(r), "CONTROLS:pad:CROSS", "a single pad button: control");
        r = run(new Code().ifOp(0).pad(0, 0).end());
        Check.eq(kinds(r), "CONTROLS:analog", "a stick");
        r = run(new Code().op(0x0494).i8(0).local(0).local(1).local(2).local(3).end());
        Check.eq(kinds(r), "CONTROLS:analog", "0494 the sticks");
        r = run(new Code().ifOp(0).key('W').ifOp(0).key(0x20).end());
        Check.eq(kinds(r), "CONTROLS:W CONTROLS:SPACE", "movement keys: controls");
        r = run(new Code().ifOp(0).key('W').ifOp(0).key('G').end());
        Check.eq(kinds(r), "ACTIVATION:G CONTROLS:W", "a switch among movement keys");
        r = run(new Code().op(0x0E3D).i8('J').end());
        Check.eq(kinds(r), "ACTIVATION:J", "CLEO+ 0E3D");
        r = run(new Code().ifOp(1).op(0x0E3E).i8(0).i8(4).op(0x0E3E).i8(0).i8(6).end());
        Check.eq(kinds(r), "COMBINATION:pad:L1+R1", "CLEO+ 0E3E");
        // an "if" with more conditions than follow: the group ends at the first non-condition
        r = run(new Code().ifOp(1).key('K').wait0().key('L').end());
        Check.that(r.complete, "complete");
        Check.eq(kinds(r), "ACTIVATION:K ACTIVATION:L", "an interrupted group");
        // a pad other than 0..1, a key outside 1..254: not inputs
        r = run(new Code().ifOp(0).pad(2, 4).ifOp(0).key(0).end());
        Check.eq(kinds(r), "", "out of range");
    }

    static void variables() {
        Check.begin("a key in a variable: a straight-line constant only; a jump target or a write forgets it",
                "REG-232");
        CleoInputAnalyzer.Result r = run(new Code().op(0x0006).local(0).i8('K').ifOp(0).op(0x0AB0).local(0).end());
        Check.eq(kinds(r), "ACTIVATION:K", "0006 then 0AB0 0@");
        r = run(new Code().op(0x0004).global(16).i16(0xA2).ifOp(1).op(0x0AB0).global(16).key('Q').end());
        Check.eq(kinds(r), "COMBINATION:CTRL+Q", "0004 global");
        r = run(new Code().ifOp(0).op(0x0AB0).local(1).end());
        Check.eq(kinds(r), "UNRESOLVED:0AB0: kode tombol dari variabel", "unknown variable");
        // 0006 0@ = K; goto X; X: 0AB0 0@ (a jump target: another path may reach it)
        Code c = new Code();
        c.op(0x0006).local(0).i8('K');
        int jump = c.at();
        c.op(0x0002).i32(0);
        int target = c.at();
        c.ifOp(0).op(0x0AB0).local(0).end();
        byte[] b = c.bytes();
        int t = -target;
        for (int k = 0; k < 4; k++)
            b[jump + 3 + k] = (byte) (t >> (8 * k));
        r = analyzer.analyse(b);
        Check.that(r.complete, r.describe());
        Check.eq(kinds(r), "UNRESOLVED:0AB0: kode tombol dari variabel", "a label forgets constants");
        // another command naming the variable may change it
        r = run(new Code().op(0x0006).local(0).i8('K').op(0x000A).local(0).i8(1).ifOp(0).op(0x0AB0).local(0).end());
        Check.eq(kinds(r), "UNRESOLVED:0AB0: kode tombol dari variabel", "a write forgets it");
        r = run(new Code().op(0x0006).local(0).i8('K').ifOp(0).op(0x00E1).i8(0).local(0).end());
        Check.that(kinds(r).startsWith("UNRESOLVED") || kinds(r).equals(""), "a pad button 0x4B is no button: "
                + kinds(r));
    }

    static void pcPaths() {
        Check.begin("the PC paths: 0A8D from CPad's keyboard states, user32's GetAsyncKeyState, other libraries",
                "REG-233");
        int g = CleoInputAnalyzer.KeyboardMemory.NEW + 0x18 + 'G' * 2;
        // 0A8D READ_MEMORY address size virtualProtect -> result (CLEO's order: the result last)
        CleoInputAnalyzer.Result r = run(new Code().op(0x0A8D).i32(g).i8(2).i8(0).local(1).end());
        Check.that(r.complete, r.describe());
        Check.eq(kinds(r), "ACTIVATION:G", "0A8D NewKeyState kAscii['G']");
        r = run(new Code().op(0x0A8D).i32(0xB74490).i8(4).i8(0).local(1).end());
        Check.eq(kinds(r), "", "another address: no key");
        Check.eq(CleoInputAnalyzer.KeyboardMemory.vkAt(CleoInputAnalyzer.KeyboardMemory.OLD + 0x25A), 0x0D,
                "OldKeyState kENTER");
        Check.eq(CleoInputAnalyzer.KeyboardMemory.vkAt(CleoInputAnalyzer.KeyboardMemory.TEMP + 22), 0x7B, "F12");
        Check.eq(CleoInputAnalyzer.KeyboardMemory.vkAt(CleoInputAnalyzer.KeyboardMemory.NEW + 0x23C), 0,
                "kNUMPAD_ENTER: no key");
        Check.eq(CleoInputAnalyzer.KeyboardMemory.vkAt(CleoInputAnalyzer.KeyboardMemory.NEW + 0x270), 0, "past the end");
        Check.eq(CleoInputAnalyzer.KeyboardMemory.vkAt(0xB72CAF), 0, "before");
        // user32: LoadLibrary, GetProcAddress, one constant argument, pop 0
        r = run(new Code().op(0x0AA2).str("user32.dll").local(2).op(0x0AA4).str("GetAsyncKeyState").local(2)
                .local(3).op(0x0AA7).local(3).i8(1).i8(0).i8('Q').local(4).end0().end());
        Check.that(r.complete, r.describe());
        Check.eq(kinds(r), "ACTIVATION:Q", "GetAsyncKeyState(Q)");
        Check.that(r.libraries.contains("user32.dll") && r.procedures.contains("GetAsyncKeyState"), "names");
        // another procedure in the script: its calls are not keys
        r = run(new Code().op(0x0AA2).str("user32.dll").local(2).op(0x0AA4).str("MessageBoxA").local(2)
                .local(3).op(0x0AA7).local(3).i8(1).i8(0).i8('Q').local(4).end0().end());
        Check.eq(kinds(r), "", "MessageBoxA: no key");
        r = run(new Code().op(0x0AA2).str("C:\\\\Windows\\\\kernel32.dll").local(2).end());
        Check.that(!kinds(r).contains("UNRESOLVED:library kernel32.dll"), kinds(r));
        r = run(new Code().op(0x0AA2).str("scripts\\CLEO.asi").local(2).end());
        Check.that(!kinds(r).contains("UNRESOLVED:library cleo.asi"), kinds(r));
        r = run(new Code().op(0x0AA2).str("other.dll").local(2).end());
        Check.that(kinds(r).startsWith("UNRESOLVED:library other.dll"), kinds(r));
        // the C++ table and this one agree, field for field (pc_keyboard_mirror.h)
        try {
            String h = read("port/linux/platform/pc_keyboard_mirror.h");
            int named = 0, same = 0;
            java.util.regex.Matcher m = java.util.regex.Pattern.compile("\\{\"(k\\w+)\", (0x[0-9A-F]+|0)\\}")
                    .matcher(h);
            while (m.find()) {
                int vk = Integer.decode(m.group(2));
                if (CleoInputAnalyzer.KeyboardMemory.NAMED[named] == vk)
                    same++;
                named++;
            }
            Check.eq(named, 44, "44 named fields in the header");
            Check.eq(same, 44, "the same keys");
        } catch (IOException e) {
            Check.that(false, "pc_keyboard_mirror.h: " + e);
        }
    }

    static void noCaps() {
        Check.begin("no v55 caps: every key a script reads is kept (3 rows, 2 singles, 8 a pack, 64 found are gone)",
                "REG-234");
        Code c = new Code();
        String letters = "GHIJKLMNOPQRTUVXYZ";
        for (char k : letters.toCharArray())
            c.ifOp(0).key(k);
        c.cheat("ONE").cheat("TWO").cheat("THREE").cheat("FOUR");
        c.ifOp(1).key(0x09).key('1').ifOp(1).key(0x09).key('2').ifOp(1).key(0x09).key('3').ifOp(1).key(0x09).key('4');
        CleoInputAnalyzer.Result r = run(c.end());
        Check.eq(r.of(CleoInputAnalyzer.Kind.CHEAT).size(), 4, "4 cheats (v55: 3 rows)");
        Check.eq(r.of(CleoInputAnalyzer.Kind.COMBINATION).size(), 4, "4 combos");
        Check.eq(r.of(CleoInputAnalyzer.Kind.CONTROLS).size(), letters.length(), "every single key kept");
        CleoAutoScanner.Script s = CleoAutoScanner.scan("menu.cs", c.bytes(), analyzer);
        Check.eq(s.rows.size(), 8, "rows: 4 cheats + 4 combos");
        Check.eq(s.extra.size(), letters.length(), "controls rows");
        Check.eq(s.actionCount(), 8 + letters.length(), "positive controls included in AUTO");
        CleoAutoScanner.Script plain = CleoAutoScanner.scanPack("Saitama", java.util.Collections.singletonList(c.bytes()),analyzer);
        Check.eq(plain.actionCount(), s.actionCount(), "folder name is not evidence for a profile");
        for (ModControls.Shortcut row:plain.rows) Check.that(!row.documented,"no false profile");
        Check.eq(s.rowKinds.size(), s.rows.size(), "a kind a row");
        Check.eq(s.extraKinds.size(), s.extra.size(), "a kind an extra row");
        // a pack of 12 sub-scripts each with its own switch: 12 rows (v55: 8)
        List<byte[]> pack = new ArrayList<byte[]>();
        for (int i = 0; i < 12; i++)
            pack.add(new Code().ifOp(1).key(0x10).key('A' + 6 + i).end().bytes());
        CleoAutoScanner.Script p = CleoAutoScanner.scanPack("Pack", pack, analyzer);
        Check.eq(p.rows.size(), 12, "12 pack rows");
        // the safety bound
        Code big = new Code();
        for (int i = 0; i < 400; i++)
            big.cheat("C" + i);
        Check.eq(run(big.end()).findings.size(), CleoInputAnalyzer.MAX_FINDINGS, "bounded");
        Check.eq(CleoAutoScanner.choose(Arrays.asList("cheat:A", "cheat:B", "cheat:C", "cheat:D"),
                Collections.<String>emptyList(), Collections.<String>emptyList()).size(), 4, "choose: no cap");
    }

    static void fallbackCacheConflicts() throws IOException {
        Check.begin("an unfinished walk falls back to v55's pattern scan (said); the cache; conflicts; [+]", "REG-235");
        // an unknown command after the key: the walk stops, the pattern scan still finds K and TAB+M
        Code c = new Code().ifOp(1).key(0x09).key('M').op(0x7FF0).ifOp(0).key('K').end();
        CleoAutoScanner.Script s = CleoAutoScanner.scan("odd.cs", c.bytes(), analyzer);
        Check.that(s.partial, "partial");
        Check.that(s.reason.startsWith("unknown_opcode @0x"), s.reason);
        List<String> hints = new ArrayList<String>();
        for (ModControls.Shortcut row : s.rows)
            hints.add(row.hint);
        for (ModControls.Shortcut row : s.extra)
            hints.add(row.hint);
        Check.that(hints.contains("Tab+M") || hints.contains("TAB+M"), "combo kept: " + hints);
        Check.that(s.rows.size() + s.extra.size() == 2, "and the single: " + hints);
        // no analyzer: v55's reading (still uncapped)
        CleoAutoScanner.Script v55 = CleoAutoScanner.scan("odd.cs", c.bytes());
        Check.that(!v55.partial && v55.rows.size() == 1, "pattern scan: the combo is the switch");

        // the cache: (path, size, mtime, tables)
        CleoAutoScanner.clearCache();
        File game = new File(scratch, "game");
        File cleo = new File(game, "CLEO");
        cleo.mkdirs();
        write(new File(cleo, "a.cs"), new Code().ifOp(1).key(0x09).key('K').end().bytes());
        write(new File(cleo, "b.cs"), new Code().ifOp(1).key(0x09).key('K').ifOp(0).key('J').end().bytes());
        write(new File(cleo, "c.cs"), new Code().ifOp(0).key('X').ifOp(0).key('Y').ifOp(0).key('Z')
                .ifOp(1).inCar().key('K').end().bytes());
        List<CleoAutoScanner.Script> all = CleoAutoScanner.scanFolder(game, Collections.<String>emptyList(), null,
                analyzer);
        Check.eq(all.size(), 3, "three scripts");
        Check.eq(CleoAutoScanner.cacheSize(), 3, "three cached");
        CleoAutoScanner.Script a = find(all, "a"), b = find(all, "b"), cc = find(all, "c");
        Check.that(a != null && b != null && cc != null, "found");
        Check.that(String.join("|", a.conflicts).contains("juga aktivasi di b"), String.join("|", a.conflicts));
        Check.that(String.join("|", b.conflicts).contains("juga aktivasi di a"), String.join("|", b.conflicts));
        Check.that(cc.conflicts.isEmpty(), "c: K is only its context: " + cc.conflicts);
        Check.eq(cc.extraKinds.get(indexOf(cc, "K")),
                CleoInputAnalyzer.Kind.CONTEXTUAL, "c's K is contextual");
        // removing rows from a result, the first or one served from the cache, does not reach the cache
        a.rows.clear();
        List<CleoAutoScanner.Script> again = CleoAutoScanner.scanFolder(game, Collections.<String>emptyList(), null,
                analyzer);
        Check.eq(find(again, "a").rows.size(), 1, "the cached copy is untouched");
        Check.eq(CleoAutoScanner.cacheSize(), 3, "served from the cache");
        find(again, "a").rows.clear();
        find(again, "a").rowKinds.clear();
        List<CleoAutoScanner.Script> third = CleoAutoScanner.scanFolder(game, Collections.<String>emptyList(), null,
                analyzer);
        Check.eq(find(third, "a").rows.size(), 1, "a served copy is a copy");
        File af = new File(cleo, "a.cs");
        write(af, new Code().ifOp(1).key(0x09).key('L').end().bytes());
        af.setLastModified(af.lastModified() + 5000);
        List<CleoAutoScanner.Script> edited = CleoAutoScanner.scanFolder(game, Collections.<String>emptyList(), null,
                analyzer);
        Check.eq(find(edited, "a").rows.get(0).hint, "Tab+L", "an edited file is read again");
        Check.eq(CleoAutoScanner.cacheSize(), 4, "a new key");
        // an ini row covering the shortcut: not repeated (v55)
        ModControls.Config config = ModControls.parse("[Mine]\nTab+J = TAB+J\nmine = TAB+K\n");
        List<CleoAutoScanner.Script> covered = CleoAutoScanner.scanFolder(game, Collections.<String>emptyList(),
                config, analyzer);
        CleoAutoScanner.Script bc = find(covered, "b");
        Check.that(bc != null && bc.rows.isEmpty() && bc.rowKinds.isEmpty(), "TAB+K taken by the ini");

        // [+]: what the floating-shortcut dialog takes
        Check.eq(CleoAutoScanner.shortcutKeys(ModControls.shortcut("x", "CTRL+K")), "CTRL+K", "combo");
        Check.eq(CleoAutoScanner.shortcutKeys(ModControls.shortcut("x", "Z")), "Z", "key");
        Check.eq(CleoAutoScanner.shortcutKeys(ModControls.shortcut("x", "cheat:STM")), "STM", "cheat");
        Check.eq(CleoAutoScanner.shortcutKeys(ModControls.shortcut("x", "pad:L1+L2")), null, "pad: none");
        Check.eq(CleoAutoScanner.shortcutKeys(ModControls.shortcut("x", "pad:CROSS")), null,
                "pad CROSS (16, VK SHIFT's number): none");
        FloatingShortcut.Result fs = FloatingShortcut.parseAuto(
                CleoAutoScanner.shortcutKeys(ModControls.shortcut("x", "TAB+K")), "", 0.5f, 0.5f);
        Check.that(fs.shortcut != null, "the dialog takes TAB+K: " + fs.error);
    }

    static boolean holds(int[] big, int[] small) {
        for (int c : small) {
            boolean in = false;
            for (int b : big)
                in |= b == c;
            if (!in)
                return false;
        }
        return true;
    }

    static boolean hintOf(List<ModControls.Shortcut> rows, String hint) {
        for (ModControls.Shortcut r : rows)
            if (r.hint.replace(" (lepas)", "").equals(hint))
                return true;
        return false;
    }

    static String refined(List<ModControls.Shortcut> rows, ModControls.Shortcut v55) {
        for (ModControls.Shortcut r : rows)
            if (r.type == v55.type && holds(r.codes, v55.codes))
                return r.hint;
        return "?";
    }

    static int indexOf(CleoAutoScanner.Script s, String hint) {
        for (int i = 0; i < s.extra.size(); i++)
            if (s.extra.get(i).hint.equals(hint))
                return i;
        return 0;
    }

    static CleoAutoScanner.Script find(List<CleoAutoScanner.Script> list, String title) {
        for (CleoAutoScanner.Script s : list)
            if (s.title().equals(title))
                return s;
        return null;
    }

    static void write(File f, byte[] data) throws IOException {
        f.getParentFile().mkdirs();
        try (FileOutputStream out = new FileOutputStream(f)) {
            out.write(data);
        }
    }

    static void realScripts() {
        Check.begin("the v7.1 folder (read-only): each v55 row is still offered; the walk finishes or falls back",
                "REG-236");
        File game = new File(GAME);
        if (!new File(game, "CLEO").isDirectory()) {
            System.out.println("    SKIP: the v7.1 folder is not on this machine");
            return;
        }
        CleoAutoScanner.clearCache();
        Map<String, File> scripts = CleoAutoScanner.scripts(game, Collections.<String>emptyList());
        int scanned = 0, complete = 0, lost = 0, v55rows = 0, now = 0;
        for (Map.Entry<String, File> e : scripts.entrySet()) {
            byte[] data = CleoAutoScanner.read(e.getValue());
            if (data == null)
                continue;
            scanned++;
            CleoAutoScanner.Script old = CleoAutoScanner.scan(e.getValue().getName(), data);
            CleoAutoScanner.Script fresh = CleoAutoScanner.scan(e.getValue().getName(), data, analyzer);
            if (!fresh.partial)
                complete++;
            // a v55 row is covered when an offered row of the same type holds all of its keys: the walk reads an
            // "if and" of RMB, X and a state as RMB+X, where v55's pattern offered X alone (which never switches it)
            List<ModControls.Shortcut> offered = new ArrayList<ModControls.Shortcut>(fresh.rows);
            offered.addAll(fresh.extra);
            now += offered.size();
            for (ModControls.Shortcut row : old.rows) {
                v55rows++;
                boolean covered = false;
                for (ModControls.Shortcut o : offered)
                    if (o.type == row.type && (row.type == ModControls.CHEAT ? row.word.equals(o.word)
                            : holds(o.codes, row.codes)))
                        covered = true;
                if (!covered) {
                    lost++;
                    System.out.println("    lost " + e.getKey() + ": " + row.hint);
                } else if (!hintOf(offered, row.hint))
                    System.out.println("    refined " + e.getKey() + ": " + row.hint + " -> " + refined(offered, row));
            }
        }
        System.out.println("    v7.1 CLEO: " + scanned + " scripts, walk complete " + complete + ", v55 rows "
                + v55rows + ", now " + now + " keys");
        Check.that(scanned >= 30, "scripts read: " + scanned);
        Check.eq(lost, 0, "every v55 row covered (its keys in an offered row)");
        Check.that(now >= v55rows, "at least as many keys offered");
        Check.that(complete * 2 >= scanned, "most walks complete: " + complete + "/" + scanned);
        // modloader/Cheat Menu/cleo/ in v7.1: found by name, as the AUTO tab finds it
        File cheat = scripts.get("cheat indonesia.cs");
        Check.that(cheat != null && cheat.isFile(), "Cheat Indonesia.cs among the scripts");
        if (cheat != null && cheat.isFile()) {
            CleoAutoScanner.Script s = CleoAutoScanner.scan(cheat.getName(), CleoAutoScanner.read(cheat), analyzer);
            System.out.println("    Cheat Indonesia.cs: partial=" + s.partial + " rows=" + s.rows.size() + " extra="
                    + s.extra.size() + " unresolved=" + s.unresolved.size());
            Check.that(s.rows.size() + s.extra.size() > 0, "Cheat Indonesia: keys found");
            // its time / weather menus' arrows (+0x18BD, +0xC1DB: a test a frame or in four) are offered
            Set<String> hints = new HashSet<String>();
            for (ModControls.Shortcut row : s.rows)
                hints.add(row.hint);
            for (ModControls.Shortcut row : s.extra)
                hints.add(row.hint);
            Check.that(hints.contains("Right") && hints.contains("Left") && hints.contains("Up")
                    && hints.contains("Down"), "the arrows: " + hints);
            Check.that(!s.partial, "walk complete");
        }
    }

    static void wiring() throws IOException {
        Check.begin("wiring: the game's scan uses the analyzer from the APK's assets; the AUTO tab shows every class",
                "REG-236");
        String game = read(JAVA + "GameActivity.java");
        String menu = read(JAVA + "GtaMenu.java");
        String view = read(JAVA + "TouchControlsView.java");
        String picker = read(JAVA + "WorldPicker.java");
        Check.that(menu.contains("fixed[0].heading(\"Dunia game\")")
                && !read(JAVA + "InGameSettingsDialog.java").contains("DUNIA GAME")
                && !picker.contains("AlertDialog") && !picker.contains("TimePickerDialog")
                && picker.contains("GameActivity.nativeGameOption(option,value)")
                && view.contains("showInGameSettings(true)") && game.contains("showInGameSettings(false)"),
                "world actions under CLEO, separate overlay and pause styles");
        Check.that(game.contains("CleoAutoScanner.scanFolder(gameDir, off, config, cleoAnalyzer())"), "analyzer");
        Check.that(game.contains("getAssets().open(CleoDependencyScanner.TABLE_ASSET)"), "the table asset");
        Check.that(menu.contains("fillAutoScript(auto, script);"), "AUTO: fillAutoScript");
        Check.that(menu.contains("if (script.actionCount() == 0)") && menu.contains("if (!shortcut.detectedAction)")
                && menu.contains("link.page = auto;") && menu.contains("back.page = index;"), "named action submenus");
        Check.that(!menu.contains("addSection(auto, script,") && menu.contains("for (String conflict : script.conflicts)"),
                "raw polls hidden, conflicts retained");
        Check.that(view.contains("case GtaMenu.ADD_SHORTCUT:") && view.contains("toolbarHost.addShortcut(item.word, \"\")"),
                "[+] opens the dialog");
        Check.that(game.contains("keys.setText(presetKeys);"), "the dialog filled in");
        String scanner = read(JAVA + "CleoAutoScanner.java");
        Check.that(!scanner.contains("MAX_ROWS_PER_SCRIPT") && !scanner.contains("MAX_ROWS_PER_PACK"), "caps gone");
    }
}
