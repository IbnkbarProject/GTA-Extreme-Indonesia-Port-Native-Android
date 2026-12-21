// v1.1.0 (55) P01a: the game's side of dyom_model_recovery.h (the rules and why are there). script3.cpp's
// REQUEST_MODEL / HAS_MODEL_LOADED / MARK_MODEL_AS_NO_LONGER_NEEDED, script.cpp's CREATE_CHAR and script13.cpp's
// SET_PLAYER_MODEL call these, in their PLATFORM_LINUX blocks; script.cpp's CTheScripts::Init resets the table.
#include "dyom_model_recovery.h"

#include "cleo.h"

#include "Control/script.h"
#include "Core/Game.h"
#include "Core/ModelIds.h"
#include "Core/Timer.h"
#include "ModelInfo/ModelInfo.h"
#include "ModelInfo/PedModelInfo.h"
#include "Peds/PedType.h"
#include "Renderer/Streaming.h"
#include "Text/messages.h"

#include <stdio.h>
#include <string.h>

extern "C" int PortCleoIsScript(CRunningScript *script);
int PortStreamingModelFailures(int32 index);  // streaming.cpp

namespace
{

// The replacements, in order: GTA SA's own street civilians of each kind (peds.ide: 7 male01, 14 bmori, 15 bmost;
// 9 bfori, 10 bfost, 12 bfyri, 13 bfyst). Each is checked in the running game before use (Probe): a mod that changed
// or broke one only makes it skipped.
const int kMale[dyom_recovery::Recovery::kMaxCandidates] = {7, 14, 15, -1};
const int kFemale[dyom_recovery::Recovery::kMaxCandidates] = {9, 10, 12, 13};

dyom_recovery::Recovery gRecovery(kMale, kFemale);

class GameProbe : public dyom_recovery::Probe
{
public:
    dyom_recovery::Facts Get(int model) const
    {
        dyom_recovery::Facts f;
        if (model < 0 || model >= NUM_MODEL_INFOS || !CModelInfo::GetModelInfo(model))
            return f;
        CBaseModelInfo *info = CModelInfo::GetModelInfo(model);
        f.known = true;
        f.ped = info->GetModelType() == MI_TYPE_PED;
        if (!f.ped)
            return f;
        ePedType type = static_cast<CPedModelInfo *>(info)->GetDefaultPedType();
        f.civ = type == PEDTYPE_CIVMALE ? dyom_recovery::CIV_MALE
              : type == PEDTYPE_CIVFEMALE ? dyom_recovery::CIV_FEMALE : dyom_recovery::CIV_OTHER;
        f.reserved = model == MODEL_NULL || model == MODEL_CSPLAY ||
                     (model >= MODEL_SPECIAL01 && model <= MODEL_SPECIAL10) || type == PEDTYPE_COP ||
                     type == PEDTYPE_MEDIC || type == PEDTYPE_FIRE;
        f.inImage = CStreaming::IsObjectInCdImage(model);
        f.broken = PortStreamingModelBroken(model);
        f.loaded = CStreaming::HasModelLoaded(model);
        f.rwObject = info->GetRwObject() != NULL;
        f.failures = PortStreamingModelFailures(model);
        return f;
    }
};

// DYOM's context: a mission-pack game and the pack's own scr.scm, not a CLEO script (cleo.cpp's 0AB0 convention)
bool DyomContext(CRunningScript *script)
{
    return CGame::bMissionPackGame != 0 && script && !PortCleoIsScript(script);
}

void Where(CRunningScript *script, char *out, size_t size)
{
    snprintf(out, size, "%.8s +0x%X", script->ScriptName,
             (unsigned)(script->PCPointer - script->BaseAddressOfThisScript));
}

void Log(CRunningScript *script, int events, int original, int effective)
{
    if (!events)
        return;
    char where[48];
    Where(script, where, sizeof(where));
    if (events & dyom_recovery::EV_TERMINAL)
        fprintf(stderr, "[dyom-model] original=%d state=terminal_broken (%s, pack %d)\n", original, where,
                (int)CGame::bMissionPackGame);
    if (events & dyom_recovery::EV_REQUESTED)
        fprintf(stderr, "[dyom-model] original=%d fallback=%d state=requested (%s)\n", original, effective, where);
    if (events & dyom_recovery::EV_LOADED)
        fprintf(stderr, "[dyom-model] original=%d effective=%d state=loaded (%s)\n", original, effective, where);
    if (events & dyom_recovery::EV_CREATED)
        fprintf(stderr, "[dyom-model] original=%d effective=%d state=created (%s)\n", original, effective, where);
    if (events & dyom_recovery::EV_FAILED)
    {
        fprintf(stderr, "[dyom-model] original=%d state=recovery_failed: no working replacement; the mission waits "
                        "for it (%s)\n", original, where);
        // the message stays the game's: it holds the pointer
        static char text[160];
        snprintf(text, sizeof(text), "Model aktor DYOM %d rusak dan tidak ada pengganti. Hentikan misi lewat menu "
                                     "jeda.", original);
        CMessages::AddMessage(text, 8000, 0, false);
    }
}

GameProbe gProbe;

}  // namespace

// CTheScripts::Init: New Game, Load, a mission pack's start
void PortDyomRecoveryReset()
{
    if (gRecovery.Mappings() || gRecovery.Claims())
        fprintf(stderr, "[dyom-model] reset: %d replacement(s), %d claim(s) dropped\n", gRecovery.Mappings(),
                gRecovery.Claims());
    gRecovery.Reset();
}

// REQUEST_MODEL: the model to request for `model` (itself, unless DYOM's model can never load)
int PortDyomRequestModel(CRunningScript *script, int model)
{
    bool dyom = DyomContext(script);
    dyom_recovery::Route r = gRecovery.Ask(model, dyom, gProbe, true);
    Log(script, r.events, model, r.model);
    if (dyom)
        gRecovery.Claim((size_t)script, model, r.model);
    return r.model;
}

// HAS_MODEL_LOADED: the game's answer for `model`; a replaced model answers TRUE only when its replacement is in
// memory with its clump
bool PortDyomHasModelLoaded(CRunningScript *script, int model)
{
    bool dyom = DyomContext(script);
    dyom_recovery::Route r = gRecovery.Ask(model, dyom, gProbe, false);
    if (r.request)
    {
        // the model broke after its request (the usual way: REQUEST, then its two failed loads): its replacement is
        // requested here, on this script's account, as REQUEST_MODEL would have
        CStreaming::RequestModel(r.model, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
        CTheScripts::ScriptResourceManager.AddToResourceManager(r.model, SCRIPT_RESOURCE_MODEL, script);
        gRecovery.Claim((size_t)script, model, r.model);
    }
    Log(script, r.events, model, r.model);
    bool loaded;
    if (r.model != model)
    {
        loaded = dyom_recovery::LoadedForScript(gProbe.Get(r.model));
        if (loaded)
            Log(script, gRecovery.NoteLoaded(model), model, r.model);
    }
    else
        loaded = CStreaming::HasModelLoaded(model);
    if (dyom)
        gRecovery.NoteWait(model, r.model, loaded, CTimer::m_snTimeInMilliseconds);
    return loaded;
}

// MARK_MODEL_AS_NO_LONGER_NEEDED: true when done here (a claim of this table), false for the game's own code
bool PortDyomReleaseModel(CRunningScript *script, int model)
{
    if (!DyomContext(script))
        return false;
    int effective = model;
    dyom_recovery::Release rel = gRecovery.Unclaim((size_t)script, model, &effective);
    if (rel == dyom_recovery::REL_KEEP)
        return true;
    if (rel == dyom_recovery::REL_UNTRACKED)
    {
        if (!gRecovery.Mapped(model))
            return false;
        // another thread's request (DYOM's ACTLOAD asks, the actor's thread releases): what the game does with the
        // original, with the replacement
        effective = gRecovery.Effective(model, true);
    }
    if (CTheScripts::ScriptResourceManager.RemoveFromResourceManager(effective, SCRIPT_RESOURCE_MODEL, script))
        CStreaming::SetMissionDoesntRequireModel(effective);
    return true;
}

// CREATE_CHAR / SET_PLAYER_MODEL: the model to use for `model`
int PortDyomModelForCreate(CRunningScript *script, int model)
{
    return gRecovery.Effective(model, DyomContext(script));
}

// an actor or the player was made from `effective` for `original`
void PortDyomModelCreated(CRunningScript *script, int original, int effective)
{
    if (original != effective)
        Log(script, gRecovery.NoteCreated(original), original, effective);
}

// the black-screen line (osw_linux.cpp): what a DYOM thread waits for, "" when nothing
void PortDyomRecoveryDescribe(char *out, int size)
{
    int original = -1, effective = -1;
    unsigned int ms = 0;
    if (size <= 0)
        return;
    out[0] = '\0';
    if (!gRecovery.Waiting(&original, &effective, &ms))
        return;
    const char *state = gRecovery.Failed(original) ? "recovery_failed"
                      : dyom_recovery::StateName(dyom_recovery::Classify(gProbe.Get(effective)));
    snprintf(out, size, "DYOM waits for model %d (via %d: %s) for %u ms of game time", original, effective, state, ms);
}
