#include "pool_controls.h"
// What the PC 1.0 bridge (pc_compat_bridge.cpp) reaches in the game: the PC
// globals, struct fields and functions that GTA Extreme Indonesia v7.1's CLEO
// scripts and DYOM's scr.scm use. Every address and offset below was checked
// against the original gta_sa.exe 1.0 US (xrefs, bytes) and src/'s headers
// (HANDOFF.md, Phase 4); nothing else is mapped, and an access anywhere else
// is logged as unmapped.
#include "pc_compat_game.h"
#include "platform.h"

#include "limits.h"
#include "pc_compat_bridge.h"
#include "cleo_input.h"          // v1.1.0 (56) P02: the virtual keys
#include "pc_compat_weapon_info.h"
#include "pc_keyboard_mirror.h"   // v1.1.0 (56) P02
#include "win32_virtual.h"        // v1.1.0 (56) P02

#include "Animation/AnimBlendClumpData.h"
#include "Control/cheat.h"
#include "Control/pathfind.h"
#include "Control/script.h"
#include "Collision/ColPoint.h"
#include "Core/Camera.h"
#include "Core/Pad.h"
#include "Core/Physical.h"
#include "Core/Pools.h"
#include "Vehicles/Heli.h"  // the vehicle pool's slot size on 32-bit targets (Pools.h: CPool<CVehicle, CHeli>)
#include "Core/Timer.h"
#include "Core/World.h"
#include "Core/player.h"
#include "FrontEnd/Frontend.h"
#include "FrontEnd/hud.h"
#include "ModelInfo/ModelInfo.h"
#include "ModelInfo/VehicleModelInfo.h"
#include "Objects/CutsceneObject.h"
#include "Objects/Object.h"
#include "Peds/Ped.h"
#include "Peds/copped.h"
#include "Renderer/Coronas.h"
#include "Renderer/font.h"
#include "Renderer/Streaming.h"
#include "RwStuff/handy.h"
#include "Text/text.h"
#include "Vehicles/Automobile.h"
#include "Vehicles/Vehicle.h"
#include "Weapons/WeaponInfo.h"

#include <rphanim.h>

#include <stdio.h>
#include <string.h>

#include <map>
#include <string>

extern "C" int PortCleoScriptAlive(CRunningScript *script);
extern "C" int PortCleoScriptCode(CRunningScript *script, UInt8 **base, UInt32 *size);
Int32 *PortTrainConfigs(Int32 *pCount);  // Train.cpp

namespace {

// ---- the PC's sizes (CPools::Initialise and the pools' constructors) --------

const uint32_t kPcPedSize = 0x7C4;      // 5503F0: imul 0x7c4, 140 slots
const uint32_t kPcVehicleSize = 0xA18;  // 5504C0: imul 0xa18, 110 slots
const uint32_t kPcObjectSize = 0x19C;   // 550640: imul 0x19c, 350 slots
const uint32_t kPcPoolSize = 0x14;      // operator new(0x14) for each CPool
const uint32_t kPcScriptSize = 0xE0;    // CRunningScript (Arch64Serialize.h static_assert)
const uint32_t kPcFrameDataSize = 0x18; // AnimBlendFrameData: flags, RwV3d, a pointer, the bone tag

int kPed = -1, kVehicle = -1, kObject = -1;
int kScript = -1, kPool = -1, kPoolFlags = -1;
int kClump = -1, kHierarchy = -1, kMatrices = -1, kFrame = -1;
int kModelInfo = -1, kVehicleStruct = -1, kPathNodes = -1, kPathLinks = -1;

bool InPool(const CEntity *entity)
{
    if (!entity)
        return false;
    if (entity->GetIsTypePed())
        return CPools::GetPedPool().IsValidPtr((CPed *)entity);
    if (entity->GetIsTypeVehicle())
        return CPools::GetVehiclePool().IsValidPtr((CVehicle *)entity);
    if (entity->GetIsTypeObject())
        return CPools::GetObjectPool().IsValidPtr((CObject *)entity);
    return false;
}

// a CEntity * as a script sees it: its pool slot's address
uint32_t EntityAddress(CEntity *entity)
{
    if (!entity)
        return 0;
    if (entity->GetIsTypePed())
        return PcBridgePoolAddress(PCB_POOL_PED, entity);
    if (entity->GetIsTypeVehicle())
        return PcBridgePoolAddress(PCB_POOL_VEHICLE, entity);
    if (entity->GetIsTypeObject())
        return PcBridgePoolAddress(PCB_POOL_OBJECT, entity);
    return 0;
}

RpClump *ClumpOf(const CEntity *entity)
{
    RwObject *object = entity ? entity->m_pRwObject : NULL;
    return object && RwObjectGetType(object) == rpCLUMP ? (RpClump *)object : NULL;
}

RpHAnimHierarchy *HierarchyOf(const CEntity *entity)
{
    RpClump *clump = ClumpOf(entity);
    return clump ? GetAnimHierarchyFromSkinClump(clump) : NULL;
}

void StoreFloat(uint32_t *value, float f)
{
    memcpy(value, &f, 4);
}

float LoadFloat(uint32_t value)
{
    float f;
    memcpy(&f, &value, 4);
    return f;
}

bool IsFiniteFloat(float f)
{
    return f == f && (f - f) == 0.0f;
}

// copies size bytes of a host field at a byte offset into it
bool ReadBytes(const void *field, uint32_t fieldSize, uint32_t offset, int size, uint32_t *value)
{
    if (offset + (uint32_t)size > fieldSize)
        return false;
    const UInt8 *bytes = (const UInt8 *)field + offset;
    uint32_t out = 0;
    for (int i = size - 1; i >= 0; i--)
        out = (out << 8) | bytes[i];
    *value = out;
    return true;
}

bool WriteBytes(void *field, uint32_t fieldSize, uint32_t offset, int size, uint32_t value)
{
    if (offset + (uint32_t)size > fieldSize)
        return false;
    UInt8 *bytes = (UInt8 *)field + offset;
    for (int i = 0; i < size; i++)
        bytes[i] = (UInt8)(value >> (8 * i));
    return true;
}

// ---- entities: the fields the scripts use ----------------------------------

// CEntity / CPhysical, at the same PC offsets in a ped, a vehicle and an object
bool ReadPhysical(CPhysical *physical, uint32_t offset, int size, uint32_t *value)
{
    if (offset == 0x18 && size == 4)  // CEntity::m_pRwObject (Entity.h:68)
    {
        *value = PcBridgeProxy(kClump, ClumpOf(physical), physical);
        return true;
    }
    if (offset == 0x22 && size == 2)  // CEntity::m_nModelIndex (Entity.h:107)
    {
        *value = (uint32_t)(UInt16)physical->GetModelIndex();
        return true;
    }
    if (offset >= 0x40 && offset < 0x44)  // m_nPhysicalFlags (Physical.h:71): 32 bits, LSB first on both
        return ReadBytes(&physical->m_nPhysicalFlags, 4, offset - 0x40, size, value);
    if (offset == 0x98 && size == 4)  // m_fAirResistance (Physical.h:83)
    {
        StoreFloat(value, physical->m_fAirResistance);
        return true;
    }
    return false;
}

bool WritePhysical(CPhysical *physical, uint32_t offset, int size, uint32_t value)
{
    if (offset == 0x98 && size == 4)  // cannon.cs: 1.0
    {
        physical->m_fAirResistance = LoadFloat(value);
        return true;
    }
    return false;
}

bool PedRead(void *host, const void *, uint32_t offset, int size, uint32_t *value)
{
    CPed *ped = (CPed *)host;
    if (offset >= 0x488 && offset < 0x488 + 19 * 4 && (offset - 0x488) % 4 == 0 && size == 4)  // m_aPedFrames
    {
        *value = PcBridgeProxy(kFrame, ped->m_aPedFrames[(offset - 0x488) / 4], ped);
        return true;
    }
    if (offset == 0x58C && size == 4)  // m_pMyVehicle (Ped.h:332; neon_by_DK22.cs)
    {
        *value = EntityAddress(ped->m_pMyVehicle);
        return true;
    }
    if (offset == 0x71C && size == 4)  // m_pEntLockOnTarget (Ped.h:344)
    {
        *value = EntityAddress(ped->m_pEntLockOnTarget);
        return true;
    }
    return ReadPhysical(ped, offset, size, value);
}

bool PedWrite(void *host, const void *, uint32_t offset, int size, uint32_t value)
{
    return WritePhysical((CPed *)host, offset, size, value);
}

bool VehicleRead(void *host, const void *, uint32_t offset, int size, uint32_t *value)
{
    CVehicle *vehicle = (CVehicle *)host;
    if (offset == 0x280 && size == 2)  // m_VehicleAudioEntity (0x138) . m_ACPlayPositionThisFrame (0x148)
    {
        *value = (uint32_t)(UInt16)vehicle->m_VehicleAudioEntity.PortACPlayPositionThisFrame();
        return true;
    }
    // CAutoPilot (0x390): OldLink +0x14 (0x3A4), NewLink +0x16 (0x3A6), VeryOldLink +0x18 (0x3A8) (AutoPilot.h:150-152)
    if (offset == 0x3A4 && size == 2)
    {
        *value = vehicle->AutoPilot.OldLink.PortRaw();
        return true;
    }
    if (offset == 0x3A6 && size == 2)
    {
        *value = vehicle->AutoPilot.NewLink.PortRaw();
        return true;
    }
    if (offset == 0x3A8 && size == 2)
    {
        *value = vehicle->AutoPilot.VeryOldLink.PortRaw();
        return true;
    }
    if (offset >= 0x428 && offset < 0x430)  // m_nVehicleFlags (Vehicle.h:299), 8 bytes of bits
        return ReadBytes(&vehicle->m_nVehicleFlags, 8, offset - 0x428, size, value);
    if (offset == 0x49C && size == 4)  // m_fGasPedal (Vehicle.h:325)
    {
        StoreFloat(value, vehicle->m_fGasPedal);
        return true;
    }
    if (offset == 0x4C4 && size == 4)  // m_pTowingVehicle (Vehicle.h:346)
    {
        *value = EntityAddress(vehicle->m_pTowingVehicle);
        return true;
    }
    if (offset == 0x4C8 && size == 4)  // m_pVehicleBeingTowed (Vehicle.h:347)
    {
        *value = EntityAddress(vehicle->m_pVehicleBeingTowed);
        return true;
    }
    if (offset >= 0x590 && offset < 0x594)  // m_baseVehicleType (Vehicle.h:392)
        return ReadBytes(&vehicle->m_baseVehicleType, 4, offset - 0x590, size, value);
    if (offset >= 0x594 && offset < 0x598)  // m_vehicleType (Vehicle.h:393)
        return ReadBytes(&vehicle->m_vehicleType, 4, offset - 0x594, size, value);
    if ((offset == 0x94C || offset == 0x950) && size == 4 && vehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        // CAutomobile::GunOrientation, GunElevation (Automobile.h:120-121; the Rhino's turret)
        CAutomobile *car = (CAutomobile *)vehicle;
        StoreFloat(value, offset == 0x94C ? car->GunOrientation : car->GunElevation);
        return true;
    }
    return ReadPhysical(vehicle, offset, size, value);
}

bool VehicleWrite(void *host, const void *, uint32_t offset, int size, uint32_t value)
{
    return WritePhysical((CVehicle *)host, offset, size, value);
}

bool ObjectRead(void *host, const void *, uint32_t offset, int size, uint32_t *value)
{
    return ReadPhysical((CObject *)host, offset, size, value);
}

bool ObjectWrite(void *host, const void *, uint32_t offset, int size, uint32_t value)
{
    return WritePhysical((CObject *)host, offset, size, value);
}

const PcbKind kPedKind = {"CPed", kPcPedSize, NULL, PedRead, PedWrite, NULL};
const PcbKind kVehicleKind = {"CVehicle", kPcVehicleSize, NULL, VehicleRead, VehicleWrite, NULL};
const PcbKind kObjectKind = {"CObject", kPcObjectSize, NULL, ObjectRead, ObjectWrite, NULL};

// ---- pools -----------------------------------------------------------------

int PedCount() { return CPools::ms_pPedPool ? CPools::GetPedPool().GetSize() : 0; }
int VehicleCount() { return CPools::ms_pVehiclePool ? CPools::GetVehiclePool().GetSize() : 0; }
int ObjectCount() { return CPools::ms_pObjectPool ? CPools::GetObjectPool().GetSize() : 0; }
void *PedAt(int slot) { return CPools::GetPedPool().GetSlot(slot); }
void *VehicleAt(int slot) { return CPools::GetVehiclePool().GetSlot(slot); }
void *ObjectAt(int slot) { return CPools::GetObjectPool().GetSlot(slot); }

int PedSlot(const void *host)
{
    CPed *ped = (CPed *)host;
    return CPools::ms_pPedPool && CPools::GetPedPool().IsValidPtr(ped) ? CPools::GetPedPool().GetJustIndex(ped) : -1;
}

int VehicleSlot(const void *host)
{
    CVehicle *vehicle = (CVehicle *)host;
    return CPools::ms_pVehiclePool && CPools::GetVehiclePool().IsValidPtr(vehicle)
               ? CPools::GetVehiclePool().GetJustIndex(vehicle)
               : -1;
}

int ObjectSlot(const void *host)
{
    CObject *object = (CObject *)host;
    return CPools::ms_pObjectPool && CPools::GetObjectPool().IsValidPtr(object)
               ? CPools::GetObjectPool().GetJustIndex(object)
               : -1;
}

PcbPool gPedPool = {"peds", kPcPedSize, -1, PedCount, PedAt, PedSlot};
PcbPool gVehiclePool = {"vehicles", kPcVehicleSize, -1, VehicleCount, VehicleAt, VehicleSlot};
PcbPool gObjectPool = {"objects", kPcObjectSize, -1, ObjectCount, ObjectAt, ObjectSlot};

int PoolCount(int pool)
{
    return pool == PCB_POOL_PED ? PedCount() : pool == PCB_POOL_VEHICLE ? VehicleCount() : ObjectCount();
}

// a slot's flag byte: the free bit and the reuse count (Pool.h)
bool PoolFlag(int pool, int slot, UInt8 *flag)
{
    if (slot < 0 || slot >= PoolCount(pool))
        return false;
    bool free;
    int reference;
    if (pool == PCB_POOL_PED)
    {
        free = CPools::GetPedPool().GetIsFree(slot);
        reference = CPools::GetPedPool().GetReference(slot);
    }
    else if (pool == PCB_POOL_VEHICLE)
    {
        free = CPools::GetVehiclePool().GetIsFree(slot);
        reference = CPools::GetVehiclePool().GetReference(slot);
    }
    else
    {
        free = CPools::GetObjectPool().GetIsFree(slot);
        reference = CPools::GetObjectPool().GetReference(slot);
    }
    *flag = (UInt8)((free ? POOL_FLAG_IS_FREE : 0) | (reference & POOL_FLAG_REFERENCE_MASK));
    return true;
}

// a CPool (host: the pool's number + 1): +0 the slots, +4 the flags, +8 the size (CPool ctor 5503F0)
bool PoolRead(void *host, const void *, uint32_t offset, int size, uint32_t *value)
{
    int pool = (int)(intptr_t)host - 1;
    if (size != 4)
        return false;
    if (offset == 0)
        *value = PcBridgePoolBase(pool);
    else if (offset == 4)
        *value = PcBridgeProxy(kPoolFlags, host, NULL);
    else if (offset == 8)
        *value = (uint32_t)PoolCount(pool);
    else
        return false;
    return true;
}

bool PoolFlagsRead(void *host, const void *, uint32_t offset, int size, uint32_t *value)
{
    int pool = (int)(intptr_t)host - 1;
    uint32_t out = 0;
    for (int i = size - 1; i >= 0; i--)
    {
        UInt8 flag;
        if (!PoolFlag(pool, (int)offset + i, &flag))
            return false;
        out = (out << 8) | flag;
    }
    *value = out;
    return true;
}

const PcbKind kPoolKind = {"CPool", kPcPoolSize, NULL, PoolRead, NULL, NULL};
const PcbKind kPoolFlagsKind = {"CPool flags", 0, NULL, PoolFlagsRead, NULL, NULL};

uint32_t PoolAddress(int pool)
{
    return PcBridgeProxy(kPool, (void *)(intptr_t)(pool + 1), NULL);
}

// ---- RenderWare: clump, hierarchy, matrices, a ped's frame data ------------

bool ClumpValid(void *host, const void *owner)
{
    return InPool((const CEntity *)owner) && ClumpOf((const CEntity *)owner) == host;
}

bool HierarchyValid(void *host, const void *owner)
{
    return InPool((const CEntity *)owner) && HierarchyOf((const CEntity *)owner) == host;
}

bool MatricesValid(void *host, const void *owner)
{
    if (!InPool((const CEntity *)owner))
        return false;
    RpHAnimHierarchy *hierarchy = HierarchyOf((const CEntity *)owner);
    return hierarchy && RpHAnimHierarchyGetMatrixArray(hierarchy) == host;
}

// RwMatrix is 0x40 bytes with no pointers, the PC's layout
void *MatricesResolve(void *host, const void *owner, uint32_t offset, uint32_t *length, bool write)
{
    RpHAnimHierarchy *hierarchy = HierarchyOf((const CEntity *)owner);
    if (write || !hierarchy || hierarchy->numNodes <= 0)
        return NULL;
    uint32_t size = (uint32_t)hierarchy->numNodes * (uint32_t)sizeof(RwMatrix);
    if (offset >= size)
        return NULL;
    if (*length > size - offset)
        *length = size - offset;
    return (UInt8 *)host + offset;
}

bool FrameValid(void *host, const void *owner)
{
    const CPed *ped = (const CPed *)owner;
    if (!CPools::GetPedPool().IsValidPtr((CPed *)ped))
        return false;
    for (int i = 0; i < 19; i++)
        if (ped->m_aPedFrames[i] == host)
            return true;
    return false;
}

// AnimBlendFrameData (AnimBlendClumpData.h:28): Flags 0, posn 4-0xF, the frame pointer 0x10, boneTag 0x14
bool FrameRead(void *host, const void *, uint32_t offset, int size, uint32_t *value)
{
    AnimBlendFrameData *frame = (AnimBlendFrameData *)host;
    if (offset == 0x14 && size == 4)
    {
        *value = (uint32_t)frame->boneTag;
        return true;
    }
    if (offset < 1)
        return ReadBytes(&frame->Flags, 1, offset, size, value);
    if (offset >= 4 && offset < 0x10)
        return ReadBytes(&frame->posn, 12, offset - 4, size, value);
    return false;
}

const PcbKind kClumpKind = {"RpClump", 0, ClumpValid, NULL, NULL, NULL};
const PcbKind kHierarchyKind = {"RpHAnimHierarchy", 0, HierarchyValid, NULL, NULL, NULL};
const PcbKind kMatricesKind = {"RwMatrix[]", 0, MatricesValid, NULL, NULL, MatricesResolve};
const PcbKind kFrameKind = {"AnimBlendFrameData", kPcFrameDataSize, FrameValid, FrameRead, NULL, NULL};

// ---- model info & vehicle structure (turn_indicators2.1.cs) ----------------

bool ModelInfoRead(void *host, const void *, uint32_t offset, int size, uint32_t *value)
{
    CBaseModelInfo *mi = (CBaseModelInfo *)host;
    if (!mi)
        return false;
    if (offset == 0x5C && size == 4 && mi->GetModelType() == MI_TYPE_VEHICLE)  // CVehicleModelInfo::m_pStructure
    {
        CVehicleModelInfo::CVehicleStructure *s = ((CVehicleModelInfo *)mi)->PortGetStructure();
        *value = s ? PcBridgeProxy(kVehicleStruct, s, mi) : 0;
        return true;
    }
    return false;
}

bool VehicleStructValid(void *host, const void *owner)
{
    const CVehicleModelInfo *vmi = (const CVehicleModelInfo *)owner;
    if (!vmi || vmi->PortGetStructure() != host)
        return false;
    return CVehicleModelInfo::CVehicleStructure::m_pInfoPool != NULL &&
           CVehicleModelInfo::CVehicleStructure::m_pInfoPool->IsValidPtr(
               (CVehicleModelInfo::CVehicleStructure *)host);
}

// CVehicleStructure::m_positions[15] (0x00..0xB3, 15 * 12 bytes of floats: headlights at 0x00, taillights at 0x0C)
bool VehicleStructRead(void *host, const void *, uint32_t offset, int size, uint32_t *value)
{
    CVehicleModelInfo::CVehicleStructure *s = (CVehicleModelInfo::CVehicleStructure *)host;
    if (offset + (uint32_t)size <= sizeof(s->m_positions))
        return ReadBytes(s->m_positions, sizeof(s->m_positions), offset, size, value);
    return false;
}

// CPathFind::pLinks[region] (CCarPathLink stride 0x0E bytes: CoorsX at +0, CoorsY at +2)
bool PathLinksRead(void *host, const void *, uint32_t offset, int size, uint32_t *value)
{
    int region = (int)(intptr_t)host - 1;
    if (region < 0 || region >= NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS)
        return false;
    CCarPathLink *links = ThePaths.pLinks[region];
    if (!links)
        return false;
    uint32_t idx = offset / 0x0Eu;
    uint32_t field = offset % 0x0Eu;
    if (idx >= (uint32_t)ThePaths.NumCarPathLinks[region])
        return false;
    if (field == 0 && size == 2)
        return ReadBytes(&links[idx].CoorsX, 2, 0, 2, value);
    if (field == 2 && size == 2)
        return ReadBytes(&links[idx].CoorsY, 2, 0, 2, value);
    return false;
}

const PcbKind kModelInfoKind = {"CBaseModelInfo", 0x308, NULL, ModelInfoRead, NULL, NULL};
const PcbKind kVehicleStructKind = {"CVehicleStructure", 0x314, VehicleStructValid, VehicleStructRead, NULL, NULL};
const PcbKind kPathNodesKind = {"CPathNode[]", 0, NULL, NULL, NULL, NULL};
const PcbKind kPathLinksKind = {"CCarPathLink[]", 0, NULL, PathLinksRead, NULL, NULL};

// ---- scripts (0A9F) ----------------------------------------------------------

bool ScriptValid(void *host, const void *)
{
    return PortCleoScriptAlive((CRunningScript *)host) != 0;
}

// a pointer into a script's code: its own buffer for a .cs script, ScriptSpace for the game's
uint32_t CodeAddress(CRunningScript *script, UInt8 *at)
{
    UInt8 *base = NULL;
    UInt32 size = 0;
    if (PortCleoScriptCode(script, &base, &size))
    {
        if (at < base || at > base + size)
            return 0;
        uint32_t start = PcBridgeMap(base, size, true, script);
        return start ? start + (uint32_t)(at - base) : 0;
    }
    return PcBridgeHostToAddress(at);
}

// CRunningScript (script.h:328): name 0x8, base 0x10, PC 0x14, locals 0x3C-0xC3
bool ScriptRead(void *host, const void *, uint32_t offset, int size, uint32_t *value)
{
    CRunningScript *script = (CRunningScript *)host;
    if (offset == 0x10 && size == 4)
    {
        *value = CodeAddress(script, script->BaseAddressOfThisScript);
        return true;
    }
    if (offset == 0x14 && size == 4)
    {
        *value = CodeAddress(script, script->PCPointer);
        return true;
    }
    return false;
}

void *ScriptResolve(void *host, const void *, uint32_t offset, uint32_t *length, bool write)
{
    CRunningScript *script = (CRunningScript *)host;
    UInt8 *field;
    uint32_t size;
    if (offset >= 0x08 && offset < 0x10 && !write)
    {
        field = (UInt8 *)script->ScriptName + (offset - 0x08);
        size = 0x10 - offset;
    }
    else if (offset >= 0x3C && offset < 0x3C + 4 * NUM_LOCAL_VARIABLES)
    {
        UInt8 *locals = script->IsThisAMissionScript ?
            (UInt8 *)CTheScripts::LocalVariablesForCurrentMission : (UInt8 *)script->Locals;
        field = locals + (offset - 0x3C);
        size = 0x3C + 4 * NUM_LOCAL_VARIABLES - offset;
    }
    else
        return NULL;
    if (*length > size)
        *length = size;
    return field;
}

// v1.0.1: 0A8C onto 0x14, the PC: a self-decrypting script (DBALL Z's DBALLZ.cs, XOR 0xFF) decrypts its own code into
// its buffer, then jumps there by writing its BaseIP (0x10, read the line before) into its PCPointer. The address is
// the script's own code address (CodeAddress's mapping), and it must land in the very script's buffer, the same bound
// ScriptJump keeps a GOTO in; anything else (another script's code, the game's ScriptSpace, a variable, a stray value)
// is refused, and the bridge logs the refused write once at its site. BaseAddressOfThisScript (0x10) stays read-only
bool ScriptWrite(void *host, const void *, uint32_t offset, int size, uint32_t value)
{
    CRunningScript *script = (CRunningScript *)host;
    if (offset != 0x14 || size != 4)
        return false;
    UInt8 *base = NULL;
    UInt32 codeSize = 0;
    if (!PortCleoScriptCode(script, &base, &codeSize) || !base || codeSize == 0)
        return false;
    uint32_t length = 1;
    UInt8 *target = (UInt8 *)PcBridgeResolve(value, &length, false);
    if (!target || target < base || target >= base + codeSize)
    {
        // the bridge reports the refused write itself once a site; this says why, the first few times
        static int told;
        if (told >= 8)
            return false;
        told++;
        char line[160];
        snprintf(line, sizeof(line), "[pcbridge] %.8s: PC write 0x%08X refused (not in the script's own code)",
                 script->ScriptName, (unsigned)value);
        PcBridgeLog(line);
        return false;
    }
    script->PCPointer = target;
    return true;
}

const PcbKind kScriptKind = {"CRunningScript", kPcScriptSize, ScriptValid, ScriptRead, ScriptWrite, ScriptResolve};

// ---- text ------------------------------------------------------------------

bool TextBlockValid(const void *host, uint32_t size)
{
    char *begin;
    UInt32 blockSize;
    return TheText.PortTextBlock((const char *)host, &begin, &blockSize) && begin == host && blockSize == size;
}

std::map<const char *, uint32_t> gCustomText;  // copies of the mods' text, by the pointer CText::Get gave

// CText::Get's answer as a script's pointer: into the GXT block itself (DYOM writes its text there), the error
// string, or a copy of a mod's text
uint32_t TextAddress(char *text)
{
    if (!text)
        return 0;
    char *begin;
    UInt32 size;
    if (TheText.PortTextBlock(text, &begin, &size))
    {
        uint32_t start = PcBridgeMap(begin, size, true, NULL, TextBlockValid);
        return start ? start + (uint32_t)(text - begin) : 0;
    }
    if (text == GxtErrorString)
        return PcBridgeMap(GxtErrorString, sizeof(GxtErrorString), true, NULL);
    uint32_t length = (uint32_t)strlen(text) + 1;
    std::map<const char *, uint32_t>::iterator it = gCustomText.find(text);
    uint32_t address = it != gCustomText.end() ? it->second : 0;
    uint32_t room = length;
    if (address && (!PcBridgeResolve(address, &room, true) || room < length))
    {
        PcBridgeFree(address);
        address = 0;
    }
    if (!address)
        address = PcBridgeAlloc(length < 256 ? 256 : length, NULL);
    if (!address)
        return 0;
    gCustomText[text] = address;
    room = length;
    char *copy = (char *)PcBridgeResolve(address, &room, true);
    if (copy)
        memcpy(copy, text, room);
    return address;
}

// ---- globals ---------------------------------------------------------------

// 0x8A5A80 CStreaming::ms_memoryAvailable (xrefs: MakeSpaceFor, Init2, ReadIniFile). memory512.cs writes 512 MB:
// the port keeps it at or under limit_adjuster.ini's StreamingMemory, or the game's own value without one
uint32_t gStreamingCeiling;

bool StreamingRead(uint32_t offset, int size, uint32_t *value)
{
    return ReadBytes(&CStreaming::ms_memoryAvailable, 4, offset, size, value);
}

bool StreamingWrite(uint32_t offset, int size, uint32_t value)
{
    if (offset != 0 || size != 4)
        return false;
    uint32_t ceiling = PortLimitStreamingMemory();
    if (!ceiling)
    {
        if (!gStreamingCeiling)
            gStreamingCeiling = CStreaming::ms_memoryAvailable;
        ceiling = gStreamingCeiling;
    }
    uint32_t wanted = value;
    if (wanted > ceiling)
        wanted = ceiling;
    if (wanted != value)
    {
        char line[160];
        snprintf(line, sizeof(line), "[pcbridge] streaming memory: %u MB asked, %u MB kept", value / (1024u * 1024u),
                 wanted / (1024u * 1024u));
        PcBridgeLog(line);
    }
    CStreaming::ms_memoryAvailable = wanted;
    return true;
}

// 0x969130 CCheat::m_aCheatsActive[92] (decompiling.md), 0x969110 m_CheatString[30] (AddToCheatString)
const uint32_t kCheatCount = 92;  // cheat.h:63

bool CheatsRead(uint32_t offset, int size, uint32_t *value)
{
    return ReadBytes(CCheat::PortCheatsActive(), kCheatCount, offset, size, value);
}

bool CheatsWrite(uint32_t offset, int size, uint32_t value)
{
    return WriteBytes(CCheat::PortCheatsActive(), kCheatCount, offset, size, value);
}

bool CheatStringRead(uint32_t offset, int size, uint32_t *value)
{
    return ReadBytes(CCheat::PortCheatString(), CHEAT_STRING_LEN, offset, size, value);
}

bool CheatStringWrite(uint32_t offset, int size, uint32_t value)
{
    return WriteBytes(CCheat::PortCheatString(), CHEAT_STRING_LEN, offset, size, value);
}

// 0x863984: the original's 0.008f, PHYSICAL_GRAVITY (Physical.h)
bool GravityRead(uint32_t offset, int size, uint32_t *value)
{
    return ReadBytes(&gPortPhysicalGravity, 4, offset, size, value);
}

bool GravityWrite(uint32_t offset, int size, uint32_t value)
{
    return WriteBytes(&gPortPhysicalGravity, 4, offset, size, value);
}

// 0xB74490 / 0xB74494 / 0xB7449C CPools::ms_pPedPool / ms_pVehiclePool / ms_pObjectPool (CPools::Initialise)
bool PedPoolRead(uint32_t offset, int size, uint32_t *value)
{
    if (offset != 0 || size != 4)
        return false;
    *value = PoolAddress(PCB_POOL_PED);
    return true;
}

bool VehiclePoolRead(uint32_t offset, int size, uint32_t *value)
{
    if (offset != 0 || size != 4)
        return false;
    *value = PoolAddress(PCB_POOL_VEHICLE);
    return true;
}

bool ObjectPoolRead(uint32_t offset, int size, uint32_t *value)
{
    if (offset != 0 || size != 4)
        return false;
    *value = PoolAddress(PCB_POOL_OBJECT);
    return true;
}

// 0xB7CB64 CTimer::ms_fTimeScale (CTimer::Initialise, GetIsSlowMotionActive)
bool TimeScaleRead(uint32_t offset, int size, uint32_t *value)
{
    return ReadBytes(&CTimer::ms_fTimeScale, 4, offset, size, value);
}

bool TimeScaleWrite(uint32_t offset, int size, uint32_t value)
{
    return WriteBytes(&CTimer::ms_fTimeScale, 4, offset, size, value);
}

// 0xB7CE84 CWorld::Players[0] (0xB7CD98) + 0xEC LastTimeBigGunFired (player.h:161; CAutomobile::TankControl)
bool BigGunRead(uint32_t offset, int size, uint32_t *value)
{
    return ReadBytes(&CWorld::Players[0].LastTimeBigGunFired, 4, offset, size, value);
}

bool BigGunWrite(uint32_t offset, int size, uint32_t value)
{
    return WriteBytes(&CWorld::Players[0].LastTimeBigGunFired, 4, offset, size, value);
}

// 0xBA68A7 FrontEndMenuManager (0xBA6748) + 0x15F m_field15f, the save slot (Frontend.h:492)
bool SaveSlotRead(uint32_t offset, int size, uint32_t *value)
{
    return ReadBytes(&FrontEndMenuManager.m_field15f, 1, offset, size, value);
}

// 0xBA6818 FrontEndMenuManager (0xBA6748) + 0xD0 m_ControlMethod (Frontend.h:468: 0 mouse+kb, 1 joypad)
bool ControlMethodRead(uint32_t offset, int size, uint32_t *value)
{
    return ReadBytes(&FrontEndMenuManager.m_ControlMethod, 1, offset, size, value);
}

// 0xB610E0: PC 1.0 US continuous millisecond timer (keeps ticking while paused; RZL hold-repeat & splash timers)
bool ContinuousClockRead(uint32_t offset, int size, uint32_t *value)
{
    uint32_t ms = win32_virtual::TickMillis(PortNanoseconds());
    return ReadBytes(&ms, 4, offset, size, value);
}

// 0xB7CEE4..0xB7CEEB CWorld::Players[0] + 0x14C..0x153 (player.h:185-192):
// DoesNotGetTired, FastReload, FireProof, MaxHealth, MaxArmour, bGetOutOfJailFree, bFreeHealthCare, bCanDoDriveBy
bool PlayerAbilitiesRead(uint32_t offset, int size, uint32_t *value)
{
    if (size <= 0 || offset + (uint32_t)size > 8u)
        return false;
    CPlayerInfo &p = CWorld::Players[0];
    uint8_t packed[8] = {
        (uint8_t)(p.DoesNotGetTired ? 1 : 0),
        (uint8_t)(p.FastReload ? 1 : 0),
        (uint8_t)(p.FireProof ? 1 : 0),
        p.MaxHealth,
        p.MaxArmour,
        (uint8_t)(p.bGetOutOfJailFree ? 1 : 0),
        (uint8_t)(p.bFreeHealthCare ? 1 : 0),
        (uint8_t)(p.bCanDoDriveBy ? 1 : 0),
    };
    return ReadBytes(packed, 8, offset, size, value);
}

bool PlayerAbilitiesWrite(uint32_t offset, int size, uint32_t value)
{
    if (size <= 0 || offset + (uint32_t)size > 8u)
        return false;
    CPlayerInfo &p = CWorld::Players[0];
    uint8_t packed[8] = {
        (uint8_t)(p.DoesNotGetTired ? 1 : 0),
        (uint8_t)(p.FastReload ? 1 : 0),
        (uint8_t)(p.FireProof ? 1 : 0),
        p.MaxHealth,
        p.MaxArmour,
        (uint8_t)(p.bGetOutOfJailFree ? 1 : 0),
        (uint8_t)(p.bFreeHealthCare ? 1 : 0),
        (uint8_t)(p.bCanDoDriveBy ? 1 : 0),
    };
    if (!WriteBytes(packed, 8, offset, size, value))
        return false;
    p.DoesNotGetTired = packed[0] != 0;
    p.FastReload = packed[1] != 0;
    p.FireProof = packed[2] != 0;
    p.MaxHealth = packed[3];
    p.MaxArmour = packed[4];
    p.bGetOutOfJailFree = packed[5] != 0;
    p.bFreeHealthCare = packed[6] != 0;
    p.bCanDoDriveBy = packed[7] != 0;
    return true;
}

// 0xC8AAB8 aWeaponInfo[NUM_WEAPON_INFOS] (WeaponInfo.cpp:11, stride 0x70 bytes; RZL weapon mods/backup)
bool WeaponInfoRead(uint32_t offset, int size, uint32_t *value)
{
    uint32_t slot = offset / pc_weapon_info::kPcStride;
    uint32_t fieldOff = offset % pc_weapon_info::kPcStride;
    if (slot >= (uint32_t)NUM_WEAPON_INFOS || fieldOff + (uint32_t)size > pc_weapon_info::kPcStride)
        return false;
    return pc_weapon_info::AccessEntry(aWeaponInfo[slot], fieldOff, size, false, value);
}

bool WeaponInfoWrite(uint32_t offset, int size, uint32_t value)
{
    uint32_t slot = offset / pc_weapon_info::kPcStride;
    uint32_t fieldOff = offset % pc_weapon_info::kPcStride;
    if (slot >= (uint32_t)NUM_WEAPON_INFOS || fieldOff + (uint32_t)size > pc_weapon_info::kPcStride)
        return false;
    return pc_weapon_info::AccessEntry(aWeaponInfo[slot], fieldOff, size, true, &value);
}

// 0x400088 PE FileHeader.TimeDateStamp LSB (0xCA on 1.0 US, matching kVersionBytes)
const UInt8 kVersionPeStampLsb = 0xCA;
bool PeVersionStampRead(uint32_t offset, int size, uint32_t *value)
{
    return ReadBytes(&kVersionPeStampLsb, 1, offset, size, value);
}

// 0x8D44F8 TrainConfigs[16][16] (Train.cpp; CTrain::CreateMissionTrain)
bool TrainsRead(uint32_t offset, int size, uint32_t *value)
{
    Int32 count;
    Int32 *table = PortTrainConfigs(&count);
    return ReadBytes(table, (uint32_t)count * 4, offset, size, value);
}

bool TrainsWrite(uint32_t offset, int size, uint32_t value)
{
    Int32 count;
    Int32 *table = PortTrainConfigs(&count);
    return WriteBytes(table, (uint32_t)count * 4, offset, size, value);
}

// 0xA49960 CTheScripts::ScriptSpace (PC_SCRIPT_SPACE)
bool ScriptSpaceRead(uint32_t offset, int size, uint32_t *value)
{
    return ReadBytes(CTheScripts::ScriptSpace, sizeof(CTheScripts::ScriptSpace), offset, size, value);
}

bool ScriptSpaceWrite(uint32_t offset, int size, uint32_t value)
{
    return WriteBytes(CTheScripts::ScriptSpace, sizeof(CTheScripts::ScriptSpace), offset, size, value);
}

// v1.0.1: 0xB7CD68 CWorld::pIgnoreEntity (World.h). The exe: CWorld's statics are zeroed with it at 0x5631D1 and
// 0x56320A (0xB7CD6C..6E the bIncludeDeadPeds, CarTyres, Bikers bytes after it), and the sector line tests skip the
// entity there (`cmp 0xb7cd68, %esi; je`, 0x5632E9, 0x5649A6, 0x566FFA). DBALL Z's GOKU_K*.GOKU set it to the player
// before a ProcessLineOfSight and back to 0. Only 4-byte accesses: 0 or a live ped, vehicle or object's slot address
bool IgnoreEntityRead(uint32_t offset, int size, uint32_t *value)
{
    if (offset != 0 || size != 4)
        return false;
    CEntity *entity = CWorld::pIgnoreEntity;
    *value = InPool(entity) ? EntityAddress(entity) : 0;
    return true;
}

CEntity *PoolEntity(uint32_t address)
{
    void *host = PcBridgePoolObject(address, PCB_POOL_PED);
    if (!host)
        host = PcBridgePoolObject(address, PCB_POOL_VEHICLE);
    if (!host)
        host = PcBridgePoolObject(address, PCB_POOL_OBJECT);
    return InPool((CEntity *)host) ? (CEntity *)host : NULL;
}

bool IgnoreEntityWrite(uint32_t offset, int size, uint32_t value)
{
    if (offset != 0 || size != 4)
        return false;
    if (value == 0)
    {
        CWorld::pIgnoreEntity = NULL;
        return true;
    }
    CEntity *entity = PoolEntity(value);
    if (!entity)
        return false;
    CWorld::pIgnoreEntity = entity;
    return true;
}

// v1.0.1: 0x5E91CE, 7 bytes of CPed::ProcessControl: `mov dword [esi+0x4C], 0x3E800000` (C7 46 4C 00 00 80 3E,
// read from the 1.0 US exe), Ped.cpp's `m_vecMoveSpeed.z = 0.25f` for a player who isn't standing. DBALL Z's
// GOKU_FLY.GOKU / VEG_FLY.GOKU NOP the 7 bytes (0x90 each) to fly up faster and write them back. The bytes are kept
// here; the cap is off while all 7 are 0x90 (PortPlayerZSpeedCapRemoved, Ped.cpp), on for anything else
UInt8 gZCapBytes[7] = {0xC7, 0x46, 0x4C, 0x00, 0x00, 0x80, 0x3E};
bool gZCapRemoved;

bool ZCapRead(uint32_t offset, int size, uint32_t *value)
{
    return ReadBytes(gZCapBytes, 7, offset, size, value);
}

bool ZCapWrite(uint32_t offset, int size, uint32_t value)
{
    if (!WriteBytes(gZCapBytes, 7, offset, size, value))
        return false;
    bool removed = true;
    for (int i = 0; i < 7; i++)
        removed = removed && gZCapBytes[i] == 0x90;
    if (removed != gZCapRemoved)
    {
        char line[128];
        snprintf(line, sizeof(line), "[pcbridge] 0x5E91CE: the player's 0.25 climb speed cap %s",
                 removed ? "removed (NOPs)" : "restored");
        PcBridgeLog(line);
    }
    gZCapRemoved = removed;
    return true;
}

// 0xA9B0C8 CModelInfo::ms_modelInfoPtrs[NUM_MODEL_INFOS] (verified in 1.0 US exe xrefs 0x62D, 0x31A7)
bool ModelInfoPtrsRead(uint32_t offset, int size, uint32_t *value)
{
    if (size != 4 || (offset & 3) != 0)
        return false;
    int32 index = (int32)(offset / 4);
    if (index < 0 || index >= NUM_MODEL_INFOS)
        return false;
    CBaseModelInfo *mi = CModelInfo::GetModelInfo(index);
    *value = mi ? PcBridgeProxy(kModelInfo, mi, NULL) : 0;
    return true;
}

// 0x96F854 ThePaths.pNodes[72] & 0x96F974 ThePaths.pLinks[72] (verified in 1.0 US exe xrefs 0x1ADD1, 0x1AE0A)
bool PathNodesPtrRead(uint32_t offset, int size, uint32_t *value)
{
    if (size != 4 || (offset & 3) != 0)
        return false;
    int region = (int)(offset / 4);
    if (region < 0 || region >= NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS)
        return false;
    *value = ThePaths.pNodes[region] ? PcBridgeProxy(kPathNodes, (void *)(intptr_t)(region + 1), NULL) : 0;
    return true;
}

bool PathLinksPtrRead(uint32_t offset, int size, uint32_t *value)
{
    if (size != 4 || (offset & 3) != 0)
        return false;
    int region = (int)(offset / 4);
    if (region < 0 || region >= NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS)
        return false;
    *value = ThePaths.pLinks[region] ? PcBridgeProxy(kPathLinks, (void *)(intptr_t)(region + 1), NULL) : 0;
    return true;
}

// CLEO's version probes: the 1.0 US exe's bytes there (0x82457C reads 0x94BF on 1.0 US)
const UInt8 kVersionBytes[4][4] = {
    {0xBF, 0x94, 0x00, 0x00},  // 0x82457C
    {0xAC, 0xC9, 0x00, 0x83},  // 0x8245BC
    {0x3D, 0xC0, 0x2E, 0x8E},  // 0x8252FC
    {0x7D, 0x08, 0x68, 0x90},  // 0x82533C
};

bool Version0Read(uint32_t offset, int size, uint32_t *value) { return ReadBytes(kVersionBytes[0], 4, offset, size, value); }
bool Version1Read(uint32_t offset, int size, uint32_t *value) { return ReadBytes(kVersionBytes[1], 4, offset, size, value); }
bool Version2Read(uint32_t offset, int size, uint32_t *value) { return ReadBytes(kVersionBytes[2], 4, offset, size, value); }
bool Version3Read(uint32_t offset, int size, uint32_t *value) { return ReadBytes(kVersionBytes[3], 4, offset, size, value); }

// ---- functions -------------------------------------------------------------

// 0x588BE0 CHud::SetHelpMessage(const char *, bool, bool, bool) (hud.h:249)
bool CallSetHelpMessage(uint32_t, const uint32_t *args, int, uint32_t *)
{
    char text[400];
    if (!PcBridgeReadString(args[0], text, sizeof(text)))
        return false;
    CHud::SetHelpMessage(text, args[1] != 0, args[2] != 0, args[3] != 0);
    return true;
}

// 0x6A0050 CText::Get(const char *), this 0xC1B340 TheText (text.h:122)
bool CallTextGet(uint32_t, const uint32_t *args, int, uint32_t *result)
{
    char key[16];
    if (!PcBridgeReadString(args[0], key, sizeof(key)))
        return false;
    *result = TextAddress(TheText.Get(key));
    return true;
}

// 0x718600 AsciiToGxtChar(const char *, char *) (font.h:242): writes strlen + 1 bytes, cut to the room there
bool CallAsciiToGxtChar(uint32_t, const uint32_t *args, int, uint32_t *)
{
    char source[1024];
    if (!PcBridgeReadString(args[0], source, sizeof(source)))
        return false;
    char converted[1024];
    AsciiToGxtChar(source, converted);
    uint32_t length = (uint32_t)strlen(converted) + 1;
    uint32_t room = length;
    char *destination = (char *)PcBridgeResolve(args[1], &room, true);
    if (!destination || room == 0)
        return false;
    if (room < length)
    {
        char line[160];
        snprintf(line, sizeof(line), "[pcbridge] AsciiToGxtChar: %u bytes cut to %u at 0x%08X", (unsigned)length,
                 (unsigned)room, (unsigned)args[1]);
        PcBridgeLog(line);
        converted[room - 1] = 0;
        length = room;
    }
    memcpy(destination, converted, length);
    return true;
}

// 0x734A40 GetAnimHierarchyFromSkinClump(RpClump *) (handy.h:21)
bool CallGetAnimHierarchy(uint32_t, const uint32_t *args, int, uint32_t *result)
{
    const void *owner = NULL;
    RpClump *clump = (RpClump *)PcBridgeProxyObject(args[0], kClump, &owner);
    if (!clump)
        return false;
    *result = PcBridgeProxy(kHierarchy, GetAnimHierarchyFromSkinClump(clump), owner);
    return true;
}

// 0x7C51A0 RpHAnimIDGetIndex(RpHAnimHierarchy *, RwInt32)
bool CallAnimIdIndex(uint32_t, const uint32_t *args, int, uint32_t *result)
{
    RpHAnimHierarchy *hierarchy = (RpHAnimHierarchy *)PcBridgeProxyObject(args[0], kHierarchy);
    if (!hierarchy)
        return false;
    *result = (uint32_t)RpHAnimIDGetIndex(hierarchy, (RwInt32)args[1]);
    return true;
}

// 0x7C5120 RpHAnimHierarchyGetMatrixArray(RpHAnimHierarchy *)
bool CallMatrixArray(uint32_t, const uint32_t *args, int, uint32_t *result)
{
    const void *owner = NULL;
    RpHAnimHierarchy *hierarchy = (RpHAnimHierarchy *)PcBridgeProxyObject(args[0], kHierarchy, &owner);
    if (!hierarchy)
        return false;
    *result = PcBridgeProxy(kMatrices, RpHAnimHierarchyGetMatrixArray(hierarchy), owner);
    return true;
}

// a CVector at a script's address (12 bytes there)
bool ReadVector(uint32_t address, CVector *out)
{
    uint32_t length = 12;
    const float *at = (const float *)PcBridgeResolve(address, &length, false);
    if (!at || length < 12)
        return false;
    memcpy(out, at, 12);
    return true;
}

bool WriteVector(uint32_t address, const CVector &value)
{
    uint32_t length = 12;
    void *at = PcBridgeResolve(address, &length, true);
    if (!at || length < 12)
        return false;
    memcpy(at, &value, 12);
    return true;
}

// a bool argument: the low byte of its dword, as the PC's callees read it
bool ArgBool(uint32_t arg)
{
    return (arg & 0xFF) != 0;
}

// the PC's CColPoint is 0x2C bytes with the host's layout (CVector, pad, CVector, pad, two 3-byte ColData, depth; no
// pointers), so it is copied whole
typedef char kColPointIsPcSized[sizeof(CColPoint) == 0x2C ? 1 : -1];

// v1.0.1: 0x56BA00 CWorld::ProcessLineOfSight(const CVector &, const CVector &, CColPoint &, CEntity *&, bool x8)
// (World.h:163), cdecl, 12 arguments (DBALL Z's GOKU*.GOKU: `0AA7 0x56BA00 12 pop 12`; the exe's 0x56BB80 `ret`).
// The colpoint is written only on a hit, the entity always (NULL first, as the original), as its slot address (0 for
// a building, which scripts can't reach)
bool CallProcessLineOfSight(uint32_t, const uint32_t *args, int, uint32_t *result)
{
    CVector start, end;
    if (!ReadVector(args[0], &start) || !ReadVector(args[1], &end))
        return false;
    uint32_t colLength = sizeof(CColPoint), entityLength = 4;
    void *colAt = PcBridgeResolve(args[2], &colLength, true);
    void *entityAt = PcBridgeResolve(args[3], &entityLength, true);
    if (!colAt || colLength < sizeof(CColPoint) || !entityAt || entityLength < 4)
        return false;
    CColPoint colPoint;
    memcpy(&colPoint, colAt, sizeof(CColPoint));
    CEntity *hit = NULL;
    bool found = CWorld::ProcessLineOfSight(start, end, colPoint, hit, ArgBool(args[4]), ArgBool(args[5]),
                                            ArgBool(args[6]), ArgBool(args[7]), ArgBool(args[8]), ArgBool(args[9]),
                                            ArgBool(args[10]), ArgBool(args[11]));
    if (found)
        memcpy(colAt, &colPoint, sizeof(CColPoint));
    uint32_t hitAddress = found && InPool(hit) ? EntityAddress(hit) : 0;
    memcpy(entityAt, &hitAddress, 4);
    *result = found ? 1 : 0;
    return true;
}

// v1.0.1: 0x5E4280 CPed::GetBonePosition(RwV3d &, uint32 boneTag, bool bCalledFromCamera) (Ped.h:571), thiscall on
// any ped (`0AA6 0x5E4280 this 0@ 3 pop 0`; the exe's `ret 0xc`). Refused for a ped not in the pool, with no clump,
// a bone tag past aStdBonePosisions[303] or one the hierarchy hasn't (the original would index matrix -1)
bool CallGetBonePosition(uint32_t thisAddress, const uint32_t *args, int, uint32_t *)
{
    CPed *ped = (CPed *)PcBridgePoolObject(thisAddress, PCB_POOL_PED);
    if (!ped || !InPool(ped) || !ClumpOf(ped) || args[1] >= 303)
        return false;
    RpHAnimHierarchy *hierarchy = HierarchyOf(ped);
    if (hierarchy && RpHAnimIDGetIndex(hierarchy, (RwInt32)args[1]) < 0)
        return false;
    uint32_t length = 12;
    if (!PcBridgeResolve(args[0], &length, true) || length < 12)
        return false;
    RwV3d position;
    ped->GetBonePosition(position, args[1], ArgBool(args[2]));
    return WriteVector(args[0], *(CVector *)&position);
}

// v1.0.1: 0x514970 CCamera::Find3rdPersonCamTargetVector(float, CVector, CVector &, CVector &) (Camera.h:879),
// thiscall on TheCamera 0xB6F028 (the exe's callers: `mov $0xb6f028, %ecx` at 0x60B6FE, 0x61F068, ...; `ret 0x18`,
// six dwords: the range, the muzzle by value, the two out vectors). GOKU.GOKU's, once its FYP layer is off
// (`0AA6 0x514970 this 0xB6F028 6 pop 0`, twice)
bool CallFind3rdPersonCamTargetVector(uint32_t, const uint32_t *args, int, uint32_t *result)
{
    CVector muzzle(LoadFloat(args[1]), LoadFloat(args[2]), LoadFloat(args[3]));
    uint32_t a = 12, b = 12;
    if (!PcBridgeResolve(args[4], &a, true) || a < 12 || !PcBridgeResolve(args[5], &b, true) || b < 12)
        return false;
    CVector source, target;
    bool ok = TheCamera.Find3rdPersonCamTargetVector(LoadFloat(args[0]), muzzle, source, target);
    *result = ok ? 1 : 0;
    return WriteVector(args[4], source) && WriteVector(args[5], target);
}

// v1.0.3 (v52): 0x6D1080 CVehicle::GetVehicleAppearance() const (Vehicle.cpp:1009; verified at 0x6D1080 in 1.0 US exe),
// thiscall on any live CVehicle (`0AA8 0x6D1080 struct veh 0 pop 0 res`; returns APR_CAR=1, APR_BIKE=2, ...).
bool CallGetVehicleAppearance(uint32_t thisAddress, const uint32_t *, int, uint32_t *result)
{
    CVehicle *vehicle = (CVehicle *)PcBridgePoolObject(thisAddress, PCB_POOL_VEHICLE);
    if (!vehicle || !InPool(vehicle) || !vehicle->pHandling)
        return false;
    *result = (uint32_t)vehicle->GetVehicleAppearance();
    return true;
}

// v1.0.3 (v52): 0x6FC580 CCoronas::RegisterCorona(..., UInt8 CoronaType, ...) (Coronas.h:185; verified at 0x6FC580
// in 1.0 US exe), cdecl, 21 arguments (`0AA5 0x6FC580 21 pop 21 ...`, used by turn_indicators2.1.cs).
bool CallRegisterCorona(uint32_t, const uint32_t *args, int, uint32_t *)
{
    CEntity *attached = NULL;
    if (args[1] != 0)
    {
        attached = PoolEntity(args[1]);
        if (!attached)
            return false;
    }
    CVector pos;
    if (!ReadVector(args[6], &pos))
        return false;
    float size = LoadFloat(args[7]);
    float range = LoadFloat(args[8]);
    float normalAngle = LoadFloat(args[14]);
    float pull = LoadFloat(args[16]);
    float fadeSpeed = LoadFloat(args[18]);
    if (!IsFiniteFloat(pos.x) || !IsFiniteFloat(pos.y) || !IsFiniteFloat(pos.z) || !IsFiniteFloat(size) ||
        !IsFiniteFloat(range) || !IsFiniteFloat(normalAngle) || !IsFiniteFloat(pull) || !IsFiniteFloat(fadeSpeed))
        return false;
    UInt8 coronaType = (UInt8)(args[9] & 0xFF);
    if (coronaType >= CCoronas::CORONATYPE_NONE)
        coronaType = CCoronas::CORONATYPE_SHINYSTAR;
    CCoronas::RegisterCorona((u_native)args[0], attached, (UInt8)(args[2] & 0xFF), (UInt8)(args[3] & 0xFF),
                             (UInt8)(args[4] & 0xFF), (UInt8)(args[5] & 0xFF), pos, size, range, coronaType,
                             (UInt8)(args[10] & 0xFF), (UInt8)(args[11] & 0xFF), (UInt8)(args[12] & 0xFF),
                             (UInt8)(args[13] & 0xFF), normalAngle, ArgBool(args[15]), pull, ArgBool(args[17]),
                             fadeSpeed, ArgBool(args[19]), ArgBool(args[20]));
    return true;
}

PcbGlobal MakeGlobal(uint32_t address, uint32_t size, const char *name, bool (*read)(uint32_t, int, uint32_t *),
                     bool (*write)(uint32_t, int, uint32_t))
{
    PcbGlobal global = {address, size, name, read, write};
    return global;
}

void AddGlobal(uint32_t address, uint32_t size, const char *name, bool (*read)(uint32_t, int, uint32_t *),
               bool (*write)(uint32_t, int, uint32_t))
{
    PcbGlobal global = MakeGlobal(address, size, name, read, write);
    PcBridgeAddGlobal(&global);
}

// ---- v1.1.0 (56) P02: the PC's keyboard states and the virtual user32.dll (pc_keyboard_mirror.h, win32_virtual.h)

// CKeyboardState is 312 int16 here as on the PC (no padding), so the engine's own fields are the PC's offsets
typedef char KeyboardStateIsThePcs[sizeof(CKeyboardState) == pc_keyboard::kSize ? 1 : -1];

int16_t *KeyFields(CKeyboardState &state)
{
    return (int16_t *)&state;
}

bool VirtualDown(int vk, void *)
{
    if (PortPoolButtonForKey(vk) >= 0 && PortPoolControlsActive()) return false;
    return PortCleoIsVirtualKeyDown(vk) != 0;
}

bool VirtualWasDown(int vk, void *)
{
    if (PortPoolButtonForKey(vk) >= 0 && PortPoolControlsActive()) return false;
    return PortCleoWasVirtualKeyDown(vk) != 0;
}

bool CallerDown(int vk, void *)
{
    if (PortPoolButtonForKey(vk) >= 0 && PortPoolControlsActive()) return false;
    return PortCleoIsVirtualKeyDownForCaller(vk) != 0;
}

bool TempKeysRead(uint32_t offset, int size, uint32_t *value)
{
    return pc_keyboard::Read(KeyFields(CPad::TempKeyState), VirtualDown, NULL, offset, size, value);
}

bool OldKeysRead(uint32_t offset, int size, uint32_t *value)
{
    return pc_keyboard::Read(KeyFields(CPad::OldKeyState), VirtualWasDown, NULL, offset, size, value);
}

bool NewKeysRead(uint32_t offset, int size, uint32_t *value)
{
    return pc_keyboard::Read(KeyFields(CPad::NewKeyState), VirtualDown, NULL, offset, size, value);
}

bool TempKeysWrite(uint32_t offset, int size, uint32_t value)
{
    return pc_keyboard::Write(KeyFields(CPad::TempKeyState), offset, size, value);
}

bool OldKeysWrite(uint32_t offset, int size, uint32_t value)
{
    return pc_keyboard::Write(KeyFields(CPad::OldKeyState), offset, size, value);
}

bool NewKeysWrite(uint32_t offset, int size, uint32_t value)
{
    return pc_keyboard::Write(KeyFields(CPad::NewKeyState), offset, size, value);
}

bool CallLoaderVersion(uint32_t, const uint32_t *args, int count, uint32_t *result)
{
    *result = 0;
    if (count != 3) return false;
    uint8_t *out[3];
    for (int i = 0; i < 3; ++i) {
        uint32_t length = 1;
        out[i] = (uint8_t *)PcBridgeResolve(args[i], &length, true);
        if (!out[i] || length != 1) return false;
    }
    return win32_virtual::LoaderVersion(out[0], out[1], out[2]);
}

bool CallCleoVersion(uint32_t, const uint32_t *, int count, uint32_t *result)
{
    if (count || !result) return false;
    *result = win32_virtual::kScriptAbi;
    return true;
}

bool CallTickCount(uint32_t, const uint32_t *, int count, uint32_t *result)
{
    if (count || !result) return false;
    *result = win32_virtual::TickMillis(PortNanoseconds());
    return true;
}

bool CallGetAsyncKeyState(uint32_t, const uint32_t *args, int count, uint32_t *result)
{
    if (count != 1)
        return false;
    *result = win32_virtual::KeyState(CallerDown(win32_virtual::KeyOf(args[0]), NULL));
    return true;
}

bool CallGetKeyState(uint32_t, const uint32_t *args, int count, uint32_t *result)
{
    if (count != 1)
        return false;
    *result = win32_virtual::KeyState(CallerDown(win32_virtual::KeyOf(args[0]), NULL));
    return true;
}

bool CallGetKeyboardState(uint32_t, const uint32_t *args, int count, uint32_t *result)
{
    *result = 0;  // FALSE
    if (count != 1)
        return false;
    uint32_t room = (uint32_t)win32_virtual::kKeyboardStateBytes;
    uint8_t *out = (uint8_t *)PcBridgeResolve(args[0], &room, true);
    if (!out || room < (uint32_t)win32_virtual::kKeyboardStateBytes)
        return true;
    win32_virtual::FillKeyboardState(out, CallerDown, NULL);
    *result = 1;  // TRUE
    return true;
}

bool gRegistered;

}  // namespace

void PortPcBridgeInitialise()
{
    if (gRegistered)
        return;
    gRegistered = true;

    kPed = PcBridgeAddKind(&kPedKind);
    kVehicle = PcBridgeAddKind(&kVehicleKind);
    kObject = PcBridgeAddKind(&kObjectKind);
    kScript = PcBridgeAddKind(&kScriptKind);
    kPool = PcBridgeAddKind(&kPoolKind);
    kPoolFlags = PcBridgeAddKind(&kPoolFlagsKind);
    kClump = PcBridgeAddKind(&kClumpKind);
    kHierarchy = PcBridgeAddKind(&kHierarchyKind);
    kMatrices = PcBridgeAddKind(&kMatricesKind);
    kFrame = PcBridgeAddKind(&kFrameKind);
    kModelInfo = PcBridgeAddKind(&kModelInfoKind);
    kVehicleStruct = PcBridgeAddKind(&kVehicleStructKind);
    kPathNodes = PcBridgeAddKind(&kPathNodesKind);
    kPathLinks = PcBridgeAddKind(&kPathLinksKind);

    gPedPool.kind = kPed;
    gVehiclePool.kind = kVehicle;
    gObjectPool.kind = kObject;
    PcBridgeSetPool(PCB_POOL_PED, &gPedPool);
    PcBridgeSetPool(PCB_POOL_VEHICLE, &gVehiclePool);
    PcBridgeSetPool(PCB_POOL_OBJECT, &gObjectPool);

    PcBridgeMapScriptSpace(CTheScripts::ScriptSpace, sizeof(CTheScripts::ScriptSpace));

    AddGlobal(0x8A5A80, 4, "CStreaming::ms_memoryAvailable", StreamingRead, StreamingWrite);
    AddGlobal(0x969110, CHEAT_STRING_LEN, "CCheat::m_CheatString", CheatStringRead, CheatStringWrite);
    AddGlobal(0x969130, kCheatCount, "CCheat::m_aCheatsActive", CheatsRead, CheatsWrite);
    AddGlobal(0x863984, 4, "PHYSICAL_GRAVITY", GravityRead, GravityWrite);
    AddGlobal(0xB74490, 4, "CPools::ms_pPedPool", PedPoolRead, NULL);
    AddGlobal(0xB74494, 4, "CPools::ms_pVehiclePool", VehiclePoolRead, NULL);
    AddGlobal(0xB7449C, 4, "CPools::ms_pObjectPool", ObjectPoolRead, NULL);
    AddGlobal(0xB7CB64, 4, "CTimer::ms_fTimeScale", TimeScaleRead, TimeScaleWrite);
    AddGlobal(0xB7CE84, 4, "CWorld::Players[0].LastTimeBigGunFired", BigGunRead, BigGunWrite);
    AddGlobal(0xB7CEE4, 8, "CWorld::Players[0].AbilitiesAndCaps", PlayerAbilitiesRead, PlayerAbilitiesWrite);
    AddGlobal(0xB610E0, 4, "gContinuousClockMs", ContinuousClockRead, NULL);
    AddGlobal(0xBA6818, 1, "FrontEndMenuManager.m_ControlMethod", ControlMethodRead, NULL);
    AddGlobal(0xBA68A7, 1, "FrontEndMenuManager.m_field15f", SaveSlotRead, NULL);
    AddGlobal(pc_weapon_info::kPcBase, (uint32_t)NUM_WEAPON_INFOS * pc_weapon_info::kPcStride, "aWeaponInfo",
              WeaponInfoRead, WeaponInfoWrite);
    AddGlobal(0x400088, 1, "PE TimeDateStamp LSB (1.0 US)", PeVersionStampRead, NULL);
    {
        Int32 count;
        PortTrainConfigs(&count);
        AddGlobal(0x8D44F8, (uint32_t)count * 4, "TrainConfigs", TrainsRead, TrainsWrite);
    }
    AddGlobal(0xA49960, sizeof(CTheScripts::ScriptSpace), "CTheScripts::ScriptSpace", ScriptSpaceRead,
              ScriptSpaceWrite);
    AddGlobal(0xB7CD68, 4, "CWorld::pIgnoreEntity", IgnoreEntityRead, IgnoreEntityWrite);
    AddGlobal(0xA9B0C8, (uint32_t)NUM_MODEL_INFOS * 4, "CModelInfo::ms_modelInfoPtrs", ModelInfoPtrsRead, NULL);
    AddGlobal(0x96F854, (uint32_t)(NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS) * 4, "CPathFind::pNodes",
              PathNodesPtrRead, NULL);
    AddGlobal(0x96F974, (uint32_t)(NUM_PATH_MAP_AREAS + NUM_PATH_INTERIOR_AREAS) * 4, "CPathFind::pLinks",
              PathLinksPtrRead, NULL);
    AddGlobal(0x5E91CE, 7, "CPed::ProcessControl's climb speed cap (code)", ZCapRead, ZCapWrite);
    AddGlobal(0x82457C, 4, "version probe (1.0 US)", Version0Read, NULL);
    AddGlobal(0x8245BC, 4, "version probe", Version1Read, NULL);
    AddGlobal(0x8252FC, 4, "version probe", Version2Read, NULL);
    AddGlobal(0x82533C, 4, "version probe", Version3Read, NULL);

    PcBridgeAddNative(0x588BE0, false, 0, 4, CallSetHelpMessage, "CHud::SetHelpMessage");
    PcBridgeAddNative(0x6A0050, true, 0xC1B340, 1, CallTextGet, "CText::Get");
    PcBridgeAddNative(0x718600, false, 0, 2, CallAsciiToGxtChar, "AsciiToGxtChar");
    PcBridgeAddNative(0x734A40, false, 0, 1, CallGetAnimHierarchy, "GetAnimHierarchyFromSkinClump");
    PcBridgeAddNative(0x7C51A0, false, 0, 2, CallAnimIdIndex, "RpHAnimIDGetIndex");
    PcBridgeAddNative(0x7C5120, false, 0, 1, CallMatrixArray, "RpHAnimHierarchyGetMatrixArray");
    PcBridgeAddNative(0x56BA00, false, 0, 12, CallProcessLineOfSight, "CWorld::ProcessLineOfSight");
    PcBridgeAddNative(0x5E4280, true, PCB_ANY_THIS, 3, CallGetBonePosition, "CPed::GetBonePosition");
    PcBridgeAddNative(0x514970, true, 0xB6F028, 6, CallFind3rdPersonCamTargetVector,
                      "CCamera::Find3rdPersonCamTargetVector");
    PcBridgeAddNative(0x6D1080, true, PCB_ANY_THIS, 0, CallGetVehicleAppearance, "CVehicle::GetVehicleAppearance");
    PcBridgeAddNative(0x6FC580, false, 0, 21, CallRegisterCorona, "CCoronas::RegisterCorona");

    // v1.1.0 (56) P02
    AddGlobal(pc_keyboard::kTempAddress, pc_keyboard::kSize, "CPad::TempKeyState", TempKeysRead, TempKeysWrite);
    AddGlobal(pc_keyboard::kOldAddress, pc_keyboard::kSize, "CPad::OldKeyState", OldKeysRead, OldKeysWrite);
    AddGlobal(pc_keyboard::kNewAddress, pc_keyboard::kSize, "CPad::NewKeyState", NewKeysRead, NewKeysWrite);
    PcBridgeAddNative(win32_virtual::kLoaderVersion, false, 0, 3, CallLoaderVersion, "modloader!GetLoaderVersion");
    PcBridgeAddStdcallNative(win32_virtual::kCleoVersion, 0, CallCleoVersion, "CLEO!_CLEO_GetVersion@0");
    PcBridgeAddStdcallNative(win32_virtual::kTickCount, 0, CallTickCount, "kernel32!GetTickCount");
    PcBridgeAddStdcallNative(win32_virtual::kGetAsyncKeyState, 1, CallGetAsyncKeyState, "user32!GetAsyncKeyState");
    PcBridgeAddStdcallNative(win32_virtual::kGetKeyState, 1, CallGetKeyState, "user32!GetKeyState");
    PcBridgeAddStdcallNative(win32_virtual::kGetKeyboardState, 1, CallGetKeyboardState, "user32!GetKeyboardState");
}

// v1.0.1: Ped.cpp's player climb cap, off while a script has 0x5E91CE NOPed (ZCapWrite)
bool PortPlayerZSpeedCapRemoved()
{
    return gZCapRemoved;
}

uint32_t PortPcBridgePedAddress(int handle)
{
    return EntityAddress(CPools::GetPed(handle));
}

uint32_t PortPcBridgeVehicleAddress(int handle)
{
    return EntityAddress(CPools::GetVehicle(handle));
}

uint32_t PortPcBridgeObjectAddress(int handle)
{
    return EntityAddress(CPools::GetObject(handle));
}

uint32_t PortPcBridgeScriptAddress(CRunningScript *script)
{
    return PcBridgeProxy(kScript, script, NULL);
}

uint32_t PortPcBridgeCodeAddress(CRunningScript *script, UInt8 *at)
{
    return CodeAddress(script, at);
}

uint32_t PortPcBridgeVariableAddress(CRunningScript *script, void *variable)
{
    uint32_t address = PcBridgeHostToAddress(variable);
    if (address)
        return address;
    UInt8 *at = (UInt8 *)variable;
    // the mission's locals, or the script's own
    UInt8 *mission = (UInt8 *)CTheScripts::LocalVariablesForCurrentMission;
    if (at >= mission && at < mission + sizeof(CTheScripts::LocalVariablesForCurrentMission))
    {
        uint32_t start = PcBridgeMap(mission, sizeof(CTheScripts::LocalVariablesForCurrentMission), true, NULL);
        return start ? start + (uint32_t)(at - mission) : 0;
    }
    UInt8 *locals = (UInt8 *)script->Locals;
    if (at >= locals && at < locals + sizeof(script->Locals))
    {
        uint32_t start = PcBridgeMap(locals, sizeof(script->Locals), true, script);
        return start ? start + (uint32_t)(at - locals) : 0;
    }
    return 0;
}

uint32_t PortPcBridgeTextAddress(char *text)
{
    return TextAddress(text);
}

void PortPcBridgeReset()
{
    gCustomText.clear();
    PcBridgeResetAll();
}
