// v1.1.0 (56) P06: the overlay's native input state in one place (docs/INPUT_CONTRACT_v56.md):
//   - the scripts' pad buttons held per source (pad_owner.h), what src/Game/Core/Pad.cpp's CPad::Update lays over
//     NewState (PortScriptPadHeld); up to v55 one mask in Pad.cpp held them for every source
//   - the contextual actions held (native_actions.h) and what they mean this frame (PortNativeActionsResolve)
//   - the frame's state snapshot (native_state.h), published by osw_linux.cpp, read by JNI (main.c)
#include "native_state.h"
#include "native_actions.h"
#include "pad_owner.h"

namespace
{
pad_owner::Owners gOwners;
native_actions::Held gActions;
native_actions::ActionEdges gEdges;
bool gDisbandEdge, gRecruitEdge;
native_state::Publisher gPublisher;
bool gNitroRequested;  // the game thread's, from the last resolve
}  // namespace

extern "C" void PortScriptPadSetOwner(int owner, int button, int down)
{
    gOwners.Set(owner, button, down != 0);
}

extern "C" void PortScriptPadReleaseOwner(int owner)
{
    if (owner < 0)
        gOwners.ReleaseAll();
    else
        gOwners.Release(owner);
}

// v55's entry points, the overlay's own (main.c's nativeScriptPad): -1 lets the overlay's buttons go, no one else's
extern "C" void PortScriptPadSet(int button, int down)
{
    gOwners.Set(pad_owner::OWNER_OVERLAY, button, down != 0);
}

extern "C" void PortScriptPadReleaseAll(void)
{
    gOwners.Release(pad_owner::OWNER_OVERLAY);
}

extern "C" unsigned int PortScriptPadHeld(void)
{
    return gOwners.Held();
}

extern "C" void PortNativeActionSet(int action, int down)
{
    gActions.Set(action, down != 0);
}

extern "C" void PortNativeActionsReleaseAll(void)
{
    gActions.ReleaseAll();
}

// the game thread, once a frame: the four values of the frame together. Returns 1 when the legacy word changed (post
// 0x8001 as up to v55), 2 when only the rest did (post 0x8006), 0 when nothing did
extern "C" int PortNativeStatePublish(unsigned legacy, unsigned caps, int category, int model)
{
    native_state::Snapshot s;
    s.legacy = legacy;
    s.caps = caps;
    s.category = category;
    s.model = model;
    native_state::Change c = gPublisher.Publish(s);
    return c.legacy ? 1 : c.extra ? 2 : 0;
}

extern "C" void PortNativeStateReset(void)
{
    gPublisher.Reset();
    gEdges = native_actions::ActionEdges();
    gDisbandEdge = gRecruitEdge = false;
}

// JNI (any thread): kFields ints, 1 when read
extern "C" int PortNativeStateRead(int *out, int count)
{
    if (!out || count < native_state::kFields)
        return 0;
    return gPublisher.Read(out) ? 1 : 0;
}

// Pad.cpp's CPad::Update for pad 0: the held actions for this Mode and the last published frame
extern "C" void PortNativeActionsResolve(int mode, unsigned *buttons, unsigned *axisMask, int *axes)
{
    int fields[native_state::kFields];
    native_state::Snapshot s;
    unsigned held = gActions.Bits();
    if (held && gPublisher.Read(fields))
    {
        s.legacy = (unsigned)fields[2];
        s.caps = (unsigned)fields[3];
        s.category = fields[4];
        s.model = fields[5];
    }
    else
        s.legacy = native_state::kLegacyNotPlaying;  // nothing held, or no frame yet: nothing allowed
    native_actions::Overlay o = native_actions::Resolve(held, mode, s);
    *buttons = o.buttons;
    *axisMask = o.axisMask;
    for (int i = 0; i < native_actions::AX_COUNT; i++)
        axes[i] = o.axis[i];
    gNitroRequested = o.nitro;
    gDisbandEdge = o.disband && !gEdges.disband;
    gRecruitEdge = o.recruit && !gEdges.recruit;
    gEdges.Update(o);
}

// Automobile.cpp's NitrousControl, beside GetCarGunFired, inside its own conditions
extern "C" int PortNativeNitroRequested(void)
{
    return gNitroRequested ? 1 : 0;
}

// The game thread consumes each contextual press once, independent of frame rate.
extern "C" int PortHydraulicToggle()
{
    bool pressed = gEdges.jump;
    gEdges.jump = false;
    return pressed;
}
extern "C" int PortHydraulicHeld() { return gEdges.hydraulics; }
extern "C" int PortGroupAction()
{
    int action = gDisbandEdge ? -1 : gRecruitEdge ? 1 : 0;
    gDisbandEdge = gRecruitEdge = false;
    return action;
}
extern "C" int PortRecruitHeld() { return gEdges.recruit; }
