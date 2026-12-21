// v1.1.0 (56) P06 (REG-205..211): the unified native input state (native_state.h), the contextual actions
// (native_actions.h), the scripts' pad buttons per source (pad_owner.h), and their wiring into the engine (Pad.cpp,
// Automobile.cpp, guarded), the frame loop (osw_linux.cpp), JNI (main.c) and the overlay (GameActivity,
// TouchControlsView).
#include "harness.h"

#include "native_actions.h"
#include "native_state.h"
#include "pad_owner.h"
#include "play_policy.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

namespace
{

using namespace native_state;
using namespace native_actions;

std::string ReadFile(const std::string &path)
{
    std::string text;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return text;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        for (size_t i = 0; i < n; i++)
            if (buf[i] != '\r')
                text += buf[i];
    fclose(f);
    return text;
}

std::string EnvFile(const char *env, const char *name)
{
    const char *root = getenv(env);
    return ReadFile(std::string(root ? root : ".") + "/" + name);
}

// the repository this test was compiled from (run_all.py passes the absolute path): main.c and the Java sources
std::string RepoFile(const char *rel)
{
    std::string self = __FILE__;
    for (size_t i = 0; i < self.size(); i++)
        if (self[i] == '\\')
            self[i] = '/';
    size_t at = self.rfind("/tests/cpp/");
    if (at == std::string::npos)
        return "";
    return ReadFile(self.substr(0, at) + "/" + rel);
}

std::string Between(const std::string &text, const std::string &from, const std::string &to)
{
    size_t a = text.find(from);
    if (a == std::string::npos)
        return "";
    size_t b = text.find(to, a + from.size());
    return b == std::string::npos ? "" : text.substr(a, b - a);
}

bool Has(const std::string &text, const char *what)
{
    return text.find(what) != std::string::npos;
}

// the text between "#if defined(PLATFORM_LINUX)" and its "#else" or "#endif" that holds 'what'
bool Guarded(const std::string &text, const char *what)
{
    size_t at = text.find(what);
    if (at == std::string::npos)
        return false;
    size_t open = text.rfind("#if defined(PLATFORM_LINUX)", at);
    if (open == std::string::npos)
        return false;
    size_t close = text.find("#endif", open);
    size_t other = text.find("#else", open);
    size_t end = other != std::string::npos && other < close ? other : close;
    return end != std::string::npos && at < end;
}

Snapshot Playing(unsigned caps, int category = CAT_NONE, int model = -1, unsigned legacy = 0)
{
    Snapshot s;
    s.legacy = legacy;
    s.caps = caps;
    s.category = category;
    s.model = model;
    return s;
}

unsigned A(int action)
{
    return 1u << action;
}

void TestVehicleCaps()
{
    CASE("vehicle capabilities follow the engine's model rules", "REG-205");
    VehicleFacts v;
    CHECK_EQ(VehicleCaps(v), 0u);  // no vehicle

    v.model = MODEL_HUNTER;
    v.engineType = ENGINE_HELI;
    v.driver = true;
    unsigned c = VehicleCaps(v);
    CHECK(c & CAP_DRIVER);
    CHECK(c & CAP_VEHICLE_ARMED);
    CHECK(c & CAP_VEHICLE_SECONDARY);
    CHECK(!(c & CAP_LOOK_SIDEWAYS));  // the air set yaws instead
    CHECK(!(c & CAP_NOS));

    v.model = MODEL_HYDRA;
    v.engineType = ENGINE_PLANE;
    c = VehicleCaps(v);
    CHECK((c & (CAP_VEHICLE_ARMED | CAP_VEHICLE_SECONDARY | CAP_SPECIAL_VERTICAL)) ==
          (CAP_VEHICLE_ARMED | CAP_VEHICLE_SECONDARY | CAP_SPECIAL_VERTICAL));

    v.model = MODEL_RUSTLER;
    c = VehicleCaps(v);
    CHECK(c & CAP_VEHICLE_SECONDARY);
    CHECK(!(c & CAP_VEHICLE_ARMED));  // Circle does nothing in a Rustler

    v.model = 487;  // MAVERICK: bFireGun set, SelectPlaneWeapon never selects a gun
    v.engineType = ENGINE_HELI;
    c = VehicleCaps(v);
    CHECK(!(c & (CAP_VEHICLE_ARMED | CAP_VEHICLE_SECONDARY)));

    v.model = MODEL_RHINO;
    v.engineType = ENGINE_CAR;
    c = VehicleCaps(v);
    CHECK((c & (CAP_VEHICLE_ARMED | CAP_TURRET_HORIZONTAL | CAP_SPECIAL_VERTICAL)) ==
          (CAP_VEHICLE_ARMED | CAP_TURRET_HORIZONTAL | CAP_SPECIAL_VERTICAL));
    v.hydraulics = true;  // its own control comes first: no hydraulics
    CHECK(!(VehicleCaps(v) & CAP_HYDRAULICS));

    v.model = MODEL_FORKLIFT;
    v.hydraulics = false;
    c = VehicleCaps(v);
    CHECK(c & CAP_SPECIAL_VERTICAL);
    CHECK(!(c & CAP_TURRET_HORIZONTAL));
    CHECK(!(c & CAP_VEHICLE_ARMED));

    v.model = 400;  // LANDSTAL with hydraulics and nitro
    v.hydraulics = true;
    v.nos = true;
    c = VehicleCaps(v);
    CHECK((c & (CAP_HYDRAULICS | CAP_SPECIAL_VERTICAL | CAP_TURRET_HORIZONTAL | CAP_NOS)) ==
          (CAP_HYDRAULICS | CAP_SPECIAL_VERTICAL | CAP_TURRET_HORIZONTAL | CAP_NOS));
    CHECK(c & CAP_LOOK_SIDEWAYS);

    v.driver = false;
    v.passenger = true;
    c = VehicleCaps(v);
    CHECK(c & CAP_PASSENGER);
    CHECK(!(c & (CAP_DRIVER | CAP_NOS | CAP_HYDRAULICS | CAP_SPECIAL_VERTICAL)));  // the driver's alone

    v.driver = true;
    v.passenger = false;
    v.engineType = ENGINE_BIKE;
    v.model = 522;  // NRG500: nitro flags on a bike do nothing (NitrousControl is CAutomobile's)
    CHECK(!(VehicleCaps(v) & CAP_NOS));

    CHECK_EQ(CategoryOf(ENGINE_MONSTERTRUCK), (int)CAT_CAR);
    CHECK_EQ(CategoryOf(ENGINE_BMX), (int)CAT_BICYCLE);
    CHECK_EQ(CategoryOf(ENGINE_BIKE), (int)CAT_MOTORBIKE);
    CHECK_EQ(CategoryOf(ENGINE_FAKE_PLANE), (int)CAT_PLANE);
    CHECK_EQ(CategoryOf(ENGINE_QUADBIKE), (int)CAT_QUAD);
    CHECK_EQ(CategoryOf(ENGINE_TRAILER), (int)CAT_OTHER);
}

void TestPedCaps()
{
    CASE("on-foot capabilities: jetpack, parachute, swim, melee, zoom, gang", "REG-206");
    PedFacts p;
    CHECK_EQ(PedCaps(p), 0u);  // not playing
    p.controlsDisabled = true;
    CHECK_EQ(PedCaps(p), (unsigned)CAP_CONTROLS_DISABLED);
    p.controlsDisabled = false;

    p.playing = true;
    p.onFoot = true;
    p.jetpack = true;
    p.standing = true;
    p.slowerThanWalk = false;
    unsigned c = PedCaps(p);
    CHECK(c & CAP_JETPACK);
    CHECK(!(c & CAP_JETPACK_CAN_DROP));  // TaskJumpFall: only slower than a walk
    p.slowerThanWalk = true;
    CHECK(PedCaps(p) & CAP_JETPACK_CAN_DROP);
    p.standing = false;
    CHECK(!(PedCaps(p) & CAP_JETPACK_CAN_DROP));  // in the air: no drop
    p.jetpack = false;

    p.parachutePhase = PARA_FREEFALL;
    c = PedCaps(p);
    CHECK(c & CAP_FREEFALL);
    CHECK(!(c & CAP_PARACHUTE_OPEN_ALLOWED));  // no parachute: nothing to open
    p.haveParachute = true;
    c = PedCaps(p);
    CHECK(c & CAP_PARACHUTE_OPEN_ALLOWED);
    CHECK(c & CAP_PARACHUTE_EQUIPPED);
    p.parachutePhase = PARA_OPENING;
    c = PedCaps(p);
    CHECK(!(c & CAP_PARACHUTE_OPEN_ALLOWED));  // opening already: no second press
    CHECK(c & CAP_FREEFALL);
    p.parachutePhase = PARA_CANOPY;
    c = PedCaps(p);
    CHECK(c & CAP_PARACHUTE_CANOPY);
    CHECK(!(c & CAP_FREEFALL));
    p.parachutePhase = PARA_LANDING;
    CHECK(PedCaps(p) & CAP_PARACHUTE_LANDING);
    p.parachutePhase = PARA_NONE;

    ParachuteAnims anims;
    CHECK_EQ(ParachutePhaseOf(anims), (int)PARA_NONE);
    anims.skydive = true;
    CHECK_EQ(ParachutePhaseOf(anims), (int)PARA_FREEFALL);
    anims.open = true;  // blending from the skydive into the opening: the later phase wins
    CHECK_EQ(ParachutePhaseOf(anims), (int)PARA_OPENING);
    anims.canopy = true;
    CHECK_EQ(ParachutePhaseOf(anims), (int)PARA_CANOPY);
    anims.land = true;
    CHECK_EQ(ParachutePhaseOf(anims), (int)PARA_LANDING);

    p.swimming = true;
    p.swimState = kSwimBreast;
    c = PedCaps(p);
    CHECK(c & CAP_SWIMMING);
    CHECK(c & CAP_CAN_DIVE);
    p.swimState = kSwimCrawl;  // TaskPlayer.cpp: a dive only below SWIM_CRAWL
    CHECK(!(PedCaps(p) & CAP_CAN_DIVE));
    p.swimState = 4;  // SWIM_UNDERWATER
    CHECK(!(PedCaps(p) & CAP_CAN_DIVE));
    p.meleeWeapon = true;
    CHECK(!(PedCaps(p) & CAP_MELEE));  // no kick while swimming
    p.swimming = false;
    CHECK(PedCaps(p) & CAP_MELEE);

    p.sniperCam = true;
    CHECK(PedCaps(p) & CAP_SNIPER_ZOOM);
    p.cameraWeapon = true;
    CHECK(!(PedCaps(p) & CAP_CAMERA_ZOOM));  // the camera in hand, not yet through its lens
    p.cameraCam = true;
    CHECK(PedCaps(p) & CAP_CAMERA_ZOOM);
    CHECK(!(PedCaps(p) & CAP_GANG_COMMAND));
    p=PedFacts();
    p.playing=p.onFoot=true;
    const unsigned gang = CAP_GANG_COMMAND | CAP_GANG_RECRUIT | CAP_GANG_DISBAND;
    CHECK_EQ(PedCaps(p) & gang,0u);
    p.lockOn=p.recruitable=true;
    CHECK_EQ(PedCaps(p) & gang,(unsigned)CAP_GANG_RECRUIT);
    p.groupMembers=1;
    CHECK_EQ(PedCaps(p) & gang,(unsigned)CAP_GANG_RECRUIT);
    p.member=true;
    CHECK_EQ(PedCaps(p) & gang,(unsigned)CAP_GANG_DISBAND);
    p.groupDisabled=true;
    CHECK_EQ(PedCaps(p) & gang,0u);
    p.groupDisabled=p.lockOn=false;
    CHECK_EQ(PedCaps(p) & gang,(unsigned)CAP_GANG_COMMAND);
    p.interact=true;
    CHECK(PedCaps(p) & CAP_INTERACT);
    CHECK(EnterHelp("Use ~k~~VEHICLE_ENTER_EXIT~",28));
    CHECK(EnterHelp("Tekan F",7) && EnterHelp("ENTER",5) && !EnterHelp("CENTER OFF",10));
    CHECK(GymScript("gymtrea") && GymScript("GYMBIKE") && GymScript("GYMBENC") && GymScript("GYMDUMB"));
    CHECK(CraneScript("crane1") && CraneScript("CRANE2") && CraneScript("CRANE3") && !CraneScript("CRANE10"));
    p.crane=true;
    CHECK_EQ(PedCaps(p) & gang,0u);
    CHECK(PedCaps(p) & CAP_CRANE);
    CHECK(PedCaps(p) & CAP_SPECIAL_VERTICAL);
    p.crane=false;
    p.groupMembers = 2;
    CHECK(PedCaps(p) & CAP_GANG_COMMAND);
    CHECK(PedCaps(p) & CAP_ON_FOOT);

    p.onFoot = false;  // in a vehicle: none of the foot set
    c = PedCaps(p);
    CHECK(!(c & (CAP_ON_FOOT | CAP_GANG_COMMAND | CAP_SNIPER_ZOOM | CAP_MELEE | CAP_FREEFALL)));
}

void TestPublisher()
{
    CASE("one frame's four values are published and read together (v56 correction 4)", "REG-207");
    Publisher pub;
    int f[kFields];
    CHECK(!pub.Read(f));  // before the first frame

    Snapshot a = Playing(CAP_ON_FOOT, CAT_NONE, -1, 0);
    Change c = pub.Publish(a);
    CHECK(c.legacy);  // the first frame always posts 0x8001, as v55's padState = -1 did
    CHECK(!c.extra);
    CHECK(pub.Read(f));
    CHECK_EQ(f[0], kVersion);
    int seq1 = f[1];
    CHECK_EQ(f[2], 0);
    CHECK_EQ(f[3], (int)CAP_ON_FOOT);

    c = pub.Publish(a);  // the same frame again: nothing
    CHECK(!c.legacy && !c.extra);
    CHECK(pub.Read(f));
    CHECK_EQ(f[1], seq1);

    Snapshot b = Playing(CAP_DRIVER | CAP_NOS, CAT_CAR, 411, kLegacyInVehicle);
    c = pub.Publish(b);
    CHECK(c.legacy);  // the legacy word changed: 0x8001
    CHECK(!c.extra);
    CHECK(pub.Read(f));
    CHECK(f[1] != seq1);
    // the four values of the same frame
    CHECK_EQ(f[2], (int)kLegacyInVehicle);
    CHECK_EQ(f[3], (int)(CAP_DRIVER | CAP_NOS));
    CHECK_EQ(f[4], (int)CAT_CAR);
    CHECK_EQ(f[5], 411);
    int seq2 = f[1];

    Snapshot d = b;
    d.caps &= ~CAP_NOS;  // the last boost used: capabilities alone
    c = pub.Publish(d);
    CHECK(!c.legacy);
    CHECK(c.extra);  // 0x8006
    CHECK(pub.Read(f));
    CHECK(f[1] - seq2 == 1);
    CHECK_EQ(f[3], (int)CAP_DRIVER);
    CHECK_EQ(f[2], (int)kLegacyInVehicle);

    Snapshot e = d;
    e.model = 560;  // another car, same capabilities
    c = pub.Publish(e);
    CHECK(c.extra);

    pub.Reset();  // a new game: posted whatever it holds
    c = pub.Publish(e);
    CHECK(c.legacy);

    // the sequence lock's order (a reader on another thread sees it; this single thread cannot): odd before the
    // first field, even again only after the last, once
    std::string header = EnvFile("GTAIND_PLATFORM_SRC", "native_state.h");
    std::string publish = Between(header, "Change Publish(const Snapshot &s)", "bool Read(int *out) const");
    size_t odd = publish.find("__atomic_store_n(&sequence_, seq + 1, __ATOMIC_RELEASE);");
    size_t first = publish.find("&fields_[0]");
    size_t last = publish.find("&fields_[5]");
    size_t even = publish.find("__atomic_store_n(&sequence_, seq + 2, __ATOMIC_RELEASE);");
    CHECK(odd != std::string::npos && first != std::string::npos && last != std::string::npos &&
          even != std::string::npos);
    CHECK(odd < first && first < last && last < even);
    int stores = 0;
    for (size_t at = publish.find("&sequence_, seq"); at != std::string::npos; at = publish.find("&sequence_, seq", at + 1))
        stores++;
    CHECK_EQ(stores, 2);

    Change diff = Diff(b, d);
    CHECK(!diff.legacy && diff.extra);
    diff = Diff(a, b);
    CHECK(diff.legacy && !diff.extra);  // both changed: 0x8001 alone, Java reads both from the snapshot
}

void TestActions()
{
    CASE("actions resolve to the engine's buttons per pad Mode, gated by the frame's capabilities", "REG-208");
    Snapshot jet = Playing(CAP_ON_FOOT | CAP_JETPACK | CAP_JETPACK_CAN_DROP);
    Overlay o = Resolve(A(ACT_JETPACK_UP), 0, jet);
    CHECK_EQ(o.buttons, Bit(PB_CROSS));
    CHECK_EQ(o.axisMask, 0u);
    o = Resolve(A(ACT_JETPACK_UP), 3, jet);
    CHECK_EQ(o.buttons, 0u);
    CHECK_EQ(o.axisMask, 1u << AX_RIGHT_Y);
    CHECK_EQ(o.axis[AX_RIGHT_Y], -kStickFull);
    o = Resolve(A(ACT_JETPACK_DOWN), 1, jet);
    CHECK_EQ(o.buttons, Bit(PB_SQUARE));
    o = Resolve(A(ACT_JETPACK_DROP), 0, jet);
    CHECK_EQ(o.buttons, Bit(PB_TRIANGLE));
    o = Resolve(A(ACT_JETPACK_DROP), 2, jet);
    CHECK_EQ(o.buttons, Bit(PB_L1));  // GetExitVehicle in mode 2

    // no jetpack this frame: nothing, so a stale button presses no Cross
    o = Resolve(A(ACT_JETPACK_UP), 0, Playing(CAP_ON_FOOT));
    CHECK_EQ(o.buttons, 0u);
    CHECK_EQ(o.axisMask, 0u);

    Snapshot freefall = Playing(CAP_ON_FOOT | CAP_FREEFALL | CAP_PARACHUTE_OPEN_ALLOWED | CAP_PARACHUTE_EQUIPPED);
    o = Resolve(A(ACT_PARACHUTE_OPEN), 2, freefall);
    CHECK_EQ(o.buttons, Bit(PB_CIRCLE));  // the scripts' 00E1 0,17 whatever the mode
    o = Resolve(A(ACT_PARACHUTE_BRAKE), 0, freefall);
    CHECK_EQ(o.axisMask, 0u);  // no canopy yet

    Snapshot canopy = Playing(CAP_ON_FOOT | CAP_PARACHUTE_CANOPY);
    o = Resolve(A(ACT_PARACHUTE_BRAKE), 0, canopy);
    CHECK_EQ(o.axisMask, 1u << AX_LEFT_Y);  // Y only: the stick's X still steers
    CHECK(o.axis[AX_LEFT_Y] > 100);         // parachute.scm +0xEAF: LY > 100
    CHECK_EQ(o.buttons, 0u);

    Snapshot scope = Playing(CAP_ON_FOOT | CAP_SNIPER_ZOOM, CAT_NONE, -1, kLegacySniperScope);
    o = Resolve(A(ACT_SNIPER_ZOOM_IN), 0, scope);
    CHECK_EQ(o.buttons, Bit(PB_SQUARE));
    CHECK(!(o.buttons & Bit(PB_L2)));  // never L2 on foot (the weapon switch)
    CHECK(!(o.buttons & Bit(PB_R1)));  // the aim stays the sniper toggle's
    o = Resolve(A(ACT_SNIPER_ZOOM_OUT), 0, scope);
    CHECK_EQ(o.buttons, Bit(PB_CROSS));
    o = Resolve(A(ACT_SNIPER_ZOOM_IN), 2, scope);
    CHECK_EQ(o.buttons, Bit(PB_TRIANGLE));
    o = Resolve(A(ACT_SNIPER_ZOOM_OUT), 2, scope);
    CHECK_EQ(o.buttons, Bit(PB_SQUARE));
    o = Resolve(A(ACT_CAMERA_ZOOM_IN), 0, scope);
    CHECK_EQ(o.buttons, 0u);  // a sniper scope is no camera

    Snapshot tank = Playing(CAP_DRIVER | CAP_VEHICLE_ARMED | CAP_TURRET_HORIZONTAL | CAP_SPECIAL_VERTICAL |
                                CAP_LOOK_SIDEWAYS,
                            CAT_CAR, MODEL_RHINO, kLegacyInVehicle);
    o = Resolve(A(ACT_TURRET_LEFT), 0, tank);
    CHECK_EQ(o.axisMask, 1u << AX_RIGHT_X);
    CHECK_EQ(o.axis[AX_RIGHT_X], -kStickFull);
    o = Resolve(A(ACT_TURRET_RIGHT), 3, tank);
    CHECK_EQ(o.buttons, Bit(PB_DPAD_RIGHT));  // GetCarGunLeftRight's mode 3
    o = Resolve(A(ACT_SPECIAL_UP), 0, tank);
    CHECK_EQ(o.axis[AX_RIGHT_Y], -kStickFull);
    o = Resolve(A(ACT_SPECIAL_DOWN), 3, tank);
    CHECK_EQ(o.buttons, Bit(PB_DPAD_DOWN));
    o = Resolve(A(ACT_SPECIAL_UP) | A(ACT_SPECIAL_DOWN), 0, tank);
    CHECK_EQ(o.axis[AX_RIGHT_Y], 0);  // both: neither
    o = Resolve(A(ACT_TURRET_LEFT) | A(ACT_TURRET_RIGHT), 0, tank);
    CHECK_EQ(o.axis[AX_RIGHT_X], 0);
    o = Resolve(A(ACT_LOOK_LEFT) | A(ACT_LOOK_RIGHT), 0, tank);
    CHECK_EQ(o.buttons, Bit(PB_L2) | Bit(PB_R2));  // GetLookBehindForCar
    o = Resolve(A(ACT_ALT_FIRE), 0, tank);
    CHECK_EQ(o.buttons, 0u);  // a tank has no fire type 2

    Snapshot hunter = Playing(CAP_DRIVER | CAP_VEHICLE_ARMED | CAP_VEHICLE_SECONDARY, CAT_HELI, MODEL_HUNTER,
                              kLegacyInVehicle);
    o = Resolve(A(ACT_ALT_FIRE), 0, hunter);
    CHECK_EQ(o.buttons, Bit(PB_L1));
    o = Resolve(A(ACT_ALT_FIRE), 3, hunter);
    CHECK_EQ(o.buttons, 0u);  // mode 3: no second fire
    o = Resolve(A(ACT_LOOK_LEFT), 0, hunter);
    CHECK_EQ(o.buttons, 0u);  // the air set yaws

    Snapshot nos = Playing(CAP_DRIVER | CAP_NOS | CAP_LOOK_SIDEWAYS, CAT_CAR, 411, kLegacyInVehicle);
    o = Resolve(A(ACT_NITRO), 0, nos);
    CHECK(o.nitro);
    CHECK_EQ(o.buttons, 0u);  // no Circle: no gun, no drive-by
    o = Resolve(A(ACT_NITRO), 0, Playing(CAP_DRIVER, CAT_CAR, 411, kLegacyInVehicle));
    CHECK(!o.nitro);

    Snapshot swim = Playing(CAP_ON_FOOT | CAP_SWIMMING | CAP_CAN_DIVE);
    CHECK_EQ(Resolve(A(ACT_DIVE), 0, swim).buttons, Bit(PB_CIRCLE));
    CHECK_EQ(Resolve(A(ACT_DIVE), 2, swim).buttons, Bit(PB_CROSS));
    CHECK_EQ(Resolve(A(ACT_DIVE), 3, swim).buttons, Bit(PB_R1));

    Snapshot fight = Playing(CAP_ON_FOOT | CAP_MELEE | CAP_LOCK_ON | CAP_GANG_COMMAND);
    CHECK_EQ(Resolve(A(ACT_KICK), 0, fight).buttons, Bit(PB_TRIANGLE));
    CHECK_EQ(Resolve(A(ACT_KICK), 0, Playing(CAP_ON_FOOT | CAP_MELEE)).buttons, 0u);  // no target held
    CHECK_EQ(Resolve(A(ACT_GANG_FOLLOW), 0, fight).buttons, Bit(PB_DPAD_UP));
    CHECK_EQ(Resolve(A(ACT_GANG_STAY), 0, fight).buttons, Bit(PB_DPAD_DOWN));
    CHECK_EQ(Resolve(A(ACT_FOOT_BEHIND), 0, fight).buttons, Bit(PB_R3));

    Snapshot talk = Playing(CAP_ON_FOOT, CAT_NONE, -1, kLegacyConversation);
    CHECK_EQ(Resolve(A(ACT_CONV_YES), 0, talk).buttons, Bit(PB_DPAD_RIGHT));
    CHECK_EQ(Resolve(A(ACT_CONV_NO), 0, talk).buttons, Bit(PB_DPAD_LEFT));
    CHECK_EQ(Resolve(A(ACT_CONV_YES), 0, Playing(CAP_ON_FOOT)).buttons, 0u);

    Snapshot bike = Playing(CAP_DRIVER | CAP_LOOK_SIDEWAYS, CAT_MOTORBIKE, 522, kLegacyInVehicle);
    o = Resolve(A(ACT_WHEELIE_UP), 0, bike);
    CHECK_EQ(o.axisMask, 1u << AX_LEFT_Y);  // never LeftStickX: the steering stays
    CHECK(o.axis[AX_LEFT_Y] > 0);
    o = Resolve(A(ACT_LEAN_DOWN), 0, bike);
    CHECK(o.axis[AX_LEFT_Y] < 0);
    o = Resolve(A(ACT_WHEELIE_UP) | A(ACT_LEAN_DOWN), 0, bike);
    CHECK_EQ(o.axis[AX_LEFT_Y], 0);
    CHECK_EQ(Resolve(A(ACT_WHEELIE_UP), 0, Playing(CAP_DRIVER, CAT_CAR, 411)).axisMask, 0u);

    Snapshot hyd = Playing(CAP_DRIVER | CAP_HYDRAULICS, CAT_CAR, 411, kLegacyInVehicle);
    o=Resolve(A(ACT_HYDRAULICS_JUMP),0,hyd);
    CHECK(o.hydraulics && !o.buttons);
    ActionEdges edges;
    edges.Update(o); CHECK(edges.jump);
    edges.Update(o); CHECK(!edges.jump && edges.hydraulics);
    edges.Update(Overlay()); CHECK(!edges.jump && !edges.hydraulics);
    CHECK(!Resolve(A(ACT_HYDRAULICS_JUMP),0,bike).hydraulics);
    Snapshot hook=Playing(CAP_ON_FOOT | CAP_CRANE | CAP_INTERACT | CAP_SPECIAL_VERTICAL | CAP_CONTROLS_DISABLED);
    CHECK_EQ(Resolve(A(ACT_CRANE_MAGNET),0,hook).buttons,Bit(PB_CIRCLE));
    CHECK_EQ(Resolve(A(ACT_INTERACT),0,hook).buttons,Bit(PB_TRIANGLE));
    CHECK(Resolve(A(ACT_SPECIAL_UP),3,hook).axisMask);
    CHECK_EQ(Resolve(A(ACT_GANG_RECRUIT),0,Playing(CAP_ON_FOOT|CAP_GANG_RECRUIT)).buttons,Bit(PB_DPAD_UP));
    o=Resolve(A(ACT_GANG_DISBAND),0,Playing(CAP_ON_FOOT|CAP_GANG_DISBAND));
    CHECK(o.disband && !o.buttons && !o.recruit);
    CHECK_EQ(PortDpadStickTargetFor(true,true,true),PORT_DPAD_STICK_RIGHT);
    for(int dir=0; dir<4; ++dir) {
        int x=0,y=0;
        PortDpadToStick(!(dir&1),dir&1,!(dir&2),dir&2,&x,&y);
        CHECK_EQ(x,(dir&2)?32767:-32767);
        CHECK_EQ(y,(dir&1)?32767:-32767);
    }

    CASE("nothing acts in a cutscene, out of play or with the controls taken", "REG-208");
    Snapshot cut = jet;
    cut.legacy |= kLegacyCutscene;
    CHECK_EQ(Resolve(A(ACT_JETPACK_UP), 0, cut).buttons, 0u);
    Snapshot away = jet;
    away.legacy |= kLegacyNotPlaying;
    CHECK_EQ(Resolve(A(ACT_JETPACK_UP), 0, away).buttons, 0u);
    Snapshot off = jet;
    off.caps |= CAP_CONTROLS_DISABLED;
    CHECK_EQ(Resolve(A(ACT_JETPACK_UP), 0, off).buttons, 0u);
    Snapshot offTalk = talk;
    offTalk.caps |= CAP_CONTROLS_DISABLED;  // a conversation answer is read with the controls taken, too
    CHECK_EQ(Resolve(A(ACT_CONV_YES), 0, offTalk).buttons, Bit(PB_DPAD_RIGHT));
    CHECK_EQ(Resolve(1u << 30, 0, jet).buttons, 0u);  // an unknown action
    CHECK_EQ(Resolve(A(ACT_JETPACK_UP), 7, jet).buttons, Bit(PB_CROSS));  // a bad mode reads as 0

    Held held;
    held.Set(ACT_NITRO, true);
    held.Set(ACT_DIVE, true);
    held.Set(ACT_COUNT, true);  // out of range: ignored
    held.Set(-1, true);
    CHECK_EQ(held.Bits(), A(ACT_NITRO) | A(ACT_DIVE));
    held.Set(ACT_NITRO, false);
    CHECK_EQ(held.Bits(), A(ACT_DIVE));
    held.ReleaseAll();
    CHECK_EQ(held.Bits(), 0u);
}

void TestOwners()
{
    CASE("the scripts' pad buttons are held per source: one source letting go leaves the others", "REG-209");
    pad_owner::Owners o;
    o.Set(pad_owner::OWNER_KEYBOARD, PB_CROSS, true);   // SPACE
    o.Set(pad_owner::OWNER_SNIPER, PB_R1, true);        // the latched scope
    o.Set(pad_owner::OWNER_OVERLAY, PB_CROSS, true);    // the overlay's sprint too
    o.Set(pad_owner::OWNER_OVERLAY, PB_L1, true);
    CHECK_EQ(o.Held(), Bit(PB_CROSS) | Bit(PB_R1) | Bit(PB_L1));
    o.Release(pad_owner::OWNER_OVERLAY);  // the overlay's ACTION_DOWN (nativeScriptPad(-1))
    CHECK_EQ(o.Held(), Bit(PB_CROSS) | Bit(PB_R1));  // v55 let these go too
    o.Set(pad_owner::OWNER_KEYBOARD, PB_CROSS, false);
    CHECK_EQ(o.Held(), Bit(PB_R1));
    o.Set(pad_owner::OWNER_GAMEPAD, PB_TRIANGLE, true);
    o.Set(pad_owner::OWNER_GAMEPAD, 32, true);  // out of range
    o.Set(pad_owner::OWNER_COUNT, PB_SQUARE, true);
    CHECK_EQ(o.Held(), Bit(PB_R1) | Bit(PB_TRIANGLE));
    CHECK_EQ(o.HeldBy(pad_owner::OWNER_GAMEPAD), Bit(PB_TRIANGLE));
    o.ReleaseAll();  // a pause / lost focus
    CHECK_EQ(o.Held(), 0u);
}

void TestNearScan()
{
    CASE("the vehicle-in-reach pool walk is bounded (P06 performance)", "REG-210");
    CHECK(NearScanDue(0, 0, false, false));           // the first frame
    CHECK(!NearScanDue(50, 0, true, false));          // 50 ms later: the last answer
    CHECK(NearScanDue(100, 0, true, false));          // kNearScanMs
    CHECK(NearScanDue(5, 0, true, true));             // got out of a car: at once
    CHECK(NearScanDue(3u, 0xFFFFFF90u, true, false)); // the millisecond clock wrapping: 115 ms
    CHECK(!NearScanDue(3u, 0xFFFFFFF0u, true, false)); // and 19 ms across the wrap
    CHECK(!NearScanDue(0xFFFFFFF8u, 0xFFFFFFF0u, true, false));
}

void TestWiring()
{
    CASE("wiring: engine call sites guarded, one publish a frame, JNI and Java read the snapshot", "REG-211");
    std::string pad = EnvFile("GTAIND_GAME_SRC", "Game/Core/Pad.cpp");
    CHECK(!pad.empty());
    CHECK(Guarded(pad, "PortNativeActionsResolve(Mode, &actionButtons, &axisMask, axes);"));
    CHECK(Guarded(pad, "PortHoldScriptPadButtons(NewState, held | actionButtons);"));
    CHECK(Guarded(pad, "NewState.LeftStickY = (int16)axes[1];"));
    CHECK(!Has(pad, "gPortScriptPadHeld"));  // held per source now (native_input.cpp)
    std::string update = Between(pad, "void CPad::Update(Int16 PadNum)", "PCTempJoyState.Clear();");
    CHECK(Has(update, "if (axisMask & 2u)"));
    CHECK(Has(update, "if (axisMask & 8u)"));

    std::string automobile = EnvFile("GTAIND_GAME_SRC", "Game/Vehicles/Automobile.cpp");
    CHECK(Guarded(automobile, "PortNativeNitroRequested() && pPad == CPad::GetPad(0) && !pPad->DisablePlayerControls"));
    std::string nitro = Between(automobile, "PortNativeNitroRequested() && pPad == CPad::GetPad(0) && !pPad->DisablePlayerControls", "#endif");
    CHECK(Has(nitro, "!pPad->GetLookLeft()"));
    CHECK(Has(nitro, "#else"));  // PC's line kept

    std::string osw = EnvFile("GTAIND_PLATFORM_SRC", "osw_linux.cpp");
    CHECK_EQ((int)(osw.find("PortNativeStatePublish((unsigned)now, caps, category, model)") != std::string::npos), 1);
    std::string send = Between(osw, "PortNativeStatePublish((unsigned)now", "#endif");
    CHECK(Has(send, "SDL_AndroidSendMessage(0x8001, now)"));
    CHECK(Has(send, "SDL_AndroidSendMessage(0x8006, 0)"));
    // 0x8001 only for a legacy change (v55's padState rule), 0x8006 only for the rest
    CHECK(Has(send, "if (change == 1)\n                        SDL_AndroidSendMessage(0x8001, now);"));
    CHECK(Has(send, "else if (change == 2)\n                        SDL_AndroidSendMessage(0x8006, 0);"));
    CHECK(!Has(osw, "static int padState"));  // the publisher decides what changed
    CHECK(Has(osw, "native_state::NearScanDue(nowMs, nearAt, nearEver, onFoot != nearOnFoot)"));
    CHECK(Has(osw, "\"PARA_FLOAT\", \"PARA_DECEL\", \"PARA_STEERL\", \"PARA_STEERR\""));

    std::string input = EnvFile("GTAIND_PLATFORM_SRC", "native_input.cpp");
    std::string legacySet = Between(input, "extern \"C\" void PortScriptPadReleaseAll(void)", "}");
    CHECK(Has(legacySet, "gOwners.Release(pad_owner::OWNER_OVERLAY)"));  // -1: the overlay's alone

    std::string mainc = RepoFile("port/android/app/src/main/cpp/main.c");
    CHECK(Has(mainc, "Java_mu_alma_gtasa_port_GameActivity_nativeStateSnapshot"));
    CHECK(Has(mainc, "Java_mu_alma_gtasa_port_TouchControlsView_nativeScriptPadOwner"));
    CHECK(Has(mainc, "Java_mu_alma_gtasa_port_TouchControlsView_nativeAction"));
    std::string cmake = RepoFile("port/android/game/CMakeLists.txt");
    CHECK(Has(cmake, "${PORT_LINUX}/platform/native_input.cpp"));

    std::string game = RepoFile("port/android/app/src/main/java/mu/alma/gtasa/port/GameActivity.java");
    std::string handler = Between(game, "command == InputContract.MSG_NATIVE_STATE", "return true;\n        }");
    CHECK(Has(handler, "readNativeState()"));
    CHECK(Has(handler, "stateGate.accept(snap)"));
    CHECK(Has(handler, "controls.setNativeState(snap)"));
    CHECK(Has(game, "controls.scriptPad(InputContract.OWNER_KEYBOARD, padButton, down)"));
    std::string view = RepoFile("port/android/app/src/main/java/mu/alma/gtasa/port/TouchControlsView.java");
    std::string releaseAll = Between(view, "public void releaseAll() {", "releaseTouches();\n    }");
    CHECK(Has(releaseAll, "nativeScriptPadOwner(InputContract.OWNER_ALL, -1, false);"));
    CHECK(Has(releaseAll, "nativeAction(-1, false);"));
    CHECK(Has(view, "nativeScriptPadOwner(InputContract.OWNER_SNIPER, ModControls.R1, down);"));
}

}  // namespace

int main()
{
    TestVehicleCaps();
    TestPedCaps();
    TestPublisher();
    TestActions();
    TestOwners();
    TestNearScan();
    TestWiring();
    return gtaind_test::Finish("native_state");
}
