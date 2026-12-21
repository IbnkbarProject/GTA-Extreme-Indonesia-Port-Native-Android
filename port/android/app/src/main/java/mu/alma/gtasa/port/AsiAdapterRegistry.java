package mu.alma.gtasa.port;

import java.util.Locale;

/**
 * v1.1.0 (56) P09/P10: ASI compatibility Layer C in the launcher: the same adapter table as the game's
 * port/linux/platform/asi_adapters.h (tests/java AsiAdapterTest reads the header and compares), the Plugin Manager's
 * status of a plugin file, and its columns (Terdeteksi / Kompatibel / Aktif / Dimuat / Diverifikasi runtime).
 *
 * A Windows .asi never runs: a known one (by SHA-256) may have a native adapter, written for this game, that gives the
 * features the game can give. Plain Java (no Android imports) for host unit tests.
 */
final class AsiAdapterRegistry {

    private AsiAdapterRegistry() {
    }

    enum Support {
        NATIVE("native"), MAPPED("sudah ada di game"), EXPERIMENTAL("eksperimental"), NONE("tidak tersedia");

        final String label;

        Support(String label) {
            this.label = label;
        }
    }

    /** asi_adapters.h Status, same order and names. */
    enum Status {
        NATIVE_ANDROID("native_android", "Native Android"),
        NATIVE_ADAPTER("native_adapter", "Native Compatibility Adapter"),
        PARTIAL("partial", "Native Compatibility Adapter (sebagian)"),
        EXPERIMENTAL("experimental", "Eksperimental"),
        DETECTED_ONLY("detected_only", "Terdeteksi (adapter mati)"),
        MISSING_DEPENDENCY("missing_dependency", "Dependensi tidak ada"),
        WRONG_ABI("wrong_abi", "ABI salah"),
        UNSUPPORTED_PE("unsupported_pe", "Windows PE tidak didukung"),
        DISABLED("disabled", "Nonaktif"),
        BLOCKED_SAFE_MODE("blocked_safe_mode", "Diblokir Safe Mode"),
        RUNTIME_ERROR("runtime_error", "Error saat berjalan");

        final String id, label;

        Status(String id, String label) {
            this.id = id;
            this.label = label;
        }
    }

    static final class Feature {
        final String id, label, how;
        final Support support;

        Feature(String id, String label, Support support, String how) {
            this.id = id;
            this.label = label;
            this.support = support;
            this.how = how;
        }
    }

    static final class Adapter {
        final String id, file, sha256;
        final long size;
        final Feature[] features;

        Adapter(String id, String file, String sha256, long size, Feature[] features) {
            this.id = id;
            this.file = file;
            this.sha256 = sha256;
            this.size = size;
            this.features = features;
        }

        Feature feature(String id) {
            for (Feature f : features)
                if (f.id.equals(id))
                    return f;
            return null;
        }
    }

    static final Adapter CACMODS = new Adapter("cacmods", "cacmods.asi",
            "cd4bed33f67a8cbc8bb12b8743aa224cf7d39d14493f6b06edd714e2f790023a", 654336L, new Feature[]{
            new Feature("weather", "Weather Changer", Support.NATIVE,
                    "Cuaca dipilih lewat CWeather::ForceWeatherNow (bisa dikunci)"),
            new Feature("time", "Time Changer", Support.NATIVE, "Jam dipilih lewat CClock::SetGameClock (bisa dikunci)"),
            new Feature("live_fps", "Live FPS", Support.NATIVE, "FPS yang diukur game, satu baris HUD"),
            new Feature("damage", "Damage Informer", Support.NATIVE,
                    "Damage yang diberikan pemain ke ped/kendaraan (single player), dari perhitungan damage game"),
            new Feature("thermal", "Thermal Vision", Support.EXPERIMENTAL,
                    "CPostEffects infrared; tampilan di GPU HP belum diuji"),
            new Feature("fps_limit", "FPS Unlock / Max FPS / Min FPS", Support.MAPPED,
                    "Menu game: Display Setup > Frame Limiter"),
            new Feature("fps_boost", "FPS Boost", Support.MAPPED, "GRAPHICS > PRESET KENTANG (FPS)"),
            new Feature("aspect", "Aspect Ratio", Support.MAPPED,
                    "Widescreen Fix + Hor+ bawaan (switch Widescreen di GRAPHICS)"),
            new Feature("brightness", "Brightness Fix", Support.MAPPED,
                    "Kecerahan game (Display Setup > Brightness = KECERAHAN di GRAPHICS): gamma ramp rumus PC, "
                    + "sekali di present pass (uji host); cara kerja fitur cacmods tidak terdokumentasi; "
                    + "tampilan HP belum diuji"),
            new Feature("fake_fps", "Fake FPS", Support.NONE, "Tidak dibuat: angka FPS palsu"),
            new Feature("y_axis", "Y-Axis Fix", Support.NONE,
                    "Perbaikan sensitivitas mouse PC; kamera sentuh tidak memakainya"),
            new Feature("bike_spam", "Auto Bike Spam", Support.NONE,
                    "Fitur SA-MP (spam tombol sepeda untuk server): tidak tersedia"),
    });

    static final Adapter VHUD = new Adapter("vhud", "v_hud_.asi",
            "1bee0cfd7769965379347f26f7b711fb3ac3bb047d6df8db9e087d4d51dd6bfb", 354816, new Feature[] {
            new Feature("radar_vitals", "Health, armour, breath", Support.NATIVE, "Bar di bawah minimap"),
            new Feature("palette", "hudcolor.dat", Support.NATIVE, "Warna bar dari data HUD"),
            new Feature("windows_ui", "Menu, radio, FXC", Support.NONE, "Membutuhkan plugin dan renderer PC"),
    });
    static final Adapter[] ADAPTERS = {CACMODS, VHUD};

    /** The adapter for a file of this SHA-256 (hex, any case), or null. */
    static Adapter find(String sha256) {
        if (sha256 == null || sha256.length() != 64)
            return null;
        String s = sha256.toLowerCase(Locale.ROOT);
        for (Adapter a : ADAPTERS)
            if (a.sha256.equals(s))
                return a;
        return null;
    }

    static Adapter findId(String id) {
        for (Adapter a : ADAPTERS)
            if (a.id.equals(id))
                return a;
        return null;
    }

    /** asi_adapters.h AdapterStatus. */
    static Status adapterStatus(Adapter a) {
        int nat = 0, none = 0, exp = 0;
        for (Feature f : a.features) {
            if (f.support == Support.NATIVE)
                nat++;
            else if (f.support == Support.NONE)
                none++;
            else if (f.support == Support.EXPERIMENTAL)
                exp++;
        }
        if (nat == 0 && exp > 0)
            return Status.EXPERIMENTAL;
        return none > 0 || exp > 0 ? Status.PARTIAL : Status.NATIVE_ADAPTER;
    }

    /** asi_adapters.h Decide, from the inspector's report. */
    static Status decide(AsiInspector.Report r, boolean enabled, boolean safeMode, boolean runtimeError) {
        if (r == null)
            return Status.UNSUPPORTED_PE;
        if (r.verdict == AsiInspector.Verdict.WINDOWS_PE) {
            Adapter a = find(r.sha256);
            if (a == null)
                return Status.UNSUPPORTED_PE;
            if (safeMode)
                return Status.BLOCKED_SAFE_MODE;
            if (!enabled)
                return Status.DETECTED_ONLY;
            if (runtimeError)
                return Status.RUNTIME_ERROR;
            return adapterStatus(a);
        }
        if (r.verdict == AsiInspector.Verdict.WRONG_ABI)
            return Status.WRONG_ABI;
        boolean elf = r.verdict == AsiInspector.Verdict.NATIVE_API || r.verdict == AsiInspector.Verdict.NATIVE_ASI
                || r.verdict == AsiInspector.Verdict.NATIVE_NO_ENTRY;
        if (!elf)
            return Status.UNSUPPORTED_PE;
        if (!r.missing.isEmpty())
            return Status.MISSING_DEPENDENCY;
        if (safeMode)
            return Status.BLOCKED_SAFE_MODE;
        if (!enabled)
            return Status.DISABLED;
        if (runtimeError || r.verdict == AsiInspector.Verdict.NATIVE_NO_ENTRY)
            return Status.RUNTIME_ERROR;
        return Status.NATIVE_ANDROID;
    }

    /**
     * The Plugin Manager's columns. loaded: this session's runtime_status.json said loaded/running (null: no session
     * yet). Runtime verified is never claimed from here: only a device test says that.
     */
    static String columns(Status s, AsiInspector.Report r, boolean enabled, Boolean loaded) {
        boolean compatible = s == Status.NATIVE_ANDROID || s == Status.NATIVE_ADAPTER || s == Status.PARTIAL
                || s == Status.EXPERIMENTAL || s == Status.DETECTED_ONLY || s == Status.DISABLED
                || s == Status.BLOCKED_SAFE_MODE;
        String partly = s == Status.PARTIAL || s == Status.EXPERIMENTAL
                || (s == Status.DETECTED_ONLY && r != null && find(r.sha256) != null
                && adapterStatus(find(r.sha256)) != Status.NATIVE_ADAPTER) ? "sebagian" : "ya";
        boolean active = compatible && enabled && s != Status.DISABLED && s != Status.DETECTED_ONLY
                && s != Status.BLOCKED_SAFE_MODE;
        if (s == Status.UNSUPPORTED_PE) loaded = Boolean.FALSE;
        return "Terdeteksi: ya • Kompatibel: " + (compatible ? partly : "tidak") + " • Aktif: " + (active ? "ya" : "tidak")
                + " • Dimuat: " + (loaded == null ? "-" : loaded ? "ya" : "tidak")
                + " • Diverifikasi runtime: belum (PENDING DEVICE TEST)";
    }

    /** The feature table for DETAIL. */
    static String featureText(Adapter a) {
        StringBuilder b = new StringBuilder("Adapter native ").append(a.id).append(" (file asli tidak dijalankan):\n");
        for (Feature f : a.features)
            b.append("• ").append(f.label).append(" — ").append(f.support.label).append(": ").append(f.how).append('\n');
        return b.toString();
    }
}
