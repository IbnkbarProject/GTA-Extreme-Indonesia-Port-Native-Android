// v1.1.0 (56) P06/P07: the GTA Mobile contextual buttons as ACTIONS, not as pad buttons (docs/INPUT_CONTRACT_v56.md).
// Standard C++98 + __atomic builtins (tests/cpp/test_native_actions.cpp runs it as it is).
//
// The overlay sends "jetpack up is held", never "Cross is held". Each frame CPad::Update (src/Game/Core/Pad.cpp, under
// PLATFORM_LINUX) asks Resolve() what the held actions mean for the pad's Mode (Pad.cpp's accessors, Mode loaded from
// a save by savegame_overlay.cpp) and the frame's capabilities (native_state.h), and lays the result over NewState:
//   - buttons are OR-ed in (00E1 numbering, as PortScriptPadSet's): whatever else holds a button keeps holding it
//   - an axis is replaced only on the axis the action owns, so the parachute brake and the wheelie set LeftStickY
//     and never LeftStickX: the stick or the steering buttons still turn while braking
// An action whose capability is gone this frame does nothing (a stale button, a nitro on a car with no NOS), and
// nothing is left held: NewState is rebuilt from the devices every frame, so releasing an action needs no undo.
// Nitro presses no button at all: NitrousControl's own conditions take NitroRequested() beside GetCarGunFired().
#pragma once

#include "native_state.h"

namespace native_actions
{

enum Action
{
    ACT_JETPACK_DROP = 0,
    ACT_JETPACK_UP,
    ACT_JETPACK_DOWN,
    ACT_PARACHUTE_OPEN,
    ACT_PARACHUTE_BRAKE,
    ACT_SNIPER_ZOOM_IN,
    ACT_SNIPER_ZOOM_OUT,
    ACT_CAMERA_ZOOM_IN,
    ACT_CAMERA_ZOOM_OUT,
    ACT_SPECIAL_UP,
    ACT_SPECIAL_DOWN,
    ACT_TURRET_LEFT,
    ACT_TURRET_RIGHT,
    ACT_LOOK_LEFT,
    ACT_LOOK_RIGHT,
    ACT_ALT_FIRE,
    ACT_NITRO,
    ACT_GANG_FOLLOW,
    ACT_GANG_STAY,
    ACT_DIVE,
    ACT_KICK,
    ACT_CONV_YES,
    ACT_CONV_NO,
    ACT_WHEELIE_UP,
    ACT_LEAN_DOWN,
    ACT_FOOT_BEHIND,
    ACT_HYDRAULICS_JUMP,
    ACT_INTERACT,
    ACT_CRANE_MAGNET,
    ACT_GANG_RECRUIT,
    ACT_GANG_DISBAND,
    ACT_COUNT
};

// 00E1 numbering (Pad.cpp's PortScriptPadSet)
enum PadButton
{
    PB_L1 = 4,
    PB_L2 = 5,
    PB_R1 = 6,
    PB_R2 = 7,
    PB_DPAD_UP = 8,
    PB_DPAD_DOWN = 9,
    PB_DPAD_LEFT = 10,
    PB_DPAD_RIGHT = 11,
    PB_SQUARE = 14,
    PB_TRIANGLE = 15,
    PB_CROSS = 16,
    PB_CIRCLE = 17,
    PB_L3 = 18,
    PB_R3 = 19
};

enum Axis
{
    AX_LEFT_X = 0,
    AX_LEFT_Y = 1,
    AX_RIGHT_X = 2,
    AX_RIGHT_Y = 3,
    AX_COUNT = 4
};

// CPad stick units: -128..127 (PAD_STICK_RANGE 128); positive Y is the stick pulled back (down)
const int kStickFull = 128;

struct Overlay
{
    Overlay() : buttons(0), axisMask(0), nitro(false), hydraulics(false), disband(false), recruit(false)
    {
        for (int i = 0; i < AX_COUNT; i++)
            axis[i] = 0;
    }
    unsigned buttons;   // bit = 00E1 number
    unsigned axisMask;  // bit = Axis replaced
    int axis[AX_COUNT];
    bool nitro, hydraulics, disband, recruit;
};

inline unsigned Bit(int button)
{
    return 1u << button;
}

// the capability an action needs this frame (0: none needed beyond being in play)
inline unsigned NeededCaps(int action)
{
    using namespace native_state;
    switch (action)
    {
    case ACT_JETPACK_DROP:
    case ACT_JETPACK_UP:
    case ACT_JETPACK_DOWN:
        return CAP_JETPACK;
    case ACT_PARACHUTE_OPEN:
        return CAP_PARACHUTE_OPEN_ALLOWED;
    case ACT_PARACHUTE_BRAKE:
        return CAP_PARACHUTE_CANOPY;
    case ACT_SNIPER_ZOOM_IN:
    case ACT_SNIPER_ZOOM_OUT:
        return CAP_SNIPER_ZOOM;
    case ACT_CAMERA_ZOOM_IN:
    case ACT_CAMERA_ZOOM_OUT:
        return CAP_CAMERA_ZOOM;
    case ACT_SPECIAL_UP:
    case ACT_SPECIAL_DOWN:
        return CAP_SPECIAL_VERTICAL;
    case ACT_TURRET_LEFT:
    case ACT_TURRET_RIGHT:
        return CAP_TURRET_HORIZONTAL;
    case ACT_LOOK_LEFT:
    case ACT_LOOK_RIGHT:
        return CAP_LOOK_SIDEWAYS;
    case ACT_ALT_FIRE:
        return CAP_VEHICLE_SECONDARY;
    case ACT_NITRO:
        return CAP_NOS;
    case ACT_GANG_FOLLOW:
    case ACT_GANG_STAY:
        return CAP_GANG_COMMAND;
    case ACT_DIVE:
        return CAP_CAN_DIVE;
    case ACT_KICK:
        return CAP_MELEE | CAP_LOCK_ON;
    case ACT_CONV_YES:
    case ACT_CONV_NO:
        return 0;  // the legacy conversation bit
    case ACT_WHEELIE_UP:
    case ACT_LEAN_DOWN:
        return CAP_DRIVER;  // and a two-wheeler: Allowed()
    case ACT_HYDRAULICS_JUMP:
        return CAP_HYDRAULICS;
    case ACT_INTERACT:
        return CAP_INTERACT;
    case ACT_CRANE_MAGNET:
        return CAP_CRANE;
    case ACT_GANG_RECRUIT:
        return CAP_GANG_RECRUIT;
    case ACT_GANG_DISBAND:
        return CAP_GANG_DISBAND;
    case ACT_FOOT_BEHIND:
        return CAP_ON_FOOT;
    }
    return 0xFFFFFFFFu;
}

inline bool Allowed(int action, const native_state::Snapshot &s)
{
    using namespace native_state;
    if (action < 0 || action >= ACT_COUNT)
        return false;
    if ((s.legacy & (kLegacyNotPlaying | kLegacyCutscene)) != 0)
        return false;
    if (s.caps & CAP_CRANE)
        return action == ACT_CRANE_MAGNET || action == ACT_INTERACT ||
               action == ACT_SPECIAL_UP || action == ACT_SPECIAL_DOWN;
    if ((s.caps & CAP_CONTROLS_DISABLED) && action != ACT_CONV_YES && action != ACT_CONV_NO)
        return false;  // Pad.cpp's accessors answer nothing then; the conversation answers are read the same way
    unsigned need = NeededCaps(action);
    if ((s.caps & need) != need)
        return false;
    if (action == ACT_CONV_YES || action == ACT_CONV_NO)
        return (s.legacy & kLegacyConversation) != 0;
    if (action == ACT_WHEELIE_UP || action == ACT_LEAN_DOWN)
        return s.category == CAT_MOTORBIKE || s.category == CAT_BICYCLE;
    return true;
}

inline void SetAxis(Overlay &o, int axis, int value)
{
    o.axisMask |= 1u << axis;
    o.axis[axis] = value;
}

// held: bit = Action. mode: CPad::Mode (0-3)
inline Overlay Resolve(unsigned held, int mode, const native_state::Snapshot &s)
{
    Overlay o;
    if (mode < 0 || mode > 3)
        mode = 0;
    // opposite pairs on one axis: both held = neither (no direction wins by the order of the code)
    for (int a = 0; a < ACT_COUNT; a++)
    {
        if (!(held & (1u << a)) || !Allowed(a, s))
            continue;
        switch (a)
        {
        case ACT_JETPACK_DROP:  // GetExitVehicle
            o.buttons |= Bit(mode == 2 ? PB_L1 : PB_TRIANGLE);
            break;
        case ACT_JETPACK_UP:  // GetAccelerate
            if (mode == 3)
                SetAxis(o, AX_RIGHT_Y, -kStickFull);
            else
                o.buttons |= Bit(PB_CROSS);
            break;
        case ACT_JETPACK_DOWN:  // GetBrake
            if (mode == 3)
                SetAxis(o, AX_RIGHT_Y, kStickFull - 1);
            else
                o.buttons |= Bit(PB_SQUARE);
            break;
        case ACT_PARACHUTE_OPEN:  // the scripts' 00E1 0,17
            o.buttons |= Bit(PB_CIRCLE);
            break;
        case ACT_PARACHUTE_BRAKE:  // the scripts' "LeftStickY > 100" (parachute.scm +0xEAF): Y only
            SetAxis(o, AX_LEFT_Y, kStickFull - 1);
            break;
        case ACT_SNIPER_ZOOM_IN:  // SniperZoomIn: Square (Triangle in mode 2); never L2 (on foot: weapon switch)
        case ACT_CAMERA_ZOOM_IN:
            o.buttons |= Bit(mode == 2 ? PB_TRIANGLE : PB_SQUARE);
            break;
        case ACT_SNIPER_ZOOM_OUT:  // SniperZoomOut: Cross (Square in mode 2)
        case ACT_CAMERA_ZOOM_OUT:
            o.buttons |= Bit(mode == 2 ? PB_SQUARE : PB_CROSS);
            break;
        case ACT_SPECIAL_UP:  // GetCarGunUpDown: the right stick pushed up (mode 3: D-pad up)
            if (mode == 3 && !(s.caps & native_state::CAP_CRANE))
                o.buttons |= Bit(PB_DPAD_UP);
            else
                SetAxis(o, AX_RIGHT_Y, -kStickFull);
            break;
        case ACT_SPECIAL_DOWN:
            if (mode == 3 && !(s.caps & native_state::CAP_CRANE))
                o.buttons |= Bit(PB_DPAD_DOWN);
            else
                SetAxis(o, AX_RIGHT_Y, kStickFull - 1);
            break;
        case ACT_TURRET_LEFT:  // GetCarGunLeftRight (mode 3: D-pad)
            if (mode == 3 && !(s.caps & native_state::CAP_CRANE))
                o.buttons |= Bit(PB_DPAD_LEFT);
            else
                SetAxis(o, AX_RIGHT_X, -kStickFull);
            break;
        case ACT_TURRET_RIGHT:
            if (mode == 3 && !(s.caps & native_state::CAP_CRANE))
                o.buttons |= Bit(PB_DPAD_RIGHT);
            else
                SetAxis(o, AX_RIGHT_X, kStickFull - 1);
            break;
        case ACT_LOOK_LEFT:  // GetLookLeft: L2 alone; with R2 too it is GetLookBehindForCar
            o.buttons |= Bit(PB_L2);
            break;
        case ACT_LOOK_RIGHT:
            o.buttons |= Bit(PB_R2);
            break;
        case ACT_ALT_FIRE:  // GetCarGunFired 2: L1 in modes 0-2; mode 3 has no second fire
            if (mode != 3)
                o.buttons |= Bit(PB_L1);
            break;
        case ACT_NITRO:
            o.nitro = true;
            break;
        case ACT_HYDRAULICS_JUMP:
            o.hydraulics = true; // independent of L3 horn and R3 submission
            break;
        case ACT_INTERACT:
            o.buttons |= Bit(PB_TRIANGLE);
            break;
        case ACT_CRANE_MAGNET:
            o.buttons |= Bit(PB_CIRCLE);
            break;
        case ACT_GANG_DISBAND:
            o.disband = true;
            break;
        case ACT_GANG_RECRUIT:
            o.recruit = true;
            o.buttons |= Bit(PB_DPAD_UP);
            break;
        case ACT_GANG_FOLLOW:  // GetGroupControlForward
            o.buttons |= Bit(PB_DPAD_UP);
            break;
        case ACT_GANG_STAY:  // GetGroupControlBack
            o.buttons |= Bit(PB_DPAD_DOWN);
            break;
        case ACT_DIVE:  // WeaponJustDown: Circle (mode 2: Cross, mode 3: R1)
            o.buttons |= Bit(mode == 2 ? PB_CROSS : mode == 3 ? PB_R1 : PB_CIRCLE);
            break;
        case ACT_KICK:  // GetMeleeAttack(bAllAttacks): Triangle, with the lock-on the aim button holds
            o.buttons |= Bit(PB_TRIANGLE);
            break;
        case ACT_CONV_YES:  // GetConversationYes
            o.buttons |= Bit(PB_DPAD_RIGHT);
            break;
        case ACT_CONV_NO:
            o.buttons |= Bit(PB_DPAD_LEFT);
            break;
        case ACT_WHEELIE_UP:  // GetSteeringUpDown pulled back: the front up. Y only, the steering stays
            SetAxis(o, AX_LEFT_Y, kStickFull - 1);
            break;
        case ACT_LEAN_DOWN:
            SetAxis(o, AX_LEFT_Y, -kStickFull);
            break;
        case ACT_FOOT_BEHIND:  // GetLookBehindForPed: R3
            o.buttons |= Bit(PB_R3);
            break;
        }
    }
    // two actions on one axis pulling opposite ways cancel out (wheelie + lean, special up + down)
    const bool upDown = (held & (1u << ACT_SPECIAL_UP)) && (held & (1u << ACT_SPECIAL_DOWN)) &&
                        Allowed(ACT_SPECIAL_UP, s) && mode != 3;
    const bool leftRight = (held & (1u << ACT_TURRET_LEFT)) && (held & (1u << ACT_TURRET_RIGHT)) &&
                           Allowed(ACT_TURRET_LEFT, s) && mode != 3;
    const bool bike = (held & (1u << ACT_WHEELIE_UP)) && (held & (1u << ACT_LEAN_DOWN)) && Allowed(ACT_WHEELIE_UP, s);
    if (upDown)
        o.axis[AX_RIGHT_Y] = 0;
    if (leftRight)
        o.axis[AX_RIGHT_X] = 0;
    if (bike)
        o.axis[AX_LEFT_Y] = 0;
    return o;
}

// the actions held, set from the UI thread (JNI), read by the game thread
struct ActionEdges {
    bool hydraulics, jump, disband, recruit;
    ActionEdges() : hydraulics(false), jump(false), disband(false), recruit(false) {}
    void Update(const Overlay &o) {
        jump = o.hydraulics && !hydraulics;
        hydraulics = o.hydraulics;
        disband = o.disband;
        recruit = o.recruit;
    }
};

class Held
{
public:
    Held() : bits_(0) {}
    void Set(int action, bool down)
    {
        if (action < 0 || action >= ACT_COUNT)
            return;
        if (down)
            __atomic_fetch_or(&bits_, 1u << action, __ATOMIC_RELAXED);
        else
            __atomic_fetch_and(&bits_, ~(1u << action), __ATOMIC_RELAXED);
    }
    void ReleaseAll() { __atomic_store_n(&bits_, 0u, __ATOMIC_RELAXED); }
    unsigned Bits() const { return __atomic_load_n(&bits_, __ATOMIC_RELAXED); }

private:
    unsigned bits_;
};

}  // namespace native_actions
