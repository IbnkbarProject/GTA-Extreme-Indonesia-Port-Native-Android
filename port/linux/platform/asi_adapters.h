// v1.1.0 (56) P09/P10: ASI compatibility Layer C, the adapter registry (docs/ASI_COMPATIBILITY.md). C++98, no game
// headers: host-tested (tests/cpp/test_asi_adapters.cpp), and the launcher's AsiAdapterRegistry.java is checked
// against this table.
//
// A Windows .asi never runs here (32-bit x86 PE, Win32, D3D9, patches into gta_sa.exe 1.0 US). For a file known by
// its SHA-256, an adapter written natively for this port gives the features the game can give through its own code
// (adapter_services.h, Layer D/E). The user's file is only fingerprinted, never opened by the game or changed. One
// adapter per feature; each feature says honestly what it is:
//   SUPPORT_NATIVE        the adapter does it, through the engine
//   SUPPORT_MAPPED        the game already has it as a setting: the adapter points there, never a second copy
//   SUPPORT_EXPERIMENTAL  done, but its look on a phone's GPU is not proven (PENDING DEVICE TEST)
//   SUPPORT_NONE          not given, with the reason (multiplayer only, a PC mouse fix, a fake number ...)
// The adapter is OFF until the player turns it on, never runs in Safe Mode, and costs one check a frame while off.
#pragma once
#include <string.h>

namespace asi_adapters {

// the Plugin Manager's status of one plugin file (the launcher's labels: AsiAdapterRegistry.Status)
enum Status
{
    STATUS_NATIVE_ANDROID,      // an ELF for this ABI with an entry point: asi_loader.cpp runs it
    STATUS_NATIVE_ADAPTER,      // a known Windows .asi with a native adapter, on and running
    STATUS_PARTIAL,             // its adapter is on, some features are not given
    STATUS_EXPERIMENTAL,        // its adapter is on, only experimental features given
    STATUS_DETECTED_ONLY,       // a known Windows .asi with an adapter, the adapter off
    STATUS_MISSING_DEPENDENCY,  // an ELF needing a library Android / the APK lacks
    STATUS_WRONG_ABI,           // an ELF for another ABI
    STATUS_UNSUPPORTED_PE,      // a Windows PE with no adapter
    STATUS_DISABLED,            // turned off in the Plugin Manager
    STATUS_BLOCKED_SAFE_MODE,   // Safe Mode: nothing of it runs
    STATUS_RUNTIME_ERROR,       // it failed this session (runtime_status.json)
    STATUS_COUNT
};

enum Support
{
    SUPPORT_NATIVE,
    SUPPORT_MAPPED,
    SUPPORT_EXPERIMENTAL,
    SUPPORT_NONE
};

struct Feature
{
    const char *id;     // stable (launcher.conf keys, the tests)
    const char *label;  // as the .asi's own menu names it
    int support;
    const char *how;    // where it is in the game, or why not (Indonesian, the launcher shows it)
};

struct Adapter
{
    const char *id;
    const char *file;    // the usual file name (lower case), for the report only: the match is the SHA-256
    const char *sha256;  // lower-case hex of the file it was made for
    const Feature *features;
    int count;
};

// cacmods.asi (654,336 bytes): its menu's labels are in its strings ("Weather Changer", "FPS Funcs", ...); it imports
// d3dx9_43, KERNEL32, USER32 (GetAsyncKeyState, GetKeyState), IMM32 and names samp.dll / imgui: an ImGui menu for
// SA-MP. Read only as data (P10 analysis, docs/ASI_COMPATIBILITY.md); nothing of it is copied or run.
static const Feature kCacmodsFeatures[] = {
    {"weather", "Weather Changer", SUPPORT_NATIVE, "Cuaca dipilih lewat CWeather::ForceWeatherNow (bisa dikunci)"},
    {"time", "Time Changer", SUPPORT_NATIVE, "Jam dipilih lewat CClock::SetGameClock (bisa dikunci)"},
    {"live_fps", "Live FPS", SUPPORT_NATIVE, "FPS yang diukur game, satu baris HUD"},
    {"damage", "Damage Informer", SUPPORT_NATIVE,
     "Damage yang diberikan pemain ke ped/kendaraan (single player), dari perhitungan damage game"},
    {"thermal", "Thermal Vision", SUPPORT_EXPERIMENTAL, "CPostEffects infrared; tampilan di GPU HP belum diuji"},
    {"fps_limit", "FPS Unlock / Max FPS / Min FPS", SUPPORT_MAPPED, "Menu game: Display Setup > Frame Limiter"},
    {"fps_boost", "FPS Boost", SUPPORT_MAPPED, "GRAPHICS > PRESET KENTANG (FPS)"},
    {"aspect", "Aspect Ratio", SUPPORT_MAPPED, "Widescreen Fix + Hor+ bawaan (switch Widescreen di GRAPHICS)"},
    {"brightness", "Brightness Fix", SUPPORT_MAPPED,
     "Kecerahan game (Display Setup > Brightness = KECERAHAN di GRAPHICS): gamma ramp rumus PC, sekali di "
     "present pass (uji host); cara kerja fitur cacmods tidak terdokumentasi; tampilan HP belum diuji"},
    {"fake_fps", "Fake FPS", SUPPORT_NONE, "Tidak dibuat: angka FPS palsu"},
    {"y_axis", "Y-Axis Fix", SUPPORT_NONE, "Perbaikan sensitivitas mouse PC; kamera sentuh tidak memakainya"},
    {"bike_spam", "Auto Bike Spam", SUPPORT_NONE, "Fitur SA-MP (spam tombol sepeda untuk server): tidak tersedia"},
};

static const Feature kVHudFeatures[] = {
    {"radar_vitals", "Health, armour, breath", SUPPORT_NATIVE, "Bar di bawah minimap"},
    {"palette", "hudcolor.dat", SUPPORT_NATIVE, "Warna bar dari data HUD"},
    {"windows_ui", "Menu, radio, FXC", SUPPORT_NONE, "Membutuhkan plugin dan renderer PC"},
};
static const Adapter kAdapters[] = {
    {"vhud", "v_hud_.asi", "1bee0cfd7769965379347f26f7b711fb3ac3bb047d6df8db9e087d4d51dd6bfb", kVHudFeatures, 3},
    {"cacmods", "cacmods.asi", "cd4bed33f67a8cbc8bb12b8743aa224cf7d39d14493f6b06edd714e2f790023a", kCacmodsFeatures,
     (int)(sizeof(kCacmodsFeatures) / sizeof(kCacmodsFeatures[0]))},
};

static const int kAdapterCount = (int)(sizeof(kAdapters) / sizeof(kAdapters[0]));

inline int HexValue(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

// the adapter made for a file of this SHA-256 (64 hex digits, any case), or NULL
inline const Adapter *Find(const char *sha256)
{
    if (!sha256 || strlen(sha256) != 64)
        return NULL;
    for (int a = 0; a < kAdapterCount; a++)
    {
        bool same = true;
        for (int i = 0; i < 64 && same; i++)
        {
            int x = HexValue(sha256[i]);
            same = x >= 0 && x == HexValue(kAdapters[a].sha256[i]);
        }
        if (same)
            return &kAdapters[a];
    }
    return NULL;
}

inline const Adapter *FindId(const char *id)
{
    for (int a = 0; id && a < kAdapterCount; a++)
        if (!strcmp(kAdapters[a].id, id))
            return &kAdapters[a];
    return NULL;
}

// what is known of one file
enum Format
{
    FORMAT_ELF_OK,     // this ABI, a shared library
    FORMAT_ELF_OTHER,  // another ABI / not a shared library
    FORMAT_PE,
    FORMAT_OTHER
};

struct Input
{
    int format;
    bool hasEntry;       // ELF: InitializeASI or the GTA IND API
    bool missingLibs;    // ELF: a DT_NEEDED Android / the APK lacks
    const Adapter *adapter;  // PE: Find(sha256)
    bool enabled;        // the Plugin Manager (plugins.conf) / the adapter's switch
    bool safeMode;
    bool runtimeError;   // this session's runtime_status.json says failed
};

// the adapter's status while on: native when every feature is given (natively or mapped), partial when some are not,
// experimental when nothing but experimental ones are
inline Status AdapterStatus(const Adapter &a)
{
    int native = 0, none = 0, experimental = 0;
    for (int i = 0; i < a.count; i++)
    {
        if (a.features[i].support == SUPPORT_NATIVE)
            native++;
        else if (a.features[i].support == SUPPORT_NONE)
            none++;
        else if (a.features[i].support == SUPPORT_EXPERIMENTAL)
            experimental++;
    }
    if (native == 0 && experimental > 0)
        return STATUS_EXPERIMENTAL;
    return none > 0 || experimental > 0 ? STATUS_PARTIAL : STATUS_NATIVE_ADAPTER;
}

inline Status Decide(const Input &in)
{
    if (in.format == FORMAT_PE)
    {
        if (!in.adapter)
            return STATUS_UNSUPPORTED_PE;  // never runs: no switch makes it run
        if (in.safeMode)
            return STATUS_BLOCKED_SAFE_MODE;
        if (!in.enabled)
            return STATUS_DETECTED_ONLY;
        if (in.runtimeError)
            return STATUS_RUNTIME_ERROR;
        return AdapterStatus(*in.adapter);
    }
    if (in.format == FORMAT_ELF_OTHER)
        return STATUS_WRONG_ABI;
    if (in.format != FORMAT_ELF_OK)
        return STATUS_UNSUPPORTED_PE;  // not a plugin the game can load (the launcher labels it by its format)
    if (in.missingLibs)
        return STATUS_MISSING_DEPENDENCY;
    if (in.safeMode)
        return STATUS_BLOCKED_SAFE_MODE;
    if (!in.enabled)
        return STATUS_DISABLED;
    if (in.runtimeError || !in.hasEntry)
        return STATUS_RUNTIME_ERROR;
    return STATUS_NATIVE_ANDROID;
}

inline const char *StatusName(Status s)
{
    static const char *const kNames[STATUS_COUNT] = {
        "native_android", "native_adapter", "partial", "experimental", "detected_only", "missing_dependency",
        "wrong_abi", "unsupported_pe", "disabled", "blocked_safe_mode", "runtime_error"};
    return s >= 0 && s < STATUS_COUNT ? kNames[s] : "unknown";
}

}  // namespace asi_adapters
