// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwplcore.h>
#include "dma.h"
#include "../Maths/Vector.h"

class CBaseModelInfo;
class CEntity;
class CPhysical;
class CPtrList;
struct EntityInfo;

// the render lists' sizes (ms_aVisibleEntityPtrs, ms_aVisibleLodPtrs, ms_aVisibleSuperLodPtrs and
// ms_aInVisibleEntityPtrs, the off-screen entities whose pre-render effects still run)
#if defined(PLATFORM_LINUX)
// GTA IND's dense modded areas (BSOR trees, Jefferson, Downtown) on a wide screen: twice PC's, and
// AddEntityToRenderList checks the bounds, which PC's never did
#define MAX_VISIBLE_ENTITY_PTRS 3000
#define MAX_VISIBLE_LOD_PTRS 3000
// the two LOD lists' own storage on the port (Renderer.cpp's GetLodRenderListBase)
#define PORT_LOD_LIST_SIZE 4096
#else
#define MAX_VISIBLE_ENTITY_PTRS 1000  // real name unknown
#define MAX_VISIBLE_LOD_PTRS 1000  // real name unknown
#endif
#if defined(PLATFORM_LINUX)
#define MAX_VISIBLE_SUPERLOD_PTRS 100
#define MAX_INVISIBLE_ENTITY_PTRS 300
#else
#define MAX_VISIBLE_SUPERLOD_PTRS 50  // real name unknown
#define MAX_INVISIBLE_ENTITY_PTRS 150  // real name unknown
#endif

class CRenderer
{
public:
    static CVector ms_vecCameraPosition;
    static float ms_fCameraHeading;
    static float ms_fFarClipPlane;
    static bool ms_bRenderOutsideTunnels;
    static bool ms_bRenderTunnels;
protected:
    static float ms_lodDistScale;
public:
    static void SetLodDistanceScale(float scale) { ms_lodDistScale = scale; }
    static float GetLodDistanceScale() { return ms_lodDistScale; }
protected:
    static int32 ms_nNoOfVisibleEntities;
    static int32 ms_nNoOfVisibleLods;
    static int32 ms_nNoOfVisibleSuperLods;
    static int32 ms_nNoOfInVisibleEntities;
    static CEntity *ms_aVisibleEntityPtrs[MAX_VISIBLE_ENTITY_PTRS];
    static CEntity *ms_aVisibleLodPtrs[MAX_VISIBLE_LOD_PTRS];
    static CEntity *ms_aVisibleSuperLodPtrs[MAX_VISIBLE_SUPERLOD_PTRS];
    static CEntity *ms_aInVisibleEntityPtrs[MAX_INVISIBLE_ENTITY_PTRS];
    static bool m_loadingPriority;
protected:
    static bool ms_bInTheSky;
    static CEntity *m_pFirstPersonVehicle;
    static float ms_lowLodDistScale;
    static EntityInfo *ms_pLodRenderList;
    static EntityInfo *ms_pLodDontRenderList;
public:
    // IsLoadingPriority ahead of SetIsLoadingPriority, as libGTASA declares them (renderer.h:112, :113) and as the
    // original's copies in streaming.cpp's run come out (407360, then 407370) (#3750, phi)
    static bool IsLoadingPriority() { return m_loadingPriority; }
    static void SetIsLoadingPriority(bool pri) { m_loadingPriority = pri; }
    static float GetLowLodDistanceScale() { return ms_lowLodDistScale; }
    static void Init();
    static void Shutdown();
    static void ConstructRenderList();
    static void PreRender();
    static void RenderRoads();
    static void RenderEverythingBarRoads();
    static void RenderFadingInEntities();
    static void RenderFadingInUnderwaterEntities();
    static void RenderFirstPersonVehicle();
    static void RenderOneRoad(CEntity *pEntity);
    static void RenderOneNonRoad(CEntity *pEntity);
    static bool SetupVehiclePedLights(CPhysical *pEntity);
    static void RemoveVehiclePedLights(CPhysical *pEntity, bool ResetColours);
    static void RequestObjectsInDirection(const CVector &posn, float heading, int32 flags);
    static void RequestObjectsInFrustum(RwMatrix *pMatrix, int32 flags);
    static int32 GetObjectsInFrustum(CEntity **pEntityList, float farPlane, RwMatrix *pMatrix);
    enum VisibilityState
    {
        ENTITY_INVISIBLE,
        ENTITY_VISIBLE,
        ENTITY_OFFSCREEN,
        ENTITY_STREAM_MODEL,
    };
    static CRenderer::VisibilityState SetupEntityVisibility(CEntity *pEntity, float &dist);
    static CRenderer::VisibilityState SetupBigBuildingVisibility(CEntity *pEntity, float &dist);
    static CRenderer::VisibilityState SetupMapEntityVisibility(CEntity *pEntity, CBaseModelInfo *pModelInfo, float dist,
                                                               bool doStream);
    static bool ShouldModelBeStreamed(CEntity *pEntity, const CVector &posn, float farPlane);
protected:
    static void AddEntityToRenderList(CEntity *pEntity, float dist);
    static void ScanWorld();
    static void ConstructPtrList(Int32 BlockX, Int32 BlockY);
    static void ScanSectorList(Int32 BlockX, Int32 BlockY);
    static void ScanSectorList_RequestModels(Int32 BlockX, Int32 BlockY);
    static void ScanPtrList_RequestModels(CPtrList &ptrList);
    static void ScanSectorList_ListModels(Int32 BlockX, Int32 BlockY);
    static void ScanSectorList_ListModelsVisible(Int32 BlockX, Int32 BlockY);
    static void ScanBigBuildingList(Int32 BlockX, Int32 BlockY);
    static EntityInfo *GetLodRenderListBase();
#if defined(PLATFORM_LINUX)
public:
    // for the port's [perf] line: the peaks a frame since the last call, and what a full list dropped
    struct PortRenderStats
    {
        int32 peakEntities;
        int32 peakLods;
        int32 peakLodList;
        uint32 dropped;
        uint32 occludedBuildings;  // occlusion tests that hid a building
    };
    static void PortTakeRenderStats(PortRenderStats *out);

protected:
#endif
    static EntityInfo *GetLodDontRenderListBase();
    static void ResetLodRenderLists();
    static void AddToLodRenderList(CEntity *pEntity, float dist);
    static void AddToLodDontRenderList(CEntity *pEntity, float dist);
    static void ProcessLodRenderLists();
};
