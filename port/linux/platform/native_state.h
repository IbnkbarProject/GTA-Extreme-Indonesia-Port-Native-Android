// v1.1.0 (56) P06: the game state the on-screen controls follow, in one versioned snapshot (docs/INPUT_CONTRACT_v56.md).
// Standard C++98 + GCC/Clang __atomic builtins (tests/cpp/test_native_state.cpp runs it as it is).
//
// Up to v55 the overlay had only osw_linux.cpp's legacy word (bits 0-17, message 0x8001). v56 keeps that word bit for
// bit and adds a capability word, a vehicle category and the vehicle's model ID, built from the SAME evaluation of the
// frame and published together under one sequence number (v56 correction 4): the UI thread reads the four values of
// one frame or retries, never the legacy word of frame N with the capabilities of frame M. No C++ pointer crosses.
//
// The capability rules here are the engine's own, read from the source (lines in the contract document):
//   weapons      Vehicle.cpp GetPlaneWeaponFiringStatus / SelectPlaneWeapon, Automobile.cpp TankControl /
//                FireTruckControl: the button a model fires with
//   special axes Automobile.cpp ProcessControl's chain (FIRETRUK/SWATVAN, RHINO/RCTIGER, the moving-collision
//                models, TOWTRUCK/TRACTOR, FIRELA, then hydraulics), Planes.cpp:408 (the Hydra's nozzles)
//   jetpack      TaskJumpFall.cpp CTaskSimpleJetPack::ProcessControlInput: dropped standing, slower than a walk
//   swimming     TaskPlayer.cpp CTaskSimpleSwim::ProcessControlInput: a dive from SWIM_IDLE / SWIM_BREAST
//   parachute    data/script/script.img parachute.scm / player_parachute.scm (read only): FALL_SKYDIVE*,
//                PARA_OPEN, PARA_FLOAT / PARA_DECEL / PARA_STEERL / PARA_STEERR, PARA_LAND / PARA_LAND_WATER
#pragma once

namespace native_state
{

const int kVersion = 1;
const int kFields = 6;  // version, seq, legacy, caps, category, model (the JNI array)

// osw_linux.cpp's legacy word: never reused
const unsigned kLegacyMask = (1u << 18) - 1;
const unsigned kLegacyInVehicle = 1u << 0;
const unsigned kLegacyConversation = 1u << 3;
const unsigned kLegacyScriptMenu = 1u << 4;
const unsigned kLegacyCutscene = 1u << 5;
const unsigned kLegacyNotPlaying = 1u << 6;
const unsigned kLegacySniperScope = 1u << 17;

enum Cap
{
    CAP_JETPACK = 1u << 0,
    CAP_JETPACK_CAN_DROP = 1u << 1,
    CAP_PARACHUTE_EQUIPPED = 1u << 2,
    CAP_FREEFALL = 1u << 3,
    CAP_PARACHUTE_OPEN_ALLOWED = 1u << 4,
    CAP_PARACHUTE_CANOPY = 1u << 5,
    CAP_PARACHUTE_LANDING = 1u << 6,
    CAP_SNIPER_ZOOM = 1u << 7,
    CAP_CAMERA_ZOOM = 1u << 8,
    CAP_SWIMMING = 1u << 9,
    CAP_CAN_DIVE = 1u << 10,
    CAP_MELEE = 1u << 11,
    CAP_LOCK_ON = 1u << 12,
    CAP_GANG_COMMAND = 1u << 13,
    CAP_DRIVER = 1u << 14,
    CAP_PASSENGER = 1u << 15,
    CAP_VEHICLE_ARMED = 1u << 16,      // the primary fire button (Circle) does something
    CAP_VEHICLE_SECONDARY = 1u << 17,  // fire type 2 (L1) does something
    CAP_NOS = 1u << 18,
    CAP_HYDRAULICS = 1u << 19,
    CAP_SPECIAL_VERTICAL = 1u << 20,    // GetCarGunUpDown drives something
    CAP_TURRET_HORIZONTAL = 1u << 21,   // GetCarGunLeftRight drives something
    CAP_LOOK_SIDEWAYS = 1u << 22,       // look left / right (and drive-by, by the engine's own rules)
    CAP_CONTROLS_DISABLED = 1u << 23,
    CAP_ON_FOOT = 1u << 24,
    CAP_POOL = 1u << 25,
    CAP_INTERACT = 1u << 26,
    CAP_CRANE = 1u << 27,
    CAP_GANG_RECRUIT = 1u << 28,
    CAP_GANG_DISBAND = 1u << 29
};

enum Category
{
    CAT_NONE = 0,
    CAT_CAR = 1,
    CAT_MOTORBIKE = 2,
    CAT_BICYCLE = 3,
    CAT_HELI = 4,
    CAT_PLANE = 5,
    CAT_BOAT = 6,
    CAT_TRAIN = 7,
    CAT_QUAD = 8,
    CAT_OTHER = 9
};

// VehicleModelInfo.h's VehicleType, by value
enum EngineVehicleType
{
    ENGINE_CAR = 0,
    ENGINE_MONSTERTRUCK = 1,
    ENGINE_QUADBIKE = 2,
    ENGINE_HELI = 3,
    ENGINE_PLANE = 4,
    ENGINE_BOAT = 5,
    ENGINE_TRAIN = 6,
    ENGINE_FAKE_PLANE = 8,
    ENGINE_BIKE = 9,
    ENGINE_BMX = 10,
    ENGINE_TRAILER = 11
};

// ModelIds.h
enum Model
{
    MODEL_DUMPER = 406,
    MODEL_FIRETRUK = 407,
    MODEL_HUNTER = 425,
    MODEL_RHINO = 432,
    MODEL_PACKER = 443,
    MODEL_SEASPAR = 447,
    MODEL_RCBARON = 464,
    MODEL_RUSTLER = 476,
    MODEL_DOZER = 486,
    MODEL_HYDRA = 520,
    MODEL_CEMENT = 524,
    MODEL_TOWTRUCK = 525,
    MODEL_FORKLIFT = 530,
    MODEL_TRACTOR = 531,
    MODEL_FIRELA = 544,
    MODEL_RCTIGER = 564,
    MODEL_ANDROM = 592,
    MODEL_SWATVAN = 601
};

inline int CategoryOf(int engineType)
{
    switch (engineType)
    {
    case ENGINE_CAR:
    case ENGINE_MONSTERTRUCK:
        return CAT_CAR;
    case ENGINE_QUADBIKE:
        return CAT_QUAD;
    case ENGINE_HELI:
        return CAT_HELI;
    case ENGINE_PLANE:
    case ENGINE_FAKE_PLANE:
        return CAT_PLANE;
    case ENGINE_BOAT:
        return CAT_BOAT;
    case ENGINE_TRAIN:
        return CAT_TRAIN;
    case ENGINE_BIKE:
        return CAT_MOTORBIKE;
    case ENGINE_BMX:
        return CAT_BICYCLE;
    }
    return CAT_OTHER;
}

struct VehicleFacts
{
    VehicleFacts() : model(-1), engineType(-1), driver(false), passenger(false), hydraulics(false), nos(false) {}
    int model;
    int engineType;
    bool driver;
    bool passenger;
    bool hydraulics;  // hFlagsLocal & HF_HYDRAULICS_INSTALLED
    bool nos;         // HF_NOS_INSTALLED with a boost left (m_nNitroBoosts > 0)
};

// the automobile models ProcessControl gives their own special control ahead of hydraulics
inline bool HasOwnSpecialControl(int model)
{
    switch (model)
    {
    case MODEL_FIRETRUK:
    case MODEL_SWATVAN:
    case MODEL_RHINO:
    case MODEL_RCTIGER:
    case MODEL_PACKER:
    case MODEL_DOZER:
    case MODEL_DUMPER:
    case MODEL_CEMENT:
    case MODEL_ANDROM:
    case MODEL_FORKLIFT:
    case MODEL_TOWTRUCK:
    case MODEL_TRACTOR:
    case MODEL_FIRELA:
        return true;
    }
    return false;
}

inline unsigned VehicleCaps(const VehicleFacts &v)
{
    unsigned caps = 0;
    if (v.model < 0)
        return 0;
    if (v.driver)
        caps |= CAP_DRIVER;
    if (v.passenger)
        caps |= CAP_PASSENGER;
    int category = CategoryOf(v.engineType);
    // the look buttons: cars, bikes, quads, boats (the air set has its own yaw keys; a train has no look)
    if (category == CAT_CAR || category == CAT_MOTORBIKE || category == CAT_BICYCLE || category == CAT_QUAD ||
        category == CAT_BOAT)
        caps |= CAP_LOOK_SIDEWAYS;
    if (!v.driver)
        return caps;  // the rest is the driver's
    switch (v.model)
    {
    case MODEL_HUNTER:  // Circle (1, just down): missiles; L1 (2): guns
    case MODEL_HYDRA:   // Circle: flares; L1: missiles (heat seeking when locked)
        caps |= CAP_VEHICLE_ARMED | CAP_VEHICLE_SECONDARY;
        break;
    case MODEL_RUSTLER:  // L1 only: guns
    case MODEL_SEASPAR:
    case MODEL_RCBARON:
        caps |= CAP_VEHICLE_SECONDARY;
        break;
    case MODEL_RHINO:  // TankControl: CarGunJustDown, the turret both ways
    case MODEL_RCTIGER:
    case MODEL_FIRETRUK:  // FireTruckControl: the water cannon both ways
    case MODEL_SWATVAN:
        caps |= CAP_VEHICLE_ARMED | CAP_TURRET_HORIZONTAL | CAP_SPECIAL_VERTICAL;
        break;
    }
    if (v.model == MODEL_HYDRA)
        caps |= CAP_SPECIAL_VERTICAL;  // Planes.cpp:408: the nozzles
    if (category == CAT_CAR || category == CAT_QUAD)
    {
        switch (v.model)
        {
        case MODEL_PACKER:
        case MODEL_DOZER:
        case MODEL_DUMPER:
        case MODEL_CEMENT:
        case MODEL_ANDROM:
        case MODEL_FORKLIFT:
        case MODEL_TOWTRUCK:
        case MODEL_TRACTOR:
        case MODEL_FIRELA:
            caps |= CAP_SPECIAL_VERTICAL;
            break;
        }
        if (v.hydraulics && !HasOwnSpecialControl(v.model))
            caps |= CAP_HYDRAULICS | CAP_SPECIAL_VERTICAL | CAP_TURRET_HORIZONTAL;  // HydraulicControl: both axes
        if (v.nos)
            caps |= CAP_NOS;
    }
    return caps;
}

enum ParachutePhase
{
    PARA_NONE = 0,
    PARA_FREEFALL = 1,
    PARA_OPENING = 2,
    PARA_CANOPY = 3,
    PARA_LANDING = 4
};

// which of the parachute scripts' animations the player is playing
// Touch glide assist. Maintain a minimum forward component only while
// pushing up. Never integrate per frame or change the brake, lateral or Z axes.
inline float GlideCorrection(unsigned caps, int y, float forward)
{
    if (!(caps & CAP_PARACHUTE_CANOPY) || (caps & (CAP_CONTROLS_DISABLED | CAP_PARACHUTE_LANDING))
        || y >= -20 || y < -128 || !(forward >= 0.f && forward < .42f))
        return 0.f;
    float target = .42f * float(-y - 20) / 108.f;
    return target > forward ? target - forward : 0.f;
}

struct ParachuteAnims
{
    ParachuteAnims() : skydive(false), open(false), canopy(false), land(false) {}
    bool skydive;  // FALL_SKYDIVE, _L, _R, _ACCEL
    bool open;     // PARA_OPEN
    bool canopy;   // PARA_FLOAT, PARA_DECEL, PARA_STEERL, PARA_STEERR
    bool land;     // PARA_LAND, PARA_LAND_WATER
};

inline int ParachutePhaseOf(const ParachuteAnims &a)
{
    if (a.land)
        return PARA_LANDING;
    if (a.canopy)
        return PARA_CANOPY;
    if (a.open)
        return PARA_OPENING;
    if (a.skydive)
        return PARA_FREEFALL;
    return PARA_NONE;
}

inline bool ScriptNamed(const char *name, const char *want)
{
    if (!name) return false;
    for (unsigned i = 0; i < 8; ++i) {
        char c = name[i];
        if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
        if (c != want[i]) return false;
        if (!c) return true;
    }
    return !want[8];
}

inline bool CraneScript(const char *name)
{
    return ScriptNamed(name, "CRANE1") || ScriptNamed(name, "CRANE2") || ScriptNamed(name, "CRANE3");
}
inline bool GymScript(const char *name)
{
    return ScriptNamed(name, "GYMTREA") || ScriptNamed(name, "GYMBIKE") ||
           ScriptNamed(name, "GYMBENC") || ScriptNamed(name, "GYMDUMB");
}

inline bool WordChar(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

// HUD messages may have already had the ~k~ token expanded to the mapped PC key.
inline bool EnterHelp(const char *text, unsigned size)
{
    if (!text) return false;
    const char *keys[] = {"VEHICLE_ENTER_EXIT", "ENTER", "RETURN", "F"};
    for (unsigned i=0; i<size && text[i]; ++i) {
        if (i && WordChar(text[i-1])) continue;
        for (unsigned k=0; k<4; ++k) {
            unsigned n=0;
            for (; keys[k][n] && i+n<size; ++n) {
                char c=text[i+n];
                if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
                if (c != keys[k][n]) break;
            }
            if (!keys[k][n] && (i+n == size || !WordChar(text[i+n]))) return true;
        }
    }
    return false;
}

struct PedFacts
{
    PedFacts()
        : playing(false), onFoot(false), jetpack(false), standing(false), slowerThanWalk(false), haveParachute(false),
          parachutePhase(PARA_NONE), swimming(false), swimState(-1), meleeWeapon(false), lockOn(false),
          groupDisabled(false), recruitable(false), member(false), interact(false), crane(false),
          groupMembers(0), sniperCam(false), cameraWeapon(false), cameraCam(false), controlsDisabled(false)
    {
    }
    bool playing;         // PLAYERSTATE_PLAYING, in play
    bool onFoot;          // no vehicle
    bool jetpack;         // GetTaskJetPack()
    bool standing;        // GetIsStanding()
    bool slowerThanWalk;  // GetMoveState() < PEDMOVE_WALK
    bool haveParachute;   // DoWeHaveWeaponAvailable(WEAPONTYPE_PARACHUTE)
    int parachutePhase;
    bool swimming;  // GetTaskSwim()
    int swimState;  // eSwimStates
    bool meleeWeapon;  // the weapon in hand is FIRETYPE_MELEE
    bool lockOn;       // GetWeaponLockOnTarget()
    bool groupDisabled, recruitable, member, interact, crane;
    int groupMembers;  // the player's group, the leader excluded
    bool sniperCam;    // MODE_SNIPER / MODE_SNIPER_RUNABOUT
    bool cameraWeapon;  // WEAPONTYPE_CAMERA in hand
    bool cameraCam;     // MODE_CAMERA
    bool controlsDisabled;
};

const int kSwimIdle = 0, kSwimBreast = 1, kSwimCrawl = 2;

inline unsigned PedCaps(const PedFacts &p)
{
    unsigned caps = 0;
    if (p.controlsDisabled)
        caps |= CAP_CONTROLS_DISABLED;
    if (!p.playing)
        return caps;
    if (p.onFoot)
        caps |= CAP_ON_FOOT;
    if (p.onFoot && p.jetpack)
    {
        caps |= CAP_JETPACK;
        if (p.standing && p.slowerThanWalk)
            caps |= CAP_JETPACK_CAN_DROP;
    }
    if (p.haveParachute)
        caps |= CAP_PARACHUTE_EQUIPPED;
    if (p.onFoot)
    {
        switch (p.parachutePhase)
        {
        case PARA_FREEFALL:
            caps |= CAP_FREEFALL;
            if (p.haveParachute)
                caps |= CAP_PARACHUTE_OPEN_ALLOWED;
            break;
        case PARA_OPENING:
            caps |= CAP_FREEFALL;
            break;
        case PARA_CANOPY:
            caps |= CAP_PARACHUTE_CANOPY;
            break;
        case PARA_LANDING:
            caps |= CAP_PARACHUTE_LANDING;
            break;
        }
    }
    if (p.onFoot && p.swimming)
    {
        caps |= CAP_SWIMMING;
        if (p.swimState == kSwimIdle || p.swimState == kSwimBreast)
            caps |= CAP_CAN_DIVE;
    }
    if (p.onFoot && !p.swimming && !p.jetpack && p.meleeWeapon)
        caps |= CAP_MELEE;
    if (p.onFoot && p.lockOn)
        caps |= CAP_LOCK_ON;
    if (p.onFoot && p.crane)
        return (caps & CAP_CONTROLS_DISABLED) | CAP_ON_FOOT | CAP_CRANE | CAP_SPECIAL_VERTICAL | CAP_INTERACT;
    if (p.onFoot && !p.jetpack && !p.swimming && p.parachutePhase == PARA_NONE && !p.sniperCam && !p.cameraCam)
    {
        if (p.interact && !(p.lockOn && p.meleeWeapon))
            caps |= CAP_INTERACT;
        // Both D-pad directions can recruit on a locked target in PlayerPed.cpp.
        if (!p.groupDisabled) {
            if (p.lockOn && p.member && p.groupMembers > 0)
                caps |= CAP_GANG_DISBAND;
            else if (p.lockOn && !p.member && p.recruitable)
                caps |= CAP_GANG_RECRUIT;
            else if (p.groupMembers > 0)
                caps |= CAP_GANG_COMMAND;
        }
    }
    if (p.onFoot && p.sniperCam)
        caps |= CAP_SNIPER_ZOOM;
    if (p.onFoot && p.cameraWeapon && p.cameraCam)
        caps |= CAP_CAMERA_ZOOM;
    return caps;
}

struct Snapshot
{
    Snapshot() : legacy(0), caps(0), category(CAT_NONE), model(-1) {}
    unsigned legacy;
    unsigned caps;
    int category;
    int model;
    bool Same(const Snapshot &o) const
    {
        return legacy == o.legacy && caps == o.caps && category == o.category && model == o.model;
    }
};

// What changed between two published snapshots: the messages to post (osw_linux.cpp)
struct Change
{
    bool legacy;  // 0x8001 as up to v55, the legacy word
    bool extra;   // 0x8006: capabilities, category or model alone
};

inline Change Diff(const Snapshot &before, const Snapshot &now)
{
    Change c;
    c.legacy = before.legacy != now.legacy;
    c.extra = !c.legacy && (before.caps != now.caps || before.category != now.category || before.model != now.model);
    return c;
}

// one writer (the game thread), any reader (JNI on the UI thread): a sequence lock, odd while writing
class Publisher
{
public:
    Publisher() : sequence_(0), published_(0)
    {
        for (int i = 0; i < kFields; i++)
            fields_[i] = 0;
    }

    // publishes when it differs from the last one; returns the change (nothing when equal)
    Change Publish(const Snapshot &s)
    {
        Change none;
        none.legacy = none.extra = false;
        if (published_ && last_.Same(s))
            return none;
        Change c = published_ ? Diff(last_, s) : Change();
        if (!published_)
        {
            c.legacy = true;
            c.extra = false;
        }
        unsigned seq = __atomic_load_n(&sequence_, __ATOMIC_RELAXED);
        __atomic_store_n(&sequence_, seq + 1, __ATOMIC_RELEASE);
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
        __atomic_store_n(&fields_[0], (int)kVersion, __ATOMIC_RELAXED);
        __atomic_store_n(&fields_[1], (int)((seq + 2) >> 1), __ATOMIC_RELAXED);
        __atomic_store_n(&fields_[2], (int)s.legacy, __ATOMIC_RELAXED);
        __atomic_store_n(&fields_[3], (int)s.caps, __ATOMIC_RELAXED);
        __atomic_store_n(&fields_[4], s.category, __ATOMIC_RELAXED);
        __atomic_store_n(&fields_[5], s.model, __ATOMIC_RELAXED);
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
        __atomic_store_n(&sequence_, seq + 2, __ATOMIC_RELEASE);
        last_ = s;
        published_ = true;
        return c;
    }

    // the last published snapshot's fields (kFields ints); false before the first or when it kept changing
    bool Read(int *out) const
    {
        for (int attempt = 0; attempt < 64; attempt++)
        {
            unsigned before = __atomic_load_n(&sequence_, __ATOMIC_ACQUIRE);
            if (before == 0 || (before & 1))
                continue;
            __atomic_thread_fence(__ATOMIC_SEQ_CST);
            for (int i = 0; i < kFields; i++)
                out[i] = __atomic_load_n(&fields_[i], __ATOMIC_RELAXED);
            __atomic_thread_fence(__ATOMIC_SEQ_CST);
            if (__atomic_load_n(&sequence_, __ATOMIC_ACQUIRE) == before)
                return true;
        }
        return false;
    }

    // a new game / the game left: the next snapshot is published whatever it holds
    void Reset() { published_ = false; }

private:
    unsigned sequence_;
    int fields_[kFields];
    Snapshot last_;
    bool published_;
};

// The vehicle-in-reach test (legacy bit 2048) walked the whole vehicle pool every frame up to v55. It is now redone
// when the player's state changes or kNearScanMs have gone by, else the last answer stands.
const unsigned kNearScanMs = 100;

inline bool NearScanDue(unsigned nowMs, unsigned lastMs, bool everScanned, bool stateChanged)
{
    return !everScanned || stateChanged || (unsigned)(nowMs - lastMs) >= kNearScanMs;
}

}  // namespace native_state
