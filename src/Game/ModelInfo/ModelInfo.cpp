// handy.h first: the original's layout places it. Its DESTROYATOMIC (4c54e0) is the original's first copy, ahead of
// BaseModelInfo.h's ~CBaseModelInfo; without this line it comes in later, through 2DEffect.h
#include "../RwStuff/handy.h"
#include "BaseModelInfo.h"
#include "ModelInfo.h"
#include "TimeModelInfo.h"
#include "WeaponModelInfo.h"
#include "PedModelInfo.h"
#include "../Collision/TempColModels.h"
#include "../Core/KeyGen.h"
#include "../Renderer/2DEffect.h"
#include "VehicleModelInfo.h"

static CStore<CAtomicModelInfo, NUM_ATOMIC_MODEL_INFOS> ms_atomicModelStore;
static CStore<CDamageAtomicModelInfo, NUM_DAMAGE_ATOMIC_MODEL_INFOS> ms_damageAtomicModelStore;
static CStore<CLodAtomicModelInfo, NUM_LOD_ATOMIC_MODEL_INFOS> ms_lodModelStore;
static CStore<CTimeModelInfo, NUM_TIME_MODEL_INFOS> ms_timeModelStore;
static CStore<CLodTimeModelInfo, NUM_LOD_TIME_MODEL_INFOS> ms_lodTimeModelStore;
static CStore<CWeaponModelInfo, NUM_WEAPON_MODEL_INFOS> ms_weaponModelStore;
static CStore<CClumpModelInfo, NUM_CLUMP_MODEL_INFOS> ms_clumpModelStore;
static CStore<CVehicleModelInfo, NUM_VEHICLE_MODEL_INFOS> ms_vehicleModelStore;
static CStore<CPedModelInfo, NUM_PED_MODEL_INFOS> ms_pedModelStore;

// libGTASA DWARF: ModelInfo.cpp:58, a file static there (was d2fxModels, the label's name)
CStore<C2dEffect, NUM_2DEFFECTS> ms_2dEffectStore;

#if defined(PLATFORM_LINUX)
// v1.0.4 (v54): the stores' bounds, a model defined again, and their diagnostics (model_store_policy.h)
#include <stdio.h>
#include "../../../port/linux/platform/model_store_policy.h"
static uint8 gPortModelKind[NUM_MODEL_INFOS];  // the store each id's model info came from (PortModelKind)
static bool gPortAnimNamesConverted;
static const char *gPortIdeFile = "";
static int32 gPortIdeLine;
static PortStoreCounters gPortStoreCounters;

void CModelInfo::PortSetIdeLocation(const char *pFilename, int32 line)
{
    gPortIdeFile = pFilename ? pFilename : "";
    gPortIdeLine = line;
}

static void PortStoreLog(const char *fmt0, int32 index, int kind, int otherKind, int32 used, int32 cap,
                         PortStoreDecision d)
{
    bool last;
    if (!PortStoreRateLimit(&gPortStoreCounters.logged, &last))
        return;
    fprintf(stderr, "[model store] %s:%d: model %d (%s): %s", gPortIdeFile, (int)gPortIdeLine, (int)index,
            PortModelKindName(kind), PortStoreDecisionName(d));
    if (d == PORT_SD_REJECT_TYPE_CONFLICT)
        fprintf(stderr, ", defined before as %s; the first definition stays", PortModelKindName(otherKind));
    fprintf(stderr, "; %s store %d of %d used%s%s\n", PortModelKindName(kind), (int)used, (int)cap, fmt0,
            last ? "; no more [model store] lines" : "");
}

void CModelInfo::PortNoteMalformedIdeLine(const char *why, const char *pLine)
{
    gPortStoreCounters.malformed++;
    bool last;
    if (!PortStoreRateLimit(&gPortStoreCounters.logged, &last))
        return;
    fprintf(stderr, "[model store] %s:%d: IDE line refused (%s): %.80s%s\n", gPortIdeFile, (int)gPortIdeLine, why,
            pLine ? pLine : "", last ? "; no more [model store] lines" : "");
}

// a reuse frees the anim name SetAnimFile left: CClumpModelInfo's (weapon, clump, ped) or CVehicleModelInfo's own
static void PortReleaseAnimName(CBaseModelInfo *, int) {}
static void PortReleaseAnimName(CClumpModelInfo *pModel, int kind)
{
    if (PortReuseFreesAnimName(kind, gPortAnimNamesConverted, (intptr_t)pModel->PortAnimField()))
        pModel->PortFreeAnimName();
}
static void PortReleaseAnimName(CVehicleModelInfo *pModel, int kind)
{
    if (PortReuseFreesAnimName(kind, gPortAnimNamesConverted, (intptr_t)pModel->PortAnimField()))
        pModel->PortFreeAnimName();
}

template <class T, int N>
static T *PortAddModel(CStore<T, N> &store, int32 index, int kind)
{
    PortExistingModel existing;
    existing.kind = PORT_MK_NONE;
    existing.hasRwObject = false;
    existing.refs = 0;
    existing.ownsColModel = false;
    CBaseModelInfo *pOld = PortValidModelId(index, NUM_MODEL_INFOS) ? CModelInfo::GetModelInfo(index) : NULL;
    if (pOld)
    {
        existing.kind = gPortModelKind[index] ? gPortModelKind[index] : PORT_MK_UNKNOWN;
        existing.hasRwObject = pOld->GetRwObject() != NULL;
        existing.refs = pOld->GetNumRefs();
        existing.ownsColModel = pOld->HasColModel() && pOld->DoesItOwnTheColModel();
    }
    PortStoreDecision d =
        PortStoreDecide(index, NUM_MODEL_INFOS, existing, kind, store.GetItemsUsed(), N, !gPortAnimNamesConverted);
    switch (d)
    {
    case PORT_SD_ALLOC_NEW:
    {
        T *pModel = store.GetNextItem();
        pModel->Init();
        CModelInfo::SetModelInfo(index, pModel);
        gPortModelKind[index] = (uint8)kind;
        gPortStoreCounters.allocated[kind]++;
        return pModel;
    }
    case PORT_SD_REUSE_SAME_KIND:
    {
        // PC's last definition wins, in the item this id already has: no store slot is taken and nothing is left
        // behind (nothing is loaded for it yet: PortStoreDecide)
        T *pModel = (T *)pOld;
        PortReleaseAnimName(pModel, kind);
        pModel->Init();
        gPortStoreCounters.redefined[kind]++;
        PortStoreLog("", index, kind, kind, store.GetItemsUsed(), N, d);
        return pModel;
    }
    case PORT_SD_REJECT_TYPE_CONFLICT:
        gPortStoreCounters.conflicts[kind]++;
        break;
    default:
        gPortStoreCounters.rejected[kind]++;
        break;
    }
    PortStoreLog("; the line is skipped", index, kind, existing.kind, store.GetItemsUsed(), N, d);
    return NULL;
}

static void PortStoreLine(const char *name, int kind, int32 used, int32 cap)
{
    fprintf(stderr, " %s %d/%d", name, (int)used, (int)cap);
    if (gPortStoreCounters.redefined[kind] || gPortStoreCounters.rejected[kind] || gPortStoreCounters.conflicts[kind])
        fprintf(stderr, " (redefined %u, refused %u, kind conflicts %u)", gPortStoreCounters.redefined[kind],
                gPortStoreCounters.rejected[kind], gPortStoreCounters.conflicts[kind]);
    fprintf(stderr, ";");
}
#endif
CBaseModelInfo *CModelInfo::ms_modelInfoPtrs[NUM_MODEL_INFOS];
// Accepted as the original's: class K, maintainer 2026-11-20 on #3296, a zero initialiser the original's .bss layout
// requires (was FAKEMATCH #3382). Android defines it with no initialiser. ModelInfo.h's GetModelInfo and ResetModelInfoSearch touch
// ms_modelInfoPtrs and then this first, which under the empty precompiled header puts this ahead of it; the original
// has it after (aae948, a9b0c8), as a static set to 0 comes after the plain globals
int32 CModelInfo::ms_lastPositionSearched = 0;

// Android's
void CModelInfo::Initialise()
{
    int32 i;

    for (i = 0; i < NUM_MODEL_INFOS; i++)
        ms_modelInfoPtrs[i] = NULL;
#if defined(PLATFORM_LINUX)
    // v1.0.4 (v54): a new start: every id is free again, and the IDE files may define one again
    memset(gPortModelKind, 0, sizeof(gPortModelKind));
    gPortAnimNamesConverted = false;
    gPortStoreCounters.Reset();
#endif

    ms_atomicModelStore.Init();
    ms_damageAtomicModelStore.Init();
    ms_lodModelStore.Init();
    ms_timeModelStore.Init();
    ms_lodTimeModelStore.Init();
    ms_weaponModelStore.Init();
    ms_clumpModelStore.Init();
    ms_vehicleModelStore.Init();
    ms_pedModelStore.Init();
    ms_2dEffectStore.Init();

    CAtomicModelInfo *pModelInfo1 = AddAtomicModel(MODELID_CAR_DOOR);
    pModelInfo1->SetColModel(&CTempColModels::ms_colModelDoor1, false);
    pModelInfo1->SetTexDictionary("generic");
    pModelInfo1->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo2 = AddAtomicModel(MODELID_CAR_BUMPER);
    pModelInfo2->SetColModel(&CTempColModels::ms_colModelBumper1, false);
    pModelInfo2->SetTexDictionary("generic");
    pModelInfo2->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo3 = AddAtomicModel(MODELID_CAR_PANEL);
    pModelInfo3->SetColModel(&CTempColModels::ms_colModelPanel1, false);
    pModelInfo3->SetTexDictionary("generic");
    pModelInfo3->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo4 = AddAtomicModel(MODELID_CAR_BONNET);
    pModelInfo4->SetColModel(&CTempColModels::ms_colModelBonnet1, false);
    pModelInfo4->SetTexDictionary("generic");
    pModelInfo4->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo5 = AddAtomicModel(MODELID_CAR_BOOT);
    pModelInfo5->SetColModel(&CTempColModels::ms_colModelBoot1, false);
    pModelInfo5->SetTexDictionary("generic");
    pModelInfo5->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo6 = AddAtomicModel(MODELID_CAR_WHEEL);
    pModelInfo6->SetColModel(&CTempColModels::ms_colModelWheel1, false);
    pModelInfo6->SetTexDictionary("generic");
    pModelInfo6->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo7 = AddAtomicModel(MODELID_BODYPART_1);
    pModelInfo7->SetColModel(&CTempColModels::ms_colModelBodyPart1, false);
    pModelInfo7->SetTexDictionary("generic");
    pModelInfo7->SetLodDistance(CAR_PART_LOD_DISTANCE);

    CAtomicModelInfo *pModelInfo8 = AddAtomicModel(MODELID_BODYPART_2);
    pModelInfo8->SetColModel(&CTempColModels::ms_colModelBodyPart2, false);
    pModelInfo8->SetTexDictionary("generic");
    pModelInfo8->SetLodDistance(CAR_PART_LOD_DISTANCE);
}

void CModelInfo::PrintModelInfoStoreUsage()
{
#if defined(PLATFORM_LINUX)
    // v1.0.4 (v54): once, after the IDE files: each store's use (the peak, as items are never given back)
    fprintf(stderr, "[model store] used:");
    PortStoreLine("atomic", PORT_MK_ATOMIC, ms_atomicModelStore.GetItemsUsed(), NUM_ATOMIC_MODEL_INFOS);
    PortStoreLine("damageable", PORT_MK_DAMAGE, ms_damageAtomicModelStore.GetItemsUsed(), NUM_DAMAGE_ATOMIC_MODEL_INFOS);
    PortStoreLine("lod", PORT_MK_LOD_ATOMIC, ms_lodModelStore.GetItemsUsed(), NUM_LOD_ATOMIC_MODEL_INFOS);
    PortStoreLine("time", PORT_MK_TIME, ms_timeModelStore.GetItemsUsed(), NUM_TIME_MODEL_INFOS);
    PortStoreLine("lod time", PORT_MK_LOD_TIME, ms_lodTimeModelStore.GetItemsUsed(), NUM_LOD_TIME_MODEL_INFOS);
    PortStoreLine("weapon", PORT_MK_WEAPON, ms_weaponModelStore.GetItemsUsed(), NUM_WEAPON_MODEL_INFOS);
    PortStoreLine("clump", PORT_MK_CLUMP, ms_clumpModelStore.GetItemsUsed(), NUM_CLUMP_MODEL_INFOS);
    PortStoreLine("vehicle", PORT_MK_VEHICLE, ms_vehicleModelStore.GetItemsUsed(), NUM_VEHICLE_MODEL_INFOS);
    PortStoreLine("ped", PORT_MK_PED, ms_pedModelStore.GetItemsUsed(), NUM_PED_MODEL_INFOS);
    fprintf(stderr, " IDE lines refused %u\n", gPortStoreCounters.malformed);
#endif
}
#if defined(PLATFORM_LINUX)

void CModelInfo::PortNoteAnimNamesConverted()
{
    PrintModelInfoStoreUsage();
    gPortAnimNamesConverted = true;
}
#endif

void CModelInfo::ReInit2dEffects()
{
    ms_2dEffectStore.Init();

    for (int32 i = 0; i < NUM_MODEL_INFOS; i++)
    {
        if (ms_modelInfoPtrs[i])
            ms_modelInfoPtrs[i]->Init2dEffects();
    }
}

void CModelInfo::ShutDown()
{
    ms_atomicModelStore.ForAllItemsUsed(&CAtomicModelInfo::Shutdown);
    ms_damageAtomicModelStore.ForAllItemsUsed(&CDamageAtomicModelInfo::Shutdown);
    ms_lodModelStore.ForAllItemsUsed(&CLodAtomicModelInfo::Shutdown);
    ms_timeModelStore.ForAllItemsUsed(&CTimeModelInfo::Shutdown);
    ms_lodTimeModelStore.ForAllItemsUsed(&CLodTimeModelInfo::Shutdown);
    ms_weaponModelStore.ForAllItemsUsed(&CWeaponModelInfo::Shutdown);
    ms_clumpModelStore.ForAllItemsUsed(&CClumpModelInfo::Shutdown);
    ms_vehicleModelStore.ForAllItemsUsed(&CVehicleModelInfo::Shutdown);
    ms_pedModelStore.ForAllItemsUsed(&CPedModelInfo::Shutdown);
    ms_2dEffectStore.ForAllItemsUsed(&C2dEffect::Shutdown);

    ms_atomicModelStore.SetItemsUsed(0);
    ms_damageAtomicModelStore.SetItemsUsed(0);
    ms_lodModelStore.SetItemsUsed(0);
    ms_timeModelStore.SetItemsUsed(0);
    ms_lodTimeModelStore.SetItemsUsed(0);
    ms_weaponModelStore.SetItemsUsed(0);
    ms_clumpModelStore.SetItemsUsed(0);
    ms_vehicleModelStore.SetItemsUsed(0);
    ms_pedModelStore.SetItemsUsed(0);
    ms_2dEffectStore.SetItemsUsed(0);
#if defined(PLATFORM_LINUX)
    // v1.0.4 (v54): the items are gone: no id keeps its kind (Initialise clears the pointers)
    memset(gPortModelKind, 0, sizeof(gPortModelKind));
    gPortAnimNamesConverted = false;
#endif
}

CBaseModelInfo *CModelInfo::GetModelInfo(const char *pName, int32 *pIndex)
{
    uint32 hashKey = CKeyGen::GetUppercaseKey(pName);

    CBaseModelInfo *pModel;

    for (int32 i = ms_lastPositionSearched; i < NUM_MODEL_INFOS; i++)
    {
        pModel = ms_modelInfoPtrs[i];

        if (pModel && pModel->GetHashKey() == hashKey)
        {
            if (pIndex)
                *pIndex = i;

            ms_lastPositionSearched = i;
            return pModel;
        }
    }

    for (int32 i = ms_lastPositionSearched; i >= 0; i--)
    {
        pModel = ms_modelInfoPtrs[i];

        if (pModel && pModel->GetHashKey() == hashKey)
        {
            if (pIndex)
                *pIndex = i;

            ms_lastPositionSearched = i;
            return pModel;
        }
    }

    return NULL;
}

CBaseModelInfo *CModelInfo::GetModelInfoFromHashKey(uint32 key, int32 *pIndex)
{
    CBaseModelInfo *pModel;

    for (int32 i = 0; i < NUM_MODEL_INFOS; i++)
    {
        pModel = ms_modelInfoPtrs[i];

        if (pModel && pModel->GetHashKey() == key)
        {
            if (pIndex)
                *pIndex = i;

            return pModel;
        }
    }

    return NULL;
}

CBaseModelInfo *CModelInfo::GetModelInfoUInt16(const char *pName, UInt16 *pIndex)
{
    int32 val = 0;
    CBaseModelInfo *pData = GetModelInfo(pName, &val);

    if (pIndex)
        *pIndex = val;

    return pData;
}

CBaseModelInfo *CModelInfo::GetModelInfo(const char *pName, int32 start, int32 end)
{
    uint32 hashKey = CKeyGen::GetUppercaseKey(pName);
    CBaseModelInfo *pModel;

    for (int32 i = start; i <= end; i++)
    {
        pModel = ms_modelInfoPtrs[i];

        if (pModel && pModel->GetHashKey() == hashKey)
            return pModel;
    }

    return NULL;
}

CStore<C2dEffect, NUM_2DEFFECTS> &CModelInfo::Get2dEffectStore()
{
    return ms_2dEffectStore;
}

Bool8 CModelInfo::IsBoatModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_BOAT)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsCarModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_CAR)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsTrainModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_TRAIN)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsHeliModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_HELI)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsPlaneModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_PLANE)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsBikeModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_BIKE)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsFakePlaneModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_FAKE_PLANE)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsMonsterTruckModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_MONSTERTRUCK)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsQuadBikeModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_QUADBIKE)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsBmxModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_BMX)
            return true;
    }

    return false;
}

Bool8 CModelInfo::IsTrailerModel(int32 index)
{
    CVehicleModelInfo *pVehicleInfo;
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return false;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        pVehicleInfo = (CVehicleModelInfo *)GetModelInfo(index);
        if (pVehicleInfo->GetVehicleClass() == VEHICLE_TYPE_TRAILER)
            return true;
    }

    return false;
}

int32 CModelInfo::IsVehicleModelType(int32 index)
{
    if (index >= NUM_MODEL_INFOS)
        return -1;

    CVehicleModelInfo *pVehicleInfo; // unused: libGTASA's DWARF has it with no location
    CBaseModelInfo *pBaseInfo = GetModelInfo(index);

    if (pBaseInfo == NULL)
        return -1;

    if (pBaseInfo->GetModelType() == MI_TYPE_VEHICLE)
        return ((CVehicleModelInfo *)pBaseInfo)->GetVehicleClass();

    return -1;
}

CAtomicModelInfo *CModelInfo::AddAtomicModel(int32 index)
{
#if defined(PLATFORM_LINUX)
    return PortAddModel(ms_atomicModelStore, index, PORT_MK_ATOMIC);
#endif
    CAtomicModelInfo *pModel = ms_atomicModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CDamageAtomicModelInfo *CModelInfo::AddDamageAtomicModel(int32 index)
{
#if defined(PLATFORM_LINUX)
    return PortAddModel(ms_damageAtomicModelStore, index, PORT_MK_DAMAGE);
#endif
    CDamageAtomicModelInfo *pModel = ms_damageAtomicModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CLodAtomicModelInfo *CModelInfo::AddLodAtomicModel(int32 index)
{
#if defined(PLATFORM_LINUX)
    return PortAddModel(ms_lodModelStore, index, PORT_MK_LOD_ATOMIC);
#endif
    CLodAtomicModelInfo *pModel = ms_lodModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CTimeModelInfo *CModelInfo::AddTimeModel(int32 index)
{
#if defined(PLATFORM_LINUX)
    return PortAddModel(ms_timeModelStore, index, PORT_MK_TIME);
#endif
    CTimeModelInfo *pModel = ms_timeModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CLodTimeModelInfo *CModelInfo::AddLodTimeModel(int32 index)
{
#if defined(PLATFORM_LINUX)
    return PortAddModel(ms_lodTimeModelStore, index, PORT_MK_LOD_TIME);
#endif
    CLodTimeModelInfo *pModel = ms_lodTimeModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CWeaponModelInfo *CModelInfo::AddWeaponModel(int32 index)
{
#if defined(PLATFORM_LINUX)
    return PortAddModel(ms_weaponModelStore, index, PORT_MK_WEAPON);
#endif
    CWeaponModelInfo *pModel = ms_weaponModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CClumpModelInfo *CModelInfo::AddClumpModel(int32 index)
{
#if defined(PLATFORM_LINUX)
    return PortAddModel(ms_clumpModelStore, index, PORT_MK_CLUMP);
#endif
    CClumpModelInfo *pModel = ms_clumpModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CVehicleModelInfo *CModelInfo::AddVehicleModel(int32 index)
{
#if defined(PLATFORM_LINUX)
    return PortAddModel(ms_vehicleModelStore, index, PORT_MK_VEHICLE);
#endif
    CVehicleModelInfo *pModel = ms_vehicleModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}

CPedModelInfo *CModelInfo::AddPedModel(int32 index)
{
#if defined(PLATFORM_LINUX)
    return PortAddModel(ms_pedModelStore, index, PORT_MK_PED);
#endif
    CPedModelInfo *pModel = ms_pedModelStore.GetNextItem();

    pModel->Init();
    SetModelInfo(index, pModel);

    return pModel;
}
