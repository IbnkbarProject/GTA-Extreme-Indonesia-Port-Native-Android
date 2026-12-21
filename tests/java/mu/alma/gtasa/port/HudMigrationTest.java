// PRODUCTION: NativeControls.java HudLayoutManager.java RadarScale.java InputContract.java HudBackupStore.java LauncherSettings.java
package mu.alma.gtasa.port;

import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.TreeMap;

/**
 * v1.1.0 (56) P08: the HUD editor's sub-contexts and the contextual buttons' saved places, and hud_layout.ini schema 2.
 * REG-264: sub-contexts: stable ids, a play context each, the buttons the moment really shows; every action editable.
 * REG-265: saved places: parsed defensively, kept only where free, else automatic; the pad's own buttons never move.
 * REG-266: hud_layout.ini v1 -> v2: once, the v1 file backed up first, every value the same, unknown lines kept.
 * REG-267: zero overlap: every screen x inset x size x radar x HUD style x steering x sub-context x saved places.
 */
public final class HudMigrationTest {

    private static final int[][] SCREENS = {
            {1280, 720}, {1366, 768}, {1600, 720}, {1920, 1080}, {2160, 1080}, {2340, 1080}, {2400, 1080},
            {2560, 1080}, {2560, 1440}, {2048, 1536}, {1920, 1200}
    };

    private static String javaSrc() {
        return System.getProperty("gtaind.javasrc", "port/android/app/src/main/java");
    }

    private static String read(String path) {
        try {
            return new String(Files.readAllBytes(Paths.get(path)), StandardCharsets.UTF_8).replace("\r", "");
        } catch (IOException e) {
            return "";
        }
    }

    private static int bit(int action) {
        return 1 << action;
    }

    private static NativeControls.SubContext sub(String id) {
        for (NativeControls.SubContext s : NativeControls.SUB_CONTEXTS)
            if (s.id.equals(id))
                return s;
        return null;
    }

    private static void subContexts() {
        Check.begin("sub-contexts", "REG-264");
        String[] ids = {"COMBAT", "JETPACK", "PARACHUTE", "SNIPER", "PHOTO", "SWIM", "CONVERSATION", "CAR", "MOTOR",
                "CYCLE", "SPECIAL", "TANK", "HELI", "PLANE", "CANOPY", "HYDRAULICS", "INTERACT", "CRANE", "RECRUIT", "DISBAND"};
        Check.eq(NativeControls.SUB_CONTEXTS.length, ids.length, "20 sub-contexts");
        Set<String> seen = new HashSet<String>();
        int union = 0;
        for (int i = 0; i < ids.length; i++) {
            NativeControls.SubContext s = NativeControls.SUB_CONTEXTS[i];
            Check.eq(s.id, ids[i], "stable id " + i);
            Check.that(seen.add(s.label), "label unique " + s.label);
            Check.that(s.context == HudLayoutManager.FOOT || s.context == HudLayoutManager.VEHICLE
                    || s.context == HudLayoutManager.BIKE || s.context == HudLayoutManager.AIR, s.id + " over a play context");
            Check.that(s.mask() != 0, s.id + " shows buttons");
            Check.eq(s.mask(), NativeControls.shown(s.snapshot(), true, s.context, false), s.id + ": the real rule");
            union |= s.mask();
        }
        Check.eq(union, (1 << InputContract.ACT_COUNT) - 1, "every contextual button can be placed in some sub-context");
        // what each moment shows
        Check.eq(sub("JETPACK").mask(), bit(InputContract.ACT_JETPACK_DROP) | bit(InputContract.ACT_JETPACK_UP)
                | bit(InputContract.ACT_JETPACK_DOWN) | bit(InputContract.ACT_FOOT_BEHIND), "jetpack");
        Check.eq(sub("PARACHUTE").mask(), bit(InputContract.ACT_PARACHUTE_OPEN) | bit(InputContract.ACT_FOOT_BEHIND), "open");
        Check.eq(sub("CANOPY").mask(), bit(InputContract.ACT_PARACHUTE_BRAKE)
                | bit(InputContract.ACT_FOOT_BEHIND), "parachute");
        Check.eq(sub("SNIPER").mask(), bit(InputContract.ACT_SNIPER_ZOOM_IN) | bit(InputContract.ACT_SNIPER_ZOOM_OUT)
                | bit(InputContract.ACT_FOOT_BEHIND), "sniper");
        Check.eq(sub("CONVERSATION").mask() & (bit(InputContract.ACT_CONV_YES) | bit(InputContract.ACT_CONV_NO)),
                bit(InputContract.ACT_CONV_YES) | bit(InputContract.ACT_CONV_NO), "conversation");
        Check.that((sub("CYCLE").mask() & bit(InputContract.ACT_WHEELIE_UP)) != 0, "cycle: wheelie");
        Check.that((sub("TANK").mask() & bit(InputContract.ACT_TURRET_LEFT)) != 0, "tank: turret");
        Check.that((sub("CAR").mask() & bit(InputContract.ACT_NITRO)) != 0, "car: nitro");
        Check.eq(sub("HELI").context, HudLayoutManager.AIR, "heli over AIR");
        Check.eq(sub("MOTOR").context, HudLayoutManager.BIKE, "motor over BIKE");
        Check.eq(NativeControls.overrideKey(HudLayoutManager.VEHICLE), "layout.native.v1.1", "key per play context");
    }

    private static List<HudLayoutManager.Slot> copy(List<HudLayoutManager.Slot> slots) {
        List<HudLayoutManager.Slot> out = new ArrayList<HudLayoutManager.Slot>();
        for (HudLayoutManager.Slot s : slots) {
            HudLayoutManager.Slot c = new HudLayoutManager.Slot(s.id, s.x, s.y, s.r);
            c.factor = s.factor;
            out.add(c);
        }
        return out;
    }

    private static HudLayoutManager.Slot find(List<HudLayoutManager.Slot> slots, String id) {
        for (HudLayoutManager.Slot s : slots)
            if (s.id.equals(id))
                return s;
        return null;
    }

    private static void savedPlaces() {
        Check.begin("saved places", "REG-265");
        Check.that(NativeControls.savedPlace("jetpack_up,0.8,0.4,1.25;", "jetpack_up") != null, "parsed");
        float[] p = NativeControls.savedPlace("x,1,1,1;jetpack_up,0.8,0.4,1.25;", "jetpack_up");
        Check.that(p != null && p[0] == 0.8f && p[1] == 0.4f && p[2] == 1.25f, "values");
        String[] broken = {"jetpack_up,NaN,0.4,1;", "jetpack_up,1.2,0.4,1;", "jetpack_up,0.8,-0.1,1;",
                "jetpack_up,0.8,0.4,3;", "jetpack_up,0.8,0.4,0.5;", "jetpack_up,a,b,c;", "jetpack_up,0.8,0.4;", ""};
        for (String b : broken)
            Check.eq(NativeControls.savedPlace(b, "jetpack_up"), null, "ignored: '" + b + "'");
        Check.eq(NativeControls.savedPlace(null, "jetpack_up"), null, "null");
        String v = NativeControls.withPlace("", "jetpack_up", 0.8f, 0.4f, 1f);
        v = NativeControls.withPlace(v, "jetpack_down", 0.9f, 0.4f, 1f);
        v = NativeControls.withPlace(v, "jetpack_up", 0.7f, 0.5f, 1.5f);
        Check.eq(v, "jetpack_down,0.9,0.4,1.0;jetpack_up,0.7,0.5,1.5;", "replaced, not doubled");
        Check.eq(NativeControls.withPlace(v, "jetpack_down", 0, 0, 0), "jetpack_up,0.7,0.5,1.5;", "taken away");
        Check.eq(NativeControls.withPlace(v, "cross", 0.5f, 0.5f, 1f), v, "not a contextual slot: not saved");
        Check.eq(NativeControls.withPlace("junk;;jetpack_up,0.7,0.5,1.5;", "x", 0, 0, 0), "jetpack_up,0.7,0.5,1.5;",
                "junk rows dropped");

        float w = 1920, h = 1080, scale = 1f;
        HudLayoutManager.setRadarScale(1f);
        HudLayoutManager.Zone[] zones = HudLayoutManager.zones(false, w, h);
        List<HudLayoutManager.Slot> pad = HudLayoutManager.layout(HudLayoutManager.FOOT, w, h, scale, false, true,
                false, "");
        List<HudLayoutManager.Slot> before = copy(pad);
        int mask = sub("JETPACK").mask();
        List<HudLayoutManager.Slot> auto = NativeControls.place(mask, pad, zones, w, h, scale, 0, 0, null, "");
        // a free place is kept exactly
        HudLayoutManager.Slot first = auto.get(0);
        float fx = 0.62f, fy = 0.36f;
        String saved = NativeControls.withPlace("", first.id, fx, fy, 1f);
        HudLayoutManager.Slot probe = new HudLayoutManager.Slot(first.id, fx * w, fy * h, first.r);
        Check.that(NativeControls.fits(probe, pad, new ArrayList<HudLayoutManager.Slot>(), zones, w, h, 0, 0),
                "the test place is free");
        List<HudLayoutManager.Slot> moved = NativeControls.place(mask, pad, zones, w, h, scale, 0, 0, null, saved);
        HudLayoutManager.Slot got = find(moved, first.id);
        Check.that(got != null && Math.abs(got.x - fx * w) < 0.01f && Math.abs(got.y - fy * h) < 0.01f, "kept");
        Check.eq(moved.size(), auto.size(), "the others still placed");
        // a saved size
        String big = NativeControls.withPlace("", first.id, fx, fy, 1.5f);
        HudLayoutManager.Slot sized = find(NativeControls.place(mask, pad, zones, w, h, scale, 0, 0, null, big), first.id);
        Check.that(sized != null && Math.abs(sized.r - first.r * 1.5f) < 0.01f && sized.factor == 1.5f, "its size");
        // places no longer free: automatic
        HudLayoutManager.Slot fire = pad.get(pad.size() - 1);
        String[] blocked = {
                NativeControls.withPlace("", first.id, fire.x / w, fire.y / h, 1f),  // on a pad button
                NativeControls.withPlace("", first.id, 0.2f, 0.5f, 1f),              // the stick's half
                NativeControls.withPlace("", first.id, 0.999f, 0.5f, 1f),            // off the edge
                NativeControls.withPlace("", first.id, 0.06f, 0.85f, 1f),            // the radar
        };
        for (String b : blocked) {
            List<HudLayoutManager.Slot> out = NativeControls.place(mask, pad, zones, w, h, scale, 0, 0, null, b);
            HudLayoutManager.Slot s = find(out, first.id);
            Check.that(s != null && Math.abs(s.x - first.x) < 0.01f && Math.abs(s.y - first.y) < 0.01f,
                    "blocked place -> automatic: " + b);
        }
        // a notch: a place inside the inset falls back
        float edgeY = -1f;
        for (float y = 0.2f; y < 0.8f && edgeY < 0; y += 0.01f) {
            HudLayoutManager.Slot e = new HudLayoutManager.Slot(first.id, w - first.r * 1.3f, y * h, first.r);
            if (NativeControls.fits(e, pad, new ArrayList<HudLayoutManager.Slot>(), zones, w, h, 0, 0))
                edgeY = y;
        }
        Check.that(edgeY > 0, "a free place at the right edge");
        String edge = NativeControls.withPlace("", first.id, (w - first.r * 1.3f) / w, edgeY, 1f);
        HudLayoutManager.Slot noNotch = find(NativeControls.place(mask, pad, zones, w, h, scale, 0, 0, null, edge),
                first.id);
        Check.that(noNotch != null && Math.abs(noNotch.x - (w - first.r * 1.3f)) < 0.5f, "kept without a notch");
        HudLayoutManager.Slot inNotch = find(NativeControls.place(mask, pad, zones, w, h, scale, 0, w * 0.05f, null,
                edge), first.id);
        Check.that(inNotch != null && inNotch.x + inNotch.r <= w - w * 0.05f, "inset respected");
        // two saved places on top of each other: the first kept, the second automatic, never overlapping
        HudLayoutManager.Slot second = auto.get(1);
        String both = NativeControls.withPlace(saved, second.id, fx, fy, 1f);
        List<HudLayoutManager.Slot> two = NativeControls.place(mask, pad, zones, w, h, scale, 0, 0, null, both);
        Check.that(!find(two, first.id).overlaps(find(two, second.id)), "saved places never overlap");
        // the pad's own buttons never moved by any of it
        for (int i = 0; i < pad.size(); i++)
            Check.that(pad.get(i).x == before.get(i).x && pad.get(i).y == before.get(i).y && pad.get(i).r == before.get(i).r,
                    "pad untouched " + pad.get(i).id);
        Check.that(HudBackupStore.kept("layout.native.v1.0") && HudBackupStore.padLayout("layout.native.v1.3"),
                "backed up, and a pad layout");
    }

    private static File tmp;

    private static File fresh(String name) throws IOException {
        File dir = new File(tmp, name);
        dir.mkdirs();
        File f = new File(dir, HudBackupStore.FILE_NAME);
        f.delete();
        new File(dir, HudBackupStore.V1_BACKUP).delete();
        return f;
    }

    private static String v1Text() {
        return "; GTA Extreme Indonesia: HUD layout backup (restored after a reinstall)\n[hud_layout]\n"
                + "floating_shortcuts=Y\\eN|0.5|0.5\n"
                + "layout.classic_ps=l1,0.1,0.2,1.0;\n"
                + "layout.gta_mobile.v2.0=cross,0.8,0.7,1.25;\n"
                + "place.cheat=0.1,0.2\n"
                + "radar_scale=150\n"
                + "future.key=kept\\e1\n";
    }

    private static void migration() throws IOException {
        Check.begin("hud_layout.ini schema 2", "REG-266");
        Check.eq(HudBackupStore.schemaOf(v1Text()), 1, "v55 file: schema 1");
        File f = fresh("m1");
        Files.write(f.toPath(), v1Text().getBytes(StandardCharsets.UTF_8));
        Map<String, String> before = HudBackupStore.read(f);
        Check.that(before.size() >= 4, "v1 values read");
        Check.eq(HudBackupStore.migrate(f), HudBackupStore.Migration.MIGRATED, "migrated");
        File bak = new File(f.getParentFile(), HudBackupStore.V1_BACKUP);
        Check.eq(new String(Files.readAllBytes(bak.toPath()), StandardCharsets.UTF_8), v1Text(), "v1 kept whole first");
        String after = new String(Files.readAllBytes(f.toPath()), StandardCharsets.UTF_8);
        Check.eq(HudBackupStore.schemaOf(after), 2, "schema 2");
        Check.eq(HudBackupStore.read(f), before, "every place, size, panel, shortcut and radar size the same");
        Check.that(after.contains("future.key=kept\\e1\n"), "an unknown line kept as written");
        Check.that(!HudBackupStore.parse(after).containsKey("future.key"), "never into the prefs");
        Check.that(!HudBackupStore.parse(after).containsKey(HudBackupStore.KEY_SCHEMA), "nor the schema");
        Check.eq(HudBackupStore.migrate(f), HudBackupStore.Migration.CURRENT, "idempotent");
        Check.eq(new String(Files.readAllBytes(f.toPath()), StandardCharsets.UTF_8), after, "unchanged the second time");
        // a later save keeps the unknown line and writes the native places
        Map<String, String> values = new TreeMap<String, String>(before);
        values.put("layout.native.v1.0", "jetpack_up,0.7,0.5,1.0;");
        Check.that(HudBackupStore.write(f, values), "saved");
        Check.eq(HudBackupStore.read(f), values, "native places backed up");
        Check.that(new String(Files.readAllBytes(f.toPath()), StandardCharsets.UTF_8).contains("future.key=kept\\e1"),
                "unknown line survives a save");
        // an existing v1 backup is never overwritten
        File g = fresh("m2");
        File gbak = new File(g.getParentFile(), HudBackupStore.V1_BACKUP);
        Files.write(gbak.toPath(), "older".getBytes(StandardCharsets.UTF_8));
        Files.write(g.toPath(), v1Text().getBytes(StandardCharsets.UTF_8));
        Check.eq(HudBackupStore.migrate(g), HudBackupStore.Migration.MIGRATED, "migrated with a backup there");
        Check.eq(new String(Files.readAllBytes(gbak.toPath()), StandardCharsets.UTF_8), "older", "old backup kept");
        // a newer schema: untouched
        File n = fresh("m3");
        String v3 = HudBackupStore.HEADER + "\nschema=3\nlayout.classic_ps=1\nnew.thing=x\n";
        Files.write(n.toPath(), v3.getBytes(StandardCharsets.UTF_8));
        Check.eq(HudBackupStore.migrate(n), HudBackupStore.Migration.CURRENT, "newer schema left");
        Check.eq(new String(Files.readAllBytes(n.toPath()), StandardCharsets.UTF_8), v3, "bytes untouched");
        Check.that(!new File(n.getParentFile(), HudBackupStore.V1_BACKUP).exists(), "no backup made");
        // missing / broken
        File none = fresh("m4");
        Check.eq(HudBackupStore.migrate(none), HudBackupStore.Migration.NONE, "missing: nothing");
        Check.that(!none.exists(), "nothing created");
        File junk = fresh("m5");
        Files.write(junk.toPath(), "\u0000\u0001garbage without lines".getBytes(StandardCharsets.UTF_8));
        Check.eq(HudBackupStore.migrate(junk), HudBackupStore.Migration.MIGRATED, "junk: migrated");
        Check.that(new File(junk.getParentFile(), HudBackupStore.V1_BACKUP).isFile(), "but backed up whole first");
        Check.eq(HudBackupStore.schemaOf("schema=x\n"), 1, "a broken schema line: 1");
        // sync migrates and restores into empty prefs
        File s = fresh("m6");
        Files.write(s.toPath(), v1Text().getBytes(StandardCharsets.UTF_8));
        final Map<String, Object> prefs = new HashMap<String, Object>();
        HudBackupStore.Prefs p = new HudBackupStore.Prefs() {
            @Override
            public Map<String, ?> all() {
                return prefs;
            }

            @Override
            public void put(Map<String, String> v) {
                prefs.putAll(v);
            }
        };
        Check.eq(HudBackupStore.sync(p, s), HudBackupStore.Sync.RESTORED, "restored");
        Check.eq(prefs.get("layout.gta_mobile.v2.0"), "cross,0.8,0.7,1.25;", "layout as it was");
        Check.that(!prefs.containsKey("future.key") && !prefs.containsKey("schema"), "nothing unknown in the prefs");
        Check.eq(HudBackupStore.schemaOf(new String(Files.readAllBytes(s.toPath()), StandardCharsets.UTF_8)), 2,
                "sync migrated it");
        // the format the old reader reads: schema line is just one more unknown key to v55's parse
        Check.that(HudBackupStore.format(new TreeMap<String, String>()).contains("\nschema=2\n"), "schema line");
    }

    private static int matrix, dropped;

    private static void overlap() {
        Check.begin("zero overlap matrix", "REG-267");
        float[] sizes = {0.7f, 1.0f, 1.3f};
        float[] radars = {0.70f, 1.00f, 1.35f, 1.85f};
        for (int[] screen : SCREENS)
            for (float size : sizes)
                for (boolean android : new boolean[]{false, true})
                    for (boolean notch : new boolean[]{false, true})
                        for (float radar : radars)
                            for (NativeControls.SubContext sc : NativeControls.SUB_CONTEXTS)
                                for (boolean buttons : new boolean[]{false, true})
                                    for (int saved = 0; saved < 3; saved++)
                                        one(screen, size, android, notch, radar, sc, buttons, saved);
        HudLayoutManager.setRadarScale(HudLayoutManager.RADAR_SCALE);
        Check.that(matrix >= 11 * 3 * 2 * 2 * 4 * 14 * 2 * 3, "matrix ran: " + matrix);
        Check.eq(dropped, 0, "no button lost in any sub-context");
    }

    private static void one(int[] screen, float size, boolean android, boolean notch, float radar,
                            NativeControls.SubContext sc, boolean buttons, int saved) {
        float w = screen[0], h = screen[1];
        HudLayoutManager.setRadarScale(radar);
        float inL = notch ? w * 0.04f : 0f, inR = notch ? w * 0.03f : 0f;
        List<HudLayoutManager.Slot> pad = HudLayoutManager.layout(sc.context, w, h, size, android, true, buttons, "");
        HudLayoutManager.insetSlots(pad, w, inL, inR);
        HudLayoutManager.Zone[] zones = HudLayoutManager.zones(android, w, h);
        int mask = sc.mask();
        // saved places: none; the player's own (spread over the right half); all piled on one spot (only one fits)
        String overrides = "";
        int k = 0;
        for (int a = 0; a < NativeControls.SLOTS.length; a++) {
            if ((mask & (1 << a)) == 0)
                continue;
            if (saved == 1)
                overrides = NativeControls.withPlace(overrides, NativeControls.SLOTS[a], 0.58f + 0.07f * (k % 5),
                        0.30f + 0.12f * (k / 5), 1f);
            else if (saved == 2)
                overrides = NativeControls.withPlace(overrides, NativeControls.SLOTS[a], 0.7f, 0.4f, 1.25f);
            k++;
        }
        int[] lost = new int[1];
        List<HudLayoutManager.Slot> placed = NativeControls.place(mask, pad, zones, w, h, size, inL, inR, lost, overrides);
        matrix++;
        dropped += lost[0];
        String where = sc.id + " " + (int) w + "x" + (int) h + " size " + size + (android ? " android" : " pc")
                + (notch ? " notch" : "") + " radar " + radar + (buttons ? " buttons" : "") + " saved " + saved;
        Check.eq(placed.size(), Integer.bitCount(mask), "all placed: " + where);
        for (int i = 0; i < placed.size(); i++) {
            HudLayoutManager.Slot s = placed.get(i);
            boolean ok = s.x - s.r >= Math.max(w * 0.5f, inL) && s.x + s.r <= w - inR && s.y - s.r >= 0f && s.y + s.r <= h;
            for (HudLayoutManager.Slot o : pad)
                ok &= !s.overlaps(o);
            for (HudLayoutManager.Zone z : zones)
                ok &= !z.touches(s.x, s.y, s.r, w, h);
            for (int j = i + 1; j < placed.size(); j++)
                ok &= !s.overlaps(placed.get(j));
            if (!ok)
                Check.that(false, s.id + " clear: " + where);
        }
    }

    private static void wiring() {
        Check.begin("wiring", "REG-264");
        String editor = read(javaSrc() + "/mu/alma/gtasa/port/HudEditorActivity.java");
        Check.that(editor.contains("subChips[i] = chip(subBar, NativeControls.SUB_CONTEXTS[i].label, v -> {"), "chips");
        Check.that(editor.contains("current = NativeControls.SUB_CONTEXTS[index].context;"), "over its play context");
        Check.that(editor.contains("if (NativeControls.fits(selected,slots,extra,zones(androidHud,w,h),w,h,0,0)) {"),
                "a drop checked as in play");
        Check.that(editor.contains("for (Slot s : sub >= 0 ? extra : slots)"), "only contextual buttons move there");
        Check.that(editor.contains("else editor.putString(NativeControls.overrideKey(i),nativeDraft[i]);"), "SIMPAN saves");
        Check.that(editor.contains("nativeDraft[current] = NativeControls.withPlace(nativeDraft[current], NativeControls.SLOTS[a], 0, 0, 0);"),
                "RESET of a sub-context");
        Check.that(editor.contains("zones(androidHud,w,h), w, h, scale, 0, 0, saved)") && editor.contains("NativeControls.compose(NativeControls.SUB_CONTEXTS[sub]"),
                "preview placed as in play");
        String view = read(javaSrc() + "/mu/alma/gtasa/port/TouchControlsView.java");
        Check.that(view.contains("prefs.getString(NativeControls.overrideKey(context)") && view.contains("NativeControls.compose(nativeState, mobile") && view.contains("w, overrides);"),
                "the game uses the saved places");
        String backup = read(javaSrc() + "/mu/alma/gtasa/port/HudBackupStore.java");
        Check.that(backup.contains("        migrate(file);  // v1.1.0 (56) P08: once, before anything reads it"),
                "sync migrates first");
    }

    public static void main(String[] args) throws IOException {
        tmp = Files.createTempDirectory("hudmig").toFile();
        try {
            subContexts();
            savedPlaces();
            migration();
            overlap();
            wiring();
        } finally {
            delete(tmp);
        }
        Check.finish("HudMigrationTest");
    }

    private static void delete(File f) {
        File[] kids = f.listFiles();
        if (kids != null)
            for (File k : kids)
                delete(k);
        //noinspection ResultOfMethodCallIgnored
        f.delete();
    }

    @SuppressWarnings("unused")
    private static final List<String> UNUSED = Arrays.asList();
}
