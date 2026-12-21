// Android's streaming.cpp, checked against this binary.
#include "Streaming.h"
#include <rwcore.h>
#include <rpworld.h>
#include <rpuvanim.h>
#include <rtdict.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// streaming.cpp's own headers and its four stubs are placed by the original's layout: its head run of copies (406c90-407410)
// has each header's copies, and each stub, in the order below, and cl writes a function, a header's inline copies included,
// where its body is parsed (definition and include order fitted to the original's layout, untagged: maintainer's
// ruling 2026-11-28 12:43Z, #3750). The original's address of each line's first copy is beside it. ColModel.h's line is
// new (Entity.h and ClumpModelInfo.h include it too): it puts GetBoundRadius's copy ahead of Camera.h's. The headers with no copy in
// the run follow, in their old order.
// The stubs are PC-only, with no name or use in any source (was FAKEMATCH #2901; closed as unimprovable, maintainer
// 2026-11-19): EmptyStreamingFunction0 to EmptyStreamingFunction3 are written as free functions with invented names.
// Nothing in the exe refers to any of them, so their class, names and parameters are unknown, and only their addresses
// put them here.
// 406cd0: the original has the first stub after math.h's sqrtf copy (406cc0) and ahead of CMaths::Floor's (406ce0),
// ahead of every own header's copies. The unit is compiled with its own precompiled header
// (build.STREAMING_PCH_UNITS), whose order puts the maths headers' copies, and CTimer's, CAnimManager's, CFileMgr's
// and Streaming.h's, among the ones of the headers below; with it, any place ahead of
// Camera.h's line puts CMaths', CVector's, CCamera::GetMatrix's and CBaseModelInfo's copies (406ce0-406e30) in the
// original's order. math.h's three (406c90-406cc0) come ahead of the stub only once the unit has parsed enough IL of
// its own first (its key about 6,080-8,196, where the lines above give 199). No backed text gives it (sh2, #4475).
// FAKEMATCH (#4825): Placeable.h is read here only for its IL. It's ~6.9 KB with no copy in the run, and it doesn't
// reach Camera.h, which this unit parses itself (rule E1). Camera.h reads it a few lines later anyway. With it, the
// stub's key is about 7,115. CBoundingBox::GetBoundRadius's copy (406d40) comes after CVector's (406d20) because
// ColModel.h defines it after CColModel (FAKEMATCH #4863)
// Android's own lines ahead of Camera.h with no copy in the run (IplStore.h, ColStore.h, pathfind.h, record.h, in its
// order), here instead, still leave the stub ahead of math.h's copies, and libGTASA's streaming.cpp has nothing with a
// body ahead of its first function, so the tag stays: readable, accepted (fm1, 2026-12-03)
#include "../Core/Placeable.h"
void EmptyStreamingFunction0() // real name unknown: an empty function nothing calls (was nullsub_212)
{
}
#include "../Collision/ColModel.h"  // 406d40 CBoundingBox::GetBoundRadius
#include "../Core/Camera.h"  // 406dc0 CCamera::GetMatrix
#include "../ModelInfo/ModelInfo.h"  // 406dd0-406e30 CBaseModelInfo's (BaseModelInfo.h)
#include "../Peds/PopCycle.h"  // 406e60 CPopCycle::ShouldDealerBeStreamedIn
#include "../Peds/population.h"  // 406e80-406f50 CPopulation's
// carctrl.h ahead of Entity.h, as Android's streaming.cpp has it (:40, :44): its IL takes the unit past
// CAnimManager::GetAnimationBlock's offset in the .pch (precompiled_streaming.h has AnimManager.h right after Timer.h),
// so that copy (406f90) comes after CPopulation's and ahead of CEntity's, as the original's run has it (include order
// fitted to the original's layout, cen13, #4475)
#include "../Control/carctrl.h"
#include "../Core/Entity.h"  // 406fa0-407020 CEntity's
#include "../Control/script.h"  // 407060 CStreamedScripts::GetNumUsersOfStreamedScript
// Streaming.h declares it (see there). Its body is the unit's own text, here: an (RV) form (was FAKEMATCH #4199;
// maintainer's ruling 2026-11-27, #3403). Mobile can't tell where the body was: libGTASA (armv7 and arm64) and Android's
// text have no RequestTxd at all, as mobile streams no txds. PC's bytes accept only a body streaming.cpp parses itself:
// with Streaming.h precompiled, cl inlines a body in the class or after it into RequestModel (4087e0, 119 bytes off),
// where the original calls the copy (407100), and streaming.cpp's .bss needs Streaming.h precompiled (pch2, #3258). A
// plain definition without `inline` gives the same bytes (mbo, rtx). Its place is the original's layout: its copy
// (407100) comes after script.h's (407060), ahead of RequestAnimations' (407120) and EmptyStreamingFunction1 (407140).
// Under the unit's own precompiled header (build.STREAMING_PCH_UNITS) Streaming.h's CStreamingInfo copies come ahead of
// it, as the original's (407070-4070f0), and RequestAnimations' after it once Pools.h's line below is passed. After
// the include lines RequestTxd's copy would come after RequestAnimations' and leave VehicleModelInfo.h's to cheat.h's
// copies (4073a0-407410) 0x20 bytes short of the original's addresses
inline void CStreaming::RequestTxd(int32 index, int32 flags) { RequestModel(index + RESOURCE_ID_TXD, flags); }
// Pools.h here, not with the headers that have no copy in the run: its IL between RequestTxd and the stub takes the
// unit past Streaming.h's precompiled RequestAnimations, whose copy then comes ahead of the stub, as the original's
// (407120, 407140), instead of after CGeneral's (include order fitted to the original's layout, lc3, #4475)
#include "../Core/Pools.h"
// 407140: after Streaming.h's RequestAnimations copy (407120), ahead of zones.h's
void EmptyStreamingFunction1() // real name unknown: an empty function nothing calls (was sub_407140)
{
}
// zones.h is precompiled (precompiled_streaming.h), so this line is a repeat. CTheZones::GetLevelPlayerIsIn's copy
// (407150) comes once the unit's own IL passes its offset in the .pch, and these two lines move it there. They are
// Android's relative order (zones.h, Radar.h, CutsceneObject.h, Object.h, ..., General.h): their IL puts it after
// EmptyStreamingFunction1 and ahead of CGeneral's copies, as the original's run has it. This include order is
// fitted to the original's layout (cen13, #4475)
#include "../Core/zones.h"  // 407150 CTheZones::GetLevelPlayerIsIn
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Core/General.h"  // 407160-407180 CGeneral's
#include "../ModelInfo/ClumpModelInfo.h"  // 4071c0 CClumpModelInfo::SetHasComplexHierarchy
#include "../Vehicles/Vehicle.h"  // 4071e0 CVehicle::GetVehicleType
#include "../Core/PtrList.h"  // 4071f0-407210 CPtrNode's and CPtrList's
#include "../Core/Sector.h"  // 407220-407240 CSector's and CRepeatSector's
#include "../Core/World.h"  // 407250-4072e0 CWorld's
#include "../Core/Wanted.h"  // 407310 CWanted::GetWantedLevel
#include "../ModelInfo/TimeModelInfo.h"  // 407320-407330 CTimeInfo's
// 407340 and 407350: after TimeModelInfo.h's copies, ahead of Renderer.h's (407360) and VehicleModelInfo.h's
void EmptyStreamingFunction2() // real name unknown: an empty function nothing calls (was sub_407340)
{
}

void EmptyStreamingFunction3() // real name unknown: an empty function nothing calls (was sub_407350)
{
}
#include "../Core/Renderer.h"  // 407360-407380 CRenderer's
#include "../Animation/CutsceneMgr.h"  // 407390 CCutsceneMgr::IsCutsceneProcessing
#include "../ModelInfo/VehicleModelInfo.h"  // 4073a0-4073d0 CVehicleModelInfo's
#include "../Control/replay.h"  // 4073e0 CReplay::IsPlayingBack
#include "../Core/LoadMonitor.h"  // 4073f0 CLoadMonitor::SetTimeForThisFrame
#include "../Control/cheat.h"  // 407400-407410 CCheat's
#include "../Animation/AnimManager.h"
#include "../Buildings/Building.h"
#include "../Buildings/IplStore.h"
#include "../Collision/ColStore.h"
#include "../Control/gangwars.h"
#include "../Control/pathfind.h"
#include "../Control/record.h"
#include "../Core/Clock.h"
#include "../Core/Debug.h"
#include "../Core/Directory.h"
#include "../Core/Dummy.h"
#include "../Core/FileLoader.h"
#include "../Core/FileMgr.h"
#include "../Core/Game.h"
#include "../Core/KeyGen.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pad.h"
#include "../Core/Timer.h"
#include "../Core/player.h"
#include "../FrontEnd/Radar.h"
#include "../FrontEnd/loadingscreen.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/copped.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/TxdStore.h"
#include "weather.h"
#include "../Core/ModelIds.h"
#include "../IOP/cdstream/CdStream.h"
#include "../RwStuff/ClumpLoad.h"


Int32 CurrentGangMemberToLoad;
Int32 timeBeforeNextGangLoad;
Int32 timeBeforeNextLoad;
static int32 gForcedLayer;  // not in Android's
static bool gbForceLayerRead;
static int32 gTimeBeforeChangeVehicles;
static bool gDisableCopsOnBikes;
static bool gGenerateCopsOnBikes;
bool bLoadingScene;
bool CStreaming::m_bBoatsNeeded;
int32 CStreaming::ms_bIsInitialised;
CStreamingInfo *CStreamingInfo::ms_pArrayBase;
bool CStreaming::ms_disableStreaming;
CStreamingInfo CStreaming::ms_aInfoForModel[NUM_RESOURCE_IDS];
int32 CStreaming::ms_numModelsRequested;
int32 CStreaming::ms_memoryUsed;
char *CStreaming::ms_pStreamingBuffer[NUM_STREAMING_CHANNELS];
int32 CStreaming::ms_streamingBufferSize;
bool CStreaming::ms_bEnableRequestListPurge;
uint32 CStreaming::ms_imageOffsets[NUM_STREAMING_IMAGES];
uint32 CStreaming::ms_imageSizes[NUM_STREAMING_IMAGES];
uint32 CStreaming::ms_interiorImageOffsets[2];
uint32 CStreaming::ms_imageSize;
uint32 CStreaming::ms_lastImageRead;
CStreamingInfo *CStreaming::ms_pStartLoadedList;
CStreamingInfo *CStreaming::ms_pEndLoadedList;
CStreamingInfo *CStreaming::ms_pStartRequestedList;
CStreamingInfo *CStreaming::ms_pEndRequestedList;
CLoadedCarGroup CStreaming::ms_vehiclesLoaded;
Int32 CStreaming::ms_currentZoneType;
Int32 CStreaming::ms_pedsLoaded[MAX_PEDS_LOADED];
Int32 CStreaming::ms_NextPedToLoadFromGroup[POPCYCLE_TYPEGROUPS];
int32 CStreaming::ms_numPedsLoaded;
int16 CStreaming::ms_loadedGangs;
int16 CStreaming::ms_loadedGangCars;
int32 CStreaming::ms_lastCullZone;
int32 CStreaming::ms_numPriorityRequests;
bool CStreaming::m_bStreamHarvesterModelsThisFrame;
bool CStreaming::m_bHarvesterModelsRequested;
int32 CStreaming::ms_oldSectorX;
int32 CStreaming::ms_oldSectorY;
int32 CStreaming::ms_channelError;
CStreaming::StreamChannel CStreaming::ms_channel[NUM_STREAMING_CHANNELS];
bool CStreaming::ms_bLoadingBigModel;
CStreamingFile CStreaming::ms_files[NUM_STREAMING_FILES];
CDirectory *CStreaming::ms_pExtraObjectsDir;
CLinkList<CEntity *> CStreaming::ms_rwObjectInstances;
static RwStream gStreamingStream;
static int32 gGta3ImageIndex;
static int32 gGtaIntImageIndex;  // not in Android's
#if defined(PLATFORM_LINUX)
// the player's modloader folder (platform/modloader.cpp): the image of its loose models, or -1
extern "C" const char *PortModLoaderImageName();
static int32 gModLoaderImageIndex = -1;

// Models whose file can't be used. ConvertBufferToObject requests a model again whenever its file fails to load,
// so a broken file was read for ever: GTA IND v7.1's gta3.img has bmyap.dff (16) and bmybar.dff (176) as 2 KB
// stubs, an empty clump of version 0 that RwStreamFindChunk refuses, and each request of them kept a streaming
// channel busy. A model joins after two failed loads in a row, or at once when the ped check refuses its clump
// (CFileLoader::LoadClumpFile); then it is never requested again, so LOAD_ALL_MODELS_NOW can't wait on it.
static uint8 gPortModelFailures[RESOURCE_ID_TXD];
#define PORT_MODEL_BROKEN 0xFF
#define PORT_MODEL_FAILURES_ALLOWED 2

bool PortStreamingModelBroken(int32 index)
{
    return index >= 0 && index < RESOURCE_ID_TXD && gPortModelFailures[index] == PORT_MODEL_BROKEN;
}

// v1.1.0 (55) P01a: the failed loads a model has had that do not make it broken yet (dyom_recovery.cpp's telemetry)
int PortStreamingModelFailures(int32 index)
{
    if (index < 0 || index >= RESOURCE_ID_TXD || gPortModelFailures[index] == PORT_MODEL_BROKEN)
        return 0;
    return gPortModelFailures[index];
}

void PortStreamingMarkBroken(int32 index, const char *why)
{
    if (index < 0 || index >= RESOURCE_ID_TXD || gPortModelFailures[index] == PORT_MODEL_BROKEN)
        return;
    gPortModelFailures[index] = PORT_MODEL_BROKEN;
    fprintf(stderr, "[streaming] model %d is broken (%s): not requested again\n", (int)index, why);
}

// a load of a model's file failed (true) or worked (false); true when it now counts as broken
static bool PortStreamingNoteLoad(int32 index, bool failed)
{
    if (index < 0 || index >= RESOURCE_ID_TXD || gPortModelFailures[index] == PORT_MODEL_BROKEN)
        return index >= 0 && index < RESOURCE_ID_TXD && gPortModelFailures[index] == PORT_MODEL_BROKEN;
    if (!failed)
    {
        gPortModelFailures[index] = 0;
        return false;
    }
    if (++gPortModelFailures[index] >= PORT_MODEL_FAILURES_ALLOWED)
    {
        gPortModelFailures[index] = 0;
        PortStreamingMarkBroken(index, "its file failed to load twice");
        return true;
    }
    return false;
}
#endif
#if defined(PLATFORM_LINUX)
#include "../../../port/linux/platform/near_request.h"
#include "../../../port/linux/platform/material_tex_recovery.h"
#include <sched.h>
unsigned long long PortNanoseconds();  // platform/osw_linux.cpp (platform.h)
static CStreaming::PortEvictions gPortEvictions;

void CStreaming::PortTakeEvictions(PortEvictions *out)
{
    *out = gPortEvictions;
    memset(&gPortEvictions, 0, sizeof(gPortEvictions));
}

// PC takes one of the two channels' reads a frame (LoadRequestedModels alternates them): its disc and disk reads took
// about a frame. Flash reads end in well under that (cdstream_linux.cpp reads on its own thread), so after a load,
// a teleport or a fast drive the request list sat backed up while the reads waited for frames: the "textures take
// seconds to pop in" of port baru 4.log, with the memory far from full and nothing evicted. With PORT_CATCHUP_BACKLOG
// or more requests waiting, this takes more finished reads in the same frame, the way LoadAllRequestedModels does,
// for at most PORT_CATCHUP_BUDGET_NS of the frame and PORT_CATCHUP_PASSES passes, so a backlog costs a few
// milliseconds a frame instead of seconds of pop-in (#fix5)
// Phase 7B: from one waiting request (a building and its TXD no longer wait a frame each), and a pass waits up to
// 1.5 ms for Android's FUSE read to end: at 200 us port baru 7.log's catch-up gave up with 0 extra loads while
// laeJeffers04 stayed on its LOD. The whole of it stays inside 4 ms a frame
#define PORT_CATCHUP_BACKLOG 1
#define PORT_CATCHUP_PASSES 12
#define PORT_CATCHUP_BUDGET_NS 4000000ULL  // 4 ms
#define PORT_CATCHUP_WAIT_NS 1500000ULL    // a pass waits this long at most for a read to end

#include "../../../port/linux/platform/stream_dependency.h"
#include "../../../port/linux/platform/stream_telemetry.h"
// stream_dependency.h's mirror of the STRINFO_ values
typedef char PortStrInfoMatches[(PORT_SI_NOTLOADED == STRINFO_NOTLOADED && PORT_SI_LOADED == STRINFO_LOADED &&
                                 PORT_SI_LOADREQUESTED == STRINFO_LOADREQUESTED &&
                                 PORT_SI_LOADING == STRINFO_LOADING &&
                                 PORT_SI_LOADING_LARGEFILE == STRINFO_LOADING_LARGEFILE)
                                    ? 1
                                    : -1];

// v1.0.4 (v54): the [stream] line's counters and latencies (stream_telemetry.h), reset by each line
static PortStreamCounters gPortStream;
static PortLatencyStats gPortLatency;
static PortInFlightWatch gPortInFlightWatch;  // GetNextFileOnCd's wait on reads in flight
static uint32 gPortConversions;   // files ConvertBufferToObject loaded (the catch-up's progress test)
static uint32 gPortReadsStarted;  // reads RequestModelStream started
static unsigned long long gPortReadStartNs[2];  // when each channel's read was started (the IMG read time)

static uint32 PortMonoMs()
{
    return (uint32)(PortNanoseconds() / 1000000ULL);
}

// v1.0.4 (v54): RenderWare's stream checks (rw_stream_validate.h: bamatlst.c, bamesh.c, bageomet.c) report here, with
// the resource ConvertBufferToObject is converting (-1 outside it); a few lines a reason, then a count
#include "../../../port/linux/platform/rw_stream_validate.h"
static int32 gPortRwConverting = -1;
static uint32 gPortRwCounts[PORT_RW_REJECT_COUNT];
#define PORT_RW_LINES_PER_REASON 6

// v1.0.4 (v54): a special model (290 to 299: a script's or a mod's ped skin) as it finished loading: its TXD slot, and
// for each geometry the materials, the BinMesh (from the stream or rebuilt: numMeshes 0 is none), how many materials
// found a texture, the first that did not, and the first texture's raster. The white skin question (a material
// without its texture, or a mesh built from triangle material 0) gets its answer from the log, for any pack
struct PortSpecialStats
{
    int32 atomics, geometries, materials, textured, meshes, binMeshGeometries;
    char missing[32];
    int32 rasterW, rasterH, rasterFormat;
};

static RpMaterial *PortSpecialMaterialCB(RpMaterial *material, void *data)
{
    PortSpecialStats *s = (PortSpecialStats *)data;
    s->materials++;
    RwTexture *texture = RpMaterialGetTexture(material);
    if (texture)
    {
        s->textured++;
        RwRaster *raster = RwTextureGetRaster(texture);
        if (raster && s->rasterW == 0)
        {
            s->rasterW = RwRasterGetWidth(raster);
            s->rasterH = RwRasterGetHeight(raster);
            s->rasterFormat = RwRasterGetFormat(raster);
        }
    }
    else if (!s->missing[0])
        snprintf(s->missing, sizeof(s->missing), "material %d", (int)(s->materials - 1));
    return material;
}

static RpAtomic *PortSpecialAtomicCB(RpAtomic *atomic, void *data)
{
    PortSpecialStats *s = (PortSpecialStats *)data;
    s->atomics++;
    RpGeometry *geometry = RpAtomicGetGeometry(atomic);
    if (geometry)
    {
        s->geometries++;
        if (geometry->mesh)
        {
            s->meshes += geometry->mesh->numMeshes;
            s->binMeshGeometries++;
        }
        RpGeometryForAllMaterials(geometry, PortSpecialMaterialCB, data);
    }
    return atomic;
}

static void PortSpecialModelReport(int32 index)
{
    static int32 lines;
    if (index < MODEL_SPECIAL01 || index > MODEL_SPECIAL01 + 9 || lines >= 24)
        return;
    CBaseModelInfo *pModel = CModelInfo::GetModelInfo(index);
    if (!pModel || !pModel->GetRwObject())
        return;
    lines++;
    PortSpecialStats s;
    memset(&s, 0, sizeof(s));
    RwObject *object = pModel->GetRwObject();
    if (RwObjectGetType(object) == rpCLUMP)
        RpClumpForAllAtomics((RpClump *)object, PortSpecialAtomicCB, &s);
    else if (RwObjectGetType(object) == rpATOMIC)
        PortSpecialAtomicCB((RpAtomic *)object, &s);
    int32 txd = pModel->GetTexDictionary();
    fprintf(stderr, "[special model] %d (hash 0x%08x): txd slot %d, %d atomics, %d materials (%d textured%s%s), BinMesh in %d "
            "of %d geometries (%d meshes), first raster %dx%d format 0x%x\n",
            (int)index, (unsigned)pModel->GetHashKey(), (int)txd, (int)s.atomics,
            (int)s.materials, (int)s.textured, s.missing[0] ? ", untextured: " : "", s.missing,
            (int)s.binMeshGeometries, (int)s.geometries, (int)s.meshes, (int)s.rasterW, (int)s.rasterH,
            (unsigned)s.rasterFormat);
}

extern "C" void PortRwStreamReject(int why, long a, long b, long c)
{
    if (why <= 0 || why >= PORT_RW_REJECT_COUNT)
        return;
    uint32 n = ++gPortRwCounts[why];
    if (n > PORT_RW_LINES_PER_REASON)
        return;
    int32 index = gPortRwConverting;
    const char *kind = index < 0 ? "-" : index < RESOURCE_ID_TXD ? "model" : index < RESOURCE_ID_COL ? "txd" : "file";
    fprintf(stderr, "[rw stream] %s %d: %s (%ld %ld %ld)%s\n", kind,
           index < 0 || index < RESOURCE_ID_TXD || index >= RESOURCE_ID_COL ? index : index - RESOURCE_ID_TXD,
           PortRwRejectName(why), a, b, c, n == PORT_RW_LINES_PER_REASON ? "; further ones only counted" : "");
}

// v1.0.4 (v54): has channel ch's read ended (or failed)? CdStreamPeekStatus leaves a read error to
// ProcessLoadingChannel's CdStreamGetStatus: v53 asked CdStreamGetStatus here, which took the error away, and
// ProcessLoadingChannel then saw 0 and converted a buffer that had not been read
static bool PortChannelReadEnded(int32 ch)
{
    int32 cd = CdStreamPeekStatus(ch);
    return cd != CDSTREAM_STATUS_READING && cd != CDSTREAM_STATUS_QUEUED;
}

static PortCatchUpPacer gPortCatchUpPacer;  // v1.1.0 (55) P02: stream_telemetry.h

void CStreaming::PortStreamingCatchUp()
{
    gPortCatchUpPacer.Frame();
    // v1.0.4 (v54): also with no request waiting, while a channel holds a read that has ended: v53 returned on an
    // empty request list and that read waited for the next frame's LoadRequestedModels to be converted
    if (ms_disableStreaming || ms_bLoadingBigModel)
        return;
    if (ms_numModelsRequested < PORT_CATCHUP_BACKLOG && ms_channel[0].status == STATUS_IDLE &&
        ms_channel[1].status == STATUS_IDLE)
        return;
    unsigned long long start = PortNanoseconds();
    uint32 passes = 0;
    PortCatchUpProgress progress;
    progress.Start(gPortConversions, gPortReadsStarted);
    uint32 conversionsAtStart = gPortConversions;
    for (int32 pass = 0; pass < PORT_CATCHUP_PASSES; pass++)
    {
        if (ms_bLoadingBigModel)
            break;
        if (!gPortCatchUpPacer.MayStart(PortNanoseconds() - start, PORT_CATCHUP_BUDGET_NS))
        {
            gPortStream.catchUpBudgetOut++;
            break;
        }
        const unsigned long long passStart = PortNanoseconds();
        const bool busy0 = ms_channel[0].status != STATUS_IDLE, busy1 = ms_channel[1].status != STATUS_IDLE;
        // a channel in STATUS_ERROR is RetryLoadFile's (LoadRequestedModels): never "ended" here
        const bool ended0 = ms_channel[0].status == STATUS_LOADING && PortChannelReadEnded(0);
        const bool ended1 = ms_channel[1].status == STATUS_LOADING && PortChannelReadEnded(1);
        PortCatchUpStep step = PortCatchUpDecide(ms_numModelsRequested, busy0, ended0, busy1, ended1);
        if (step == PORT_CU_STOP)
            break;
        if (step == PORT_CU_CONVERT)
        {
            // nothing waits to be read: only the channels whose reads have ended, nothing new is started
            gPortStream.catchUpQueueEmpty++;
            for (int32 ch = 0; ch < 2 && !ms_bLoadingBigModel; ch++)
                if (ms_channel[ch].status == STATUS_LOADING && PortChannelReadEnded(ch))
                    ProcessLoadingChannel(ch);
        }
        else
        {
            if (step == PORT_CU_WAIT_THEN_LOAD)
            {
                // both channels mid-read with requests waiting: wait a little for one (the reader thread is fast),
                // never past the budget
                unsigned long long waitStart = PortNanoseconds();
                while ((ms_channel[0].status != STATUS_IDLE && !PortChannelReadEnded(0)) &&
                       (ms_channel[1].status != STATUS_IDLE && !PortChannelReadEnded(1)))
                {
                    unsigned long long now = PortNanoseconds();
                    if (now - start > PORT_CATCHUP_BUDGET_NS || now - waitStart > PORT_CATCHUP_WAIT_NS)
                        goto done;
                    sched_yield();
                }
                if (PortNanoseconds() - start > PORT_CATCHUP_BUDGET_NS)
                {
                    gPortStream.catchUpBudgetOut++;
                    break;
                }
            }
            LoadRequestedModels();
        }
        gPortCatchUpPacer.Note(PortNanoseconds() - passStart);
        passes++;
        if (progress.Stop(gPortConversions, gPortReadsStarted))
        {
            gPortStream.catchUpNoProgress++;
            break;
        }
    }
done:
    {
        unsigned long long tookNs = PortNanoseconds() - start;
        uint32 tookUs = (uint32)(tookNs / 1000ULL);
        if (tookUs > gPortStream.catchUpMaxUs)
            gPortStream.catchUpMaxUs = tookUs;
        if (tookNs > PORT_CATCHUP_BUDGET_NS)
        {
            uint32 overUs = (uint32)((tookNs - PORT_CATCHUP_BUDGET_NS) / 1000ULL);
            if (overUs > gPortStream.catchUpOvershootUs)
                gPortStream.catchUpOvershootUs = overUs;
        }
    }
    gPortStream.catchUpPasses += passes;
    gPortStream.catchUpConversions += gPortConversions - conversionsAtStart;
    if (passes)
    {
        gPortEvictions.catchUpFrames++;
        gPortEvictions.catchUpLoads += passes;
    }
}

char gPortLargestStreamedFile[24];

// Phase 7C. PurgeRequestList ends every Update and drops each request not flagged to stay, so the request list is
// empty whenever the [perf] line reads it, and 7B's per-request clock started again with each frame's re-request:
// "0 now" and "requested over 2 s: none" while laeJeffers04 waited half a minute. The first request's time is kept
// until the model loads (gPortFirstRequestedAt, never cleared by the purge), and the last one's says whether the game
// still wants the model (gPortLastRequestedAt, refreshed by every RequestModel call)
extern CRenderer::PortRenderStats gPortRenderStats;  // Renderer.cpp
static uint32 gPortFirstRequestedAt[NUM_RESOURCE_IDS];
static uint32 gPortLastRequestedAt[NUM_RESOURCE_IDS];
// a request asked for again within this long survives the end-of-frame purge (see PurgeRequestList)
#define PORT_PURGE_KEEP_MS 250
// the renderer's loading priority may hold back the scene's requests this long, then Update asks for them anyway
#define PORT_PRIORITY_FAIR_MS 500
#define PORT_REFUSALS_LOGGED 20

static uint32 PortNow()
{
    return CTimer::m_snTimeInMillisecondsNonClipped;
}

// v1.0.4 (v54): the first request's time on the monotonic clock, for the [stream] latencies (stream_telemetry.h): the
// game clock above stops in menus. Restarted when the game had stopped asking for the model (cancelled)
static uint32 gPortMonoRequestedAt[NUM_RESOURCE_IDS];
#define PORT_REQUEST_CANCELLED_MS 500

static void PortStreamStampClear(int32 index)
{
    gPortMonoRequestedAt[index] = 0;
}

static void PortNoteRequested(int32 index)
{
    uint32 now = PortNow() | 1;  // 0 means "not requested"
    if (gPortMonoRequestedAt[index] == 0 || gPortLastRequestedAt[index] == 0 ||
        (int32)(now - gPortLastRequestedAt[index]) > PORT_REQUEST_CANCELLED_MS)
        gPortMonoRequestedAt[index] = PortMakeStamp(PortMonoMs());
    gPortLastRequestedAt[index] = now;
    if (gPortFirstRequestedAt[index] == 0)
        gPortFirstRequestedAt[index] = now;
}

// Phase 7G: the near-camera tier (port/linux/platform/near_request.h): requests within 80 m of the player that have a
// LOD, and the TXDs they wait for. Set while AddModelsToRequestList scans, cleared when the file loads or is removed
static uint8 gPortNearRequest[NUM_RESOURCE_IDS];
static bool gPortMarkNear;
static float gPortNearX, gPortNearY;
static int gPortNearPicksLogged;

static void PortNoteLoaded(int32 index)
{
    // v1.0.4 (v54): the latency of a model or TXD that was requested
    if (gPortMonoRequestedAt[index] != 0 && index < RESOURCE_ID_COL)
    {
        uint32 ms = PortStampAge(PortMonoMs(), gPortMonoRequestedAt[index]);
        int cls = gPortNearRequest[index] ? PORT_LAT_NEAR : index < RESOURCE_ID_TXD ? PORT_LAT_MODEL : PORT_LAT_TXD;
        gPortLatency.Add(cls, index, ms);
        if (gPortNearRequest[index])
            gPortStream.nearDone++;
    }
    gPortMonoRequestedAt[index] = 0;
    gPortConversions++;
    gPortFirstRequestedAt[index] = 0;
    gPortNearRequest[index] = 0;
}

static void PortMaybeMarkNear(CEntity *pEntity)
{
    if (!gPortMarkNear)
        return;
    if (PortIsNearRequest(pEntity->GetLod() != NULL, pEntity->GetPosition().x - gPortNearX,
                          pEntity->GetPosition().y - gPortNearY))
        gPortNearRequest[pEntity->GetModelIndex()] = 1;
}

// a read the streamer threw away, with why: the first PORT_REFUSALS_LOGGED of a run are logged
static void PortNoteRefusal(int32 index, const char *why)
{
    static int logged;
    if (logged >= PORT_REFUSALS_LOGGED)
        return;
    logged++;
    fprintf(stderr, "[streaming] refused %d (%s)%s\n", (int)index, why,
            logged == PORT_REFUSALS_LOGGED ? "; no more refusals are logged" : "");
}

bool CStreaming::PortModelLoadable(int32 index)
{
    return !PortStreamingModelBroken(index) && IsObjectInCdImage(index);
}

void CStreaming::PortStuckRequests(char *out, int size, uint32 minMs)
{
    struct Stuck
    {
        int32 index;
        uint32 age;
    } worst[4];
    int found = 0;
    int total = 0;
    uint32 now = PortNow();
    out[0] = '\0';
    for (int32 index = 0; index < NUM_RESOURCE_IDS; index++)
    {
        uint32 first = gPortFirstRequestedAt[index];
        if (first == 0)
            continue;
        if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED)
        {
            gPortFirstRequestedAt[index] = 0;
            continue;
        }
        // no longer wanted (the camera moved on): not stuck, forget it
        if ((int32)(now - gPortLastRequestedAt[index]) > 500)
        {
            gPortFirstRequestedAt[index] = 0;
            continue;
        }
        // signed throughout: a stamp is the clock | 1, a millisecond ahead of an even clock in the frame it was made
        uint32 age = (int32)(now - first) > 0 ? now - first : 0;
        if (age < minMs)
            continue;
        total++;
        // the four oldest, oldest first
        int at;
        if (found < 4)
            at = found++;
        else if (age > worst[3].age)
            at = 3;
        else
            continue;
        worst[at].index = index;
        worst[at].age = age;
        for (int i = at; i > 0 && worst[i].age > worst[i - 1].age; i--)
        {
            Stuck swap = worst[i];
            worst[i] = worst[i - 1];
            worst[i - 1] = swap;
        }
    }
    int used = 0;
    for (int i = 0; i < found && used < size - 1; i++)
    {
        int32 index = worst[i].index;
        const char *reason = "waiting for a channel";
        int32 status = ms_aInfoForModel[index].GetStatus();
        if (status == STRINFO_NOTLOADED)
            reason = "purged and re-requested";
        else if (status == STRINFO_LOADING || status == STRINFO_LOADING_LARGEFILE)
            reason = "reading";
        else if (ms_bLoadingBigModel)
            reason = "big model in progress";
        else if (ms_numPriorityRequests != 0 && !ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD))
            reason = "priority queue";
        if (index < RESOURCE_ID_TXD && status != STRINFO_LOADING)
        {
            CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
            int32 txd = pModelInfo->GetTexDictionary() + RESOURCE_ID_TXD;
            int32 anim = pModelInfo->GetAnimFileIndex();
            if (ms_aInfoForModel[txd].GetStatus() != STRINFO_LOADED)
                reason = "txd not loaded";
            else if (anim != -1 && ms_aInfoForModel[anim + RESOURCE_ID_IFP].GetStatus() != STRINFO_LOADED)
                reason = "anim not loaded";
        }
        used += snprintf(out + used, size - used, "%s%d (%s, %.1f s)", i ? ", " : "", (int)index, reason,
                         worst[i].age / 1000.0f);
    }
    if (total > found && used < size - 1)
        snprintf(out + used, size - used, " and %d more", total - found);
}

int CStreaming::PortLodWatch(char *out, int size, const CVector &posn, float radius)
{
    struct Watch
    {
        CEntity *pEntity;
        float dist;
    } near_[4];
    int found = 0;
    out[0] = '\0';
    int32 x0 = MAX((Int32)CMaths::Floor((posn.x - radius) / 50.0f + 60.0f), 0);
    int32 y0 = MAX((Int32)CMaths::Floor((posn.y - radius) / 50.0f + 60.0f), 0);
    int32 x1 = MIN((Int32)CMaths::Floor((posn.x + radius) / 50.0f + 60.0f), NUM_SECTORS_X - 1);
    int32 y1 = MIN((Int32)CMaths::Floor((posn.y + radius) / 50.0f + 60.0f), NUM_SECTORS_Y - 1);
    for (int32 sy = y0; sy <= y1; sy++)
    {
        for (int32 sx = x0; sx <= x1; sx++)
        {
            CSector &sector = CWorld::GetSector(sx, sy);
            // Phase 7G note: SA's CSector has only these two lists (every building and dummy it touches; III/VC's
            // separate single-sector lists do not exist here), so nothing is missed
            CPtrList *lists[2] = {&sector.GetOverlapBuildingPtrList(), &sector.GetOverlapDummyPtrList()};
            for (int l = 0; l < 2; l++)
            {
                for (CPtrNode *pNode = lists[l]->GetHeadPtr(); pNode; pNode = pNode->GetNextPtr())
                {
                    CEntity *pEntity = (CEntity *)pNode->GetPtr();
                    if (!pEntity->GetLod() || !pEntity->IsInCurrentArea() || !pEntity->m_nFlags.bIsVisible)
                        continue;
                    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
                    bool showing = HasModelLoaded(pEntity->GetModelIndex()) && pEntity->GetRwObject() &&
                                   pModelInfo->GetAlpha() == MI_ALPHA_OPAQUE;
                    if (showing)
                        continue;
                    CVector d = pEntity->GetPosition() - posn;
                    float dist = d.Magnitude();
                    if (dist > radius || dist > pModelInfo->GetLodDistance())
                        continue;
                    // the same entity is in the lists of every sector it overlaps
                    bool seen = false;
                    for (int i = 0; i < found; i++)
                        seen |= near_[i].pEntity == pEntity;
                    if (seen)
                        continue;
                    int at;
                    if (found < 4)
                        at = found++;
                    else if (dist < near_[3].dist)
                        at = 3;
                    else
                        continue;
                    near_[at].pEntity = pEntity;
                    near_[at].dist = dist;
                    for (int i = at; i > 0 && near_[i].dist < near_[i - 1].dist; i--)
                    {
                        Watch swap = near_[i];
                        near_[i] = near_[i - 1];
                        near_[i - 1] = swap;
                    }
                }
            }
        }
    }
    int used = 0;
    for (int i = 0; i < found && used < size - 1; i++)
    {
        CEntity *pEntity = near_[i].pEntity;
        int32 id = pEntity->GetModelIndex();
        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(id);
        int32 txd = pModelInfo->GetTexDictionary() + RESOURCE_ID_TXD;
        // IsEntityOccluded counts what it hides for [perf]: this look must not add to that
        CRenderer::PortRenderStats saved = gPortRenderStats;
        bool occluded = pEntity->IsEntityOccluded();
        gPortRenderStats = saved;
        uint32 first = gPortFirstRequestedAt[id];
        used += snprintf(out + used, size - used,
                         "[lod-watch] %d: stream %d txd %d model-rw %d entity-rw %d alpha %d onscreen %d occluded %d "
                         "dist %.1f lodDist %.0f ipl %d requested %.1f s ago\n",
                         (int)id, (int)ms_aInfoForModel[id].GetStatus(), (int)ms_aInfoForModel[txd].GetStatus(),
                         pModelInfo->GetRwObject() != NULL, pEntity->GetRwObject() != NULL, (int)pModelInfo->GetAlpha(),
                         (int)pEntity->GetIsOnScreen(), (int)occluded, near_[i].dist, pModelInfo->GetLodDistance(),
                         (int)pEntity->GetIplIndex(), first ? (int32)(PortNow() - first) / 1000.0f : -1.0f);
    }
    // Phase 7E: why 7D's New-Game log stayed silent in Jefferson. The walk above only finds HD buildings that are
    // instanced: when the stream IPL holding them is not loaded there are none in the sectors, only their LODs (which
    // have no LOD themselves and are skipped), and nothing was said. Each exterior IPL whose bounding box holds the
    // player and is not loaded is named now
    int missing = 0;
    if (CIplStore::ms_pPool)
    {
        for (int32 i = 1; i < CIplStore::GetSize() && used < size - 1; i++)
        {
            IplDef *pDef = CIplStore::ms_pPool->GetSlot(i);
            if (!pDef || pDef->interior || pDef->loaded)
                continue;
            float minX = MIN(pDef->bb.left, pDef->bb.right), maxX = MAX(pDef->bb.left, pDef->bb.right);
            float minY = MIN(pDef->bb.top, pDef->bb.bottom), maxY = MAX(pDef->bb.top, pDef->bb.bottom);
            if (posn.x < minX - radius || posn.x > maxX + radius || posn.y < minY - radius || posn.y > maxY + radius)
                continue;
            // v1.0.4 (v54): an IPL the game ignores (IplStore.cpp's LoadIpls skips it: a script's
            // REMOVE_IPL, "carter required 0 ignored 1") is meant to be out, not a streaming failure: said as info and
            // not counted, so it no longer starts the first control's LoadScene. The others count as before (the
            // LoadScene's padding loads one that is not required yet, near_request.h)
            const char *kind;
            if (pDef->ignore)
                kind = "ignored by the game (info, not counted)";
            else
            {
                kind = pDef->required ? "required and not loaded" : "not required yet (LoadScene's padding loads it)";
                missing++;
            }
            used += snprintf(out + used, size - used,
                             "[lod-watch] stream IPL %d (%.18s) not loaded within %.0f m: required %d, ignored %d: %s\n",
                             (int)i, pDef->name, radius, (int)pDef->required, (int)pDef->ignore, kind);
        }
    }
    return found + missing;
}
#endif
static CLink<CEntity *> *pCurrentRenderLink;
uint32 CStreaming::ms_memoryAvailable = 25600000;
int32 CStreaming::desiredNumVehiclesLoaded = 12;

static bool bLoadVehiclesWhenLoadingScene = true;
// the emergency services' models, by level (eLevelName), and the cop lists' bike cop after the levels. Real name
// unknown: Android has the literal
#define COP_LIST_BIKE MAX_LEVELS  // real name unknown
static int32 gCopCarList[COP_LIST_BIKE + 1] = {599, 596, 597, 598, 523};
static int32 gCopList[COP_LIST_BIKE + 1] = {283, 280, 281, 282, 284};
static int32 gAmbulanceList[MAX_LEVELS] = {-1, 416, 416, 416};
static int32 gMedicList[MAX_LEVELS] = {-1, 274, 276, 275};
static int32 gFireEngineList[MAX_LEVELS] = {-1, 407, 407, 407};
static int32 gFiremanList[MAX_LEVELS] = {-1, 277, 279, 278};
static int32 gCabDriverList[6] = {262, 261, 220, 234, 182, 206};

void CStreamingInfo::Init()
{
    SetStatus(STRINFO_NOTLOADED);
    m_nextIndex = -1;
    m_prevIndex = -1;
    m_nextModelOnCd = -1;
    m_image = 0;
    m_cdSize = 0;
    m_cdPosn = 0;
}

void CStreamingInfo::AddToList(CStreamingInfo *pListHead)
{
    int32 thisIndex = (int32)(this - ms_pArrayBase);
    int32 headIndex = (int32)(pListHead - ms_pArrayBase);

    m_nextIndex = pListHead->m_nextIndex;
    m_prevIndex = headIndex;
    pListHead->m_nextIndex = thisIndex;
    ms_pArrayBase[m_nextIndex].m_prevIndex = thisIndex;
}

void CStreamingInfo::RemoveFromList()
{
    ms_pArrayBase[m_nextIndex].m_prevIndex = m_prevIndex;
    ms_pArrayBase[m_prevIndex].m_nextIndex = m_nextIndex;
    m_nextIndex = -1;
    m_prevIndex = -1;
}

CStreamingInfo *CStreamingInfo::GetNext()
{
    if (m_nextIndex == -1)
        return NULL;
    return &ms_pArrayBase[m_nextIndex];
}

CStreamingInfo *CStreamingInfo::GetPrev()
{
    if (m_prevIndex == -1)
        return NULL;
    return &ms_pArrayBase[m_prevIndex];
}

// Android defines CStreamingInfo::SetNext and SetPrev here for SortRequests (its streaming.cpp:1594), which
// PC hasn't: the original has neither, and LINK 7.0's /OPT:NOREF keeps every function an object emits (#3736)

bool CStreamingInfo::InList()
{
    return m_nextIndex != -1;
}

uint32 CStreamingInfo::GetCdPosn()
{
    return m_cdPosn + CStreaming::ms_files[m_image].m_lsn;
}

uint32 CStreamingInfo::GetCdSize()
{
    return m_cdSize;
}

bool CStreamingInfo::GetCdPosnAndSize(uint32 &posn, uint32 &size)
{
    if (m_cdSize == 0)
        return false;
    posn = m_cdPosn + CStreaming::ms_files[m_image].m_lsn;
    size = m_cdSize;
    return true;
}

void CStreamingInfo::SetCdPosnAndSize(uint32 posn, uint32 size)
{
    m_cdPosn = posn;
    m_cdSize = size;
}

bool CStreaming::IsInitialised()
{
    return ms_bIsInitialised;
}

void CStreaming::InitImageList()
{
    for (int32 i = 0; i < NUM_STREAMING_FILES; i++)
    {
        ms_files[i].m_name[0] = '\0';
        ms_files[i].m_lsn = 0;
    }

    gGta3ImageIndex = AddImageToList("MODELS\\GTA3.IMG", true);
    gGtaIntImageIndex = AddImageToList("MODELS\\GTA_INT.IMG", true);
#if defined(PLATFORM_LINUX)
    // the mods' models go in an image of their own after the game's two. It is parsed first
    // (LoadCdDirectory) so its entries claim their models before gta3.img can
    gModLoaderImageIndex = -1;
    if (const char *modImage = PortModLoaderImageName())
        gModLoaderImageIndex = AddImageToList(modImage, true);
#endif
}

// Equivalent, and outside #ifdef NONMATCHING as InitImageList inlines it: its inlined strcpy addresses [eax + edx] in the original
// and [edx + eax] here. The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
int32 CStreaming::AddImageToList(const char *pImageName, bool bRegisterFiles)
{
#if defined(PLATFORM_LINUX)
    // v1.0.0 (v42): an image named twice keeps its one slot (case aside, as the game's file names), an image CdStream
    // cannot open takes none, and a full list is said rather than silently becoming gta3.img's (index 0)
    // v1.0.0 (v43): CFileLoader::LoadLine leaves a gta.dat line's CR LF as trailing spaces ("MODELS\BOROBUDUR.IMG "):
    // a local copy loses them and trailing dots (as Win32 does), so the duplicate check, CdStreamOpen (and ModLoader's
    // lookup behind it), ms_files and the log all see the clean name
    char trimmedName[256];
    strncpy(trimmedName, pImageName ? pImageName : "", sizeof(trimmedName) - 1);
    trimmedName[sizeof(trimmedName) - 1] = '\0';
    for (size_t len = strlen(trimmedName); len > 0 && ((unsigned char)trimmedName[len - 1] <= ' ' || trimmedName[len - 1] == '.'); len--)
        trimmedName[len - 1] = '\0';
    pImageName = trimmedName;
    for (int32 j = 0; j < NUM_STREAMING_FILES; j++)
    {
        if (ms_files[j].m_name[0] != '\0' && strcasecmp(ms_files[j].m_name, pImageName) == 0)
            return j;
    }
    for (int32 i = 0; i < NUM_STREAMING_FILES; i++)
    {
        if (ms_files[i].m_name[0] == '\0')
        {
            int32 lsn = CdStreamOpen(pImageName, false);
            if (i > 0 && lsn == 0)
            {
                fprintf(stderr, "[streaming] AddImageToList: failed to open %s\n", pImageName);
                ms_files[i].m_name[0] = '\0';
                return 0;
            }
            strncpy(ms_files[i].m_name, pImageName, sizeof(ms_files[i].m_name) - 1);
            ms_files[i].m_name[sizeof(ms_files[i].m_name) - 1] = '\0';
            ms_files[i].m_lsn = lsn;
            ms_files[i].m_bRegister = bRegisterFiles;
            return i;
        }
    }
    fprintf(stderr, "[streaming] AddImageToList: image list full (%d), cannot add %s\n", NUM_STREAMING_FILES, pImageName);
    return 0;
#else
    for (int32 i = 0; i < NUM_STREAMING_FILES; i++)
    {
        if (ms_files[i].m_name[0] == '\0')
        {
            strcpy(ms_files[i].m_name, pImageName);
            ms_files[i].m_lsn = CdStreamOpen(pImageName, false);
            ms_files[i].m_bRegister = bRegisterFiles;
            return i;
        }
    }
    return 0;
#endif
}

void CStreaming::Shutdown()
{
    CMemoryMgr::FreeAlign(ms_pStreamingBuffer[0]);
    ms_streamingBufferSize = 0;
    delete ms_pExtraObjectsDir;
}

// Equivalent, and outside #ifdef NONMATCHING as RemoveScript's copy comes from here: only the padding differs (three nops in the
// original). The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
void CStreaming::ReInit()
{
#if defined(PLATFORM_LINUX)
    // v1.0.4 (v54): a new game's requests start their clocks again, and the priority tier's wait with them
    memset(gPortMonoRequestedAt, 0, sizeof(gPortMonoRequestedAt));
    gPortInFlightWatch.Clear();
#endif
    CTheScripts::StreamedScripts.ReInitialise();
    FlushRequestList();
    DeleteAllRwObjects();
    RemoveAllUnusedModels();

    for (int32 i = 0; i < NUM_RESOURCE_IDS; i++)
    {
        if (ms_aInfoForModel[i].IsFlagSet(STRFLAG_MISSION_REQUIRED))
            SetMissionDoesntRequireModel(i);
    }

    for (int32 i = 0; i < NUM_STREAMED_SCRIPTS; i++)
        RemoveScript(i);

    ms_disableStreaming = false;
    ms_currentZoneType = -1;
    m_bBoatsNeeded = false;

    gGenerateCopsOnBikes = false;
    gDisableCopsOnBikes = false;
    gTimeBeforeChangeVehicles = 0;

    for (int32 i = MODEL_SPECIAL01; i <= MODEL_SPECIAL10; i++)
    {
        RemoveModel(i);
        CModelInfo::GetModelInfo(i)->SetModelName("");
    }
    for (int32 i = MODEL_CLOTHES01; i <= MODEL_CLOTHES01_393; i++)
    {
        RemoveModel(i);
        CModelInfo::GetModelInfo(i)->SetModelName("");
    }
    for (int32 i = MODEL_CUTOBJ01; i <= MODEL_CUTOBJ20; i++)
    {
        RemoveModel(i);
        CModelInfo::GetModelInfo(i)->SetModelName("");
    }
}

void CStreaming::UpdateMemoryUsed()
{
}

void CStreaming::Update()
{
    bool bOnSubway = false;  // the DWARF's const 0 (unused)

    g_LoadMonitor.SetTimeForThisFrame(eNumStreamingRequests, ms_numModelsRequested);

    if (TIMER_PAUSED)
        return;

    float height = TheCamera.CalculateGroundHeight(0);
    height = TheCamera.GetPosition().z - height;

#if defined(PLATFORM_LINUX)
    PortMaterialTexUpdate();
    // The renderer's loading priority (a building in front of the camera is not loaded) stops these requests until it
    // clears; while it holds, ScanSectorList asks only for unoccluded buildings in its priority sectors, the others
    // only when nothing at all is waiting. One that never clears (a model nothing can load in view) kept the rest of
    // the street on its LODs. After PORT_PRIORITY_FAIR_MS of it the scene is requested anyway: flash reads keep up
    bool portPriority = CRenderer::IsLoadingPriority();
    {
        static uint32 prioritySince;
        if (!portPriority)
            prioritySince = 0;
        else if (prioritySince == 0)
            prioritySince = PortNow() | 1;
        else if ((int32)(PortNow() - prioritySince) > PORT_PRIORITY_FAIR_MS)
        {
            portPriority = false;
            gPortEvictions.priorityFairFrames++;
        }
    }
    if (!ms_disableStreaming && !portPriority)
#else
    if (!ms_disableStreaming && !CRenderer::IsLoadingPriority())
#endif
    {
        if (height < 50.0f)
        {
            if (CRenderer::ms_bRenderOutsideTunnels)
                AddModelsToRequestList(TheCamera.GetPosition(), 0);
        }
        else if (CGame::currArea == AREA_MAIN_MAP)
            AddLodsToRequestList(TheCamera.GetPosition(), 0);
    }

    if ((CTimer::m_FrameCounter & 127) == 106)
    {
        m_bBoatsNeeded = false;
        if (TheCamera.GetPosition().z < 500.0f)
            m_bBoatsNeeded = ThePaths.IsWaterNodeNearby(TheCamera.GetPosition(), 80.0f);
    }

    if (!ms_disableStreaming && !CCutsceneMgr::IsCutsceneProcessing() && CGame::currArea == AREA_MAIN_MAP &&
        !CReplay::IsPlayingBack() && height < 50.0f)
    {
        StreamVehiclesAndPeds_Always(FindPlayerCoors());
        if (!IsVeryBusy())
        {
            StreamVehiclesAndPeds();
            StreamZoneModels(FindPlayerCoors());
        }
    }

    LoadRequestedModels();
#if defined(PLATFORM_LINUX)
    PortStreamingCatchUp();
    if (ms_numModelsRequested > gPortEvictions.pendingPeak)
        gPortEvictions.pendingPeak = ms_numModelsRequested;
#endif

    const CVector playerPosn = FindPlayerCoors();

    if (CWorld::Players[0].pRemoteVehicle)
    {
        CColStore::AddCollisionNeededAtPosn(playerPosn);
        CColStore::LoadCollision(CWorld::Players[0].pRemoteVehicle->GetPosition(), false);
        CColStore::EnsureCollisionIsInMemory(CWorld::Players[0].pRemoteVehicle->GetPosition());
        CIplStore::AddIplsNeededAtPosn(playerPosn);
        CIplStore::LoadIpls(CWorld::Players[0].pRemoteVehicle->GetPosition(), false);
        CIplStore::EnsureIplsAreInMemory(CWorld::Players[0].pRemoteVehicle->GetPosition());
    }
    else
    {
        CColStore::LoadCollision(playerPosn, false);
        CColStore::EnsureCollisionIsInMemory(playerPosn);
        CIplStore::LoadIpls(playerPosn, false);
        CIplStore::EnsureIplsAreInMemory(playerPosn);
    }

#if defined(PLATFORM_LINUX)
    gPortEvictions.pendingBeforePurge = ms_numModelsRequested;
    if (ms_numModelsRequested > gPortEvictions.pendingBeforePurgePeak)
        gPortEvictions.pendingBeforePurgePeak = ms_numModelsRequested;
#endif
    if (ms_bEnableRequestListPurge)
        PurgeRequestList();
}

void CStreaming::PurgeRequestList()
{
    CStreamingInfo *pToDelete;
    CStreamingInfo *pPrev;
    int32 index;

    pToDelete = ms_pEndRequestedList->GetPrev();
    while (pToDelete != ms_pStartRequestedList)
    {
        index = (int32)(pToDelete - ms_aInfoForModel);
        pPrev = pToDelete->GetPrev();
        if (!pToDelete->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD |
                                  STRFLAG_PRIORITY_LOAD))
#if defined(PLATFORM_LINUX)
        {
            // Only what the game stopped asking for goes. PC's purge drops every request each frame and counts on the
            // next frame asking again; when it doesn't (the loading priority above, a building judged occluded), a
            // model waiting for its TXD lost its place, and the TXD read in flight was thrown away when it ended
            // (ConvertBufferToObject's IsTxdUsedByRequestedModels): another trip of the read order up to the end of
            // gta3.img, where GTA IND keeps jeffers4_lae.txd and laeroads2s.txd
            if ((int32)(PortNow() - gPortLastRequestedAt[index]) < PORT_PURGE_KEEP_MS)
                gPortEvictions.purgeKept++;
            else
                RemoveModel(index);
        }
#else
            RemoveModel(index);
#endif
        pToDelete = pPrev;
    }
}

bool CStreaming::IsVeryBusy()
{
    return (CRenderer::IsLoadingPriority() || ms_numModelsRequested > 5) ? TRUE : FALSE;
}

void CStreaming::UpdateForAnimViewer()
{
    AddModelsToRequestList(CVector(0.0f, 0.0f, 0.0f), 0);
    LoadRequestedModels();
    sprintf(gString, "Requested %d, memory size %dK\n", ms_numModelsRequested, 2 * ms_memoryUsed);
}

void CStreaming::RetryLoadFile(int32 ch)
{
    int32 cdStreamStatus;

    CPad::StopPadsShaking();

    if (ms_channelError != -1)
        CLoadingScreen::Pause();

    while (ms_channelError != -1)
    {
        switch (ms_channel[ch].status)
        {
        case STATUS_ERROR:
            ms_channel[ch].attempts++;
            cdStreamStatus = CdStreamGetStatus(ch);
            if (cdStreamStatus == CDSTREAM_STATUS_READING)
            {
                cdStreamStatus = CdStreamGetStatus(ch);
                if (cdStreamStatus == CDSTREAM_STATUS_READING)
                    break;
            }
            else if (cdStreamStatus == CDSTREAM_STATUS_QUEUED)
                break;
        case STATUS_IDLE:
            CdStreamRead(ch, ms_pStreamingBuffer[ch], ms_channel[ch].loadStart, ms_channel[ch].loadSize);
            ms_channel[ch].status = STATUS_LOADING;
            ms_channel[ch].loadTime = -600;
            break;
        case STATUS_LOADING:
            if (ProcessLoadingChannel(ch))
            {
                if (ms_channel[ch].status == STATUS_LOADING_LARGEFILE)
                    ProcessLoadingChannel(ch);
                ms_channelError = -1;
            }
            break;
        default:
            break;
        }
    }

    CLoadingScreen::Continue();
}

int32 CStreaming::GetDiscInDrive()
{
    int32 status = CdStreamGetStatus(0);

    if (ms_channel[0].status == STATUS_LOADING)
    {
        CdStreamSync(0);
        ProcessLoadingChannel(0);
    }

    if (ms_channel[0].status == STATUS_LOADING_LARGEFILE)
        ProcessLoadingChannel(0);

    // a switch: libGTASA's compare is at the keyword's column (930:2) and CdStreamRead one level deeper (933:3)
    switch (status)
    {
    case 0:
        CdStreamRead(0, ms_pStreamingBuffer[0], 0, 1);
        return 0;
    }
    return -1;
}

void CStreaming::AddModelsToRequestList(const CVector &posn, uint32 reqFlag)
{
    float MinX, MinY, MaxX, MaxY;
    Int32 nLeft, nBottom, nRight, nTop, nMiddleX, nMiddleY, nDistX, nDistY;
    Int32 LoopX, LoopY;
    float radius;

    radius = 80.0f;
    if (CGame::currArea != AREA_MAIN_MAP)
        radius = 40.0f;

    MinX = posn.x - radius;
    MaxX = posn.x + radius;
    MinY = posn.y - radius;
    MaxY = posn.y + radius;

    int32 visAreaSector = radius / 50.0f;

    nMiddleX = SECTOR_FROM_COORD(posn.x);
    nMiddleY = SECTOR_FROM_COORD(posn.y);
    nLeft = MAX((Int32)CMaths::Floor(MinX / 50.0f + 60.0f), 0);
    nBottom = MAX((Int32)CMaths::Floor(MinY / 50.0f + 60.0f), 0);
    nRight = MIN((Int32)CMaths::Floor(MaxX / 50.0f + 60.0f), NUM_SECTORS_X - 1);
    nTop = MIN((Int32)CMaths::Floor(MaxY / 50.0f + 60.0f), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();
#if defined(PLATFORM_LINUX)
    // Phase 7G: what this scan asks for on the main map is the near tier (GetNextFileOnCd)
    gPortMarkNear = CGame::currArea == AREA_MAIN_MAP;
    gPortNearX = posn.x;
    gPortNearY = posn.y;
#endif

    nDistY = nBottom - nMiddleY;
    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        nDistX = nLeft - nMiddleX;
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CSector &sector = CWorld::GetSector(LoopX, LoopY);
            CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);
            if (nDistX * nDistX + nDistY * nDistY <= (visAreaSector - 1) * (visAreaSector - 1))
            {
                ProcessEntitiesInSectorList(sector.GetOverlapBuildingPtrList(), reqFlag);
                ProcessEntitiesInSectorList(rsector.GetOverlapObjectPtrList(), reqFlag);
                ProcessEntitiesInSectorList(sector.GetOverlapDummyPtrList(), reqFlag);
            }
            else if (nDistX * nDistX + nDistY * nDistY <= (visAreaSector + 2) * (visAreaSector + 2))
            {
                ProcessEntitiesInSectorList(sector.GetOverlapBuildingPtrList(), posn.x, posn.y, MinX, MinY, MaxX, MaxY,
                                            radius, reqFlag);
                ProcessEntitiesInSectorList(rsector.GetOverlapObjectPtrList(), posn.x, posn.y, MinX, MinY, MaxX, MaxY,
                                            radius, reqFlag);
                ProcessEntitiesInSectorList(sector.GetOverlapDummyPtrList(), posn.x, posn.y, MinX, MinY, MaxX, MaxY,
                                            radius, reqFlag);
            }
            nDistX++;
        }
        nDistY++;
    }
#if defined(PLATFORM_LINUX)
    gPortMarkNear = false;
#endif
}

void CStreaming::ProcessEntitiesInSectorList(CPtrList &list, float CenterX, float CenterY, float MinX, float MinY,
                                             float MaxX, float MaxY, float radius, uint32 reqFlag)
{
    float DistanceSqr;
    CBaseModelInfo *pModelInfo;
    CTimeInfo *pTimeInfo;
    float maxDist;
    float radiusSqr = radius * radius;

    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
            continue;
        pEntity->SetScanCode(CWorld::GetCurrentScanCode());

        if (!CStreaming::HasModelLoaded(pEntity->GetModelIndex()) && !pEntity->m_nFlags.bStreamingDontDelete &&
            pEntity->IsInCurrentArea() && !pEntity->m_nFlags.bDontStream && pEntity->m_nFlags.bIsVisible)
        {
            pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
            pTimeInfo = pModelInfo->GetTimeInfo();
            if (pTimeInfo && !CClock::GetIsTimeInRange(pTimeInfo->GetTimeOn(), pTimeInfo->GetTimeOff()))
                continue;

            maxDist = pModelInfo->GetLodDistance();
            maxDist = CMaths::Min(radiusSqr, maxDist * maxDist);

            if (pEntity->GetPosition().x > MinX && pEntity->GetPosition().x < MaxX && pEntity->GetPosition().y > MinY &&
                pEntity->GetPosition().y < MaxY)
            {
                DistanceSqr = (CenterX - pEntity->GetPosition().x) * (CenterX - pEntity->GetPosition().x) +
                              (CenterY - pEntity->GetPosition().y) * (CenterY - pEntity->GetPosition().y);
                if (DistanceSqr < maxDist)
                {
                    if (pModelInfo->GetRwObject() && !pEntity->GetRwObject())
                        pEntity->CreateRwObject();
                    RequestModel(pEntity->GetModelIndex(), reqFlag);
#if defined(PLATFORM_LINUX)
                    PortMaybeMarkNear(pEntity);
#endif
                }
            }
        }
    }
}

void CStreaming::ProcessEntitiesInSectorList(CPtrList &list, uint32 reqFlag)
{
    CBaseModelInfo *pModelInfo;
    CTimeInfo *pTimeInfo;

    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
            continue;
        pEntity->SetScanCode(CWorld::GetCurrentScanCode());

        // One condition, an operand per line: the columns of its first two lines fit
        // `if(!CStreaming::HasModelLoaded(pEntity->GetModelIndex()) &&` and
        // `!pEntity->m_nFlags.bStreamingDontDelete &&` exactly; IsInCurrentArea is called on the third line, the
        // bitfields are tested on the fourth.
        if (!CStreaming::HasModelLoaded(pEntity->GetModelIndex()) && !pEntity->m_nFlags.bStreamingDontDelete &&
            pEntity->IsInCurrentArea() && !pEntity->m_nFlags.bDontStream && pEntity->m_nFlags.bIsVisible)
        {
            pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
            pTimeInfo = pModelInfo->GetTimeInfo();
            if (pTimeInfo && !CClock::GetIsTimeInRange(pTimeInfo->GetTimeOn(), pTimeInfo->GetTimeOff()))
                continue;

            if (pModelInfo->GetRwObject() && !pEntity->GetRwObject())
                pEntity->CreateRwObject();
            RequestModel(pEntity->GetModelIndex(), reqFlag);
#if defined(PLATFORM_LINUX)
            PortMaybeMarkNear(pEntity);
#endif
        }
    }
}

void CStreaming::AddLodsToRequestList(const CVector &posn, uint32 reqFlag)
{
    float MinX, MinY, MaxX, MaxY;
    Int32 nLeft, nBottom, nRight, nTop, nMiddleX, nMiddleY, nDistX, nDistY;
    Int32 LoopX, LoopY;
    float radius = CRenderer::ms_fFarClipPlane;

    MinX = posn.x - radius;
    MaxX = radius + posn.x;
    MinY = posn.y - radius;
    MaxY = radius + posn.y;

    int32 visAreaSector;

    nLeft = MAX((Int32)(MinX / 200.0f + 15.0f), 0);
    nBottom = MAX((Int32)(MinY / 200.0f + 15.0f), 0);
    nRight = MIN((Int32)(MaxX / 200.0f + 15.0f), NUM_LOD_SECTORS_X - 1);
    nTop = MIN((Int32)(MaxY / 200.0f + 15.0f), NUM_LOD_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            ProcessEntitiesInSectorList(CWorld::GetLodPtrList(LoopX, LoopY), posn.x, posn.y, MinX, MinY, MaxX, MaxY,
                                        radius, reqFlag);
        }
    }
}

void CStreaming::InstanceLoadedModels(const CVector &posn)
{
    float MinX, MinY, MaxX, MaxY;
    Int32 nLeft, nBottom, nRight, nTop, nMiddleX, nMiddleY;
    Int32 LoopX, LoopY;
    float radius;

    radius = 80.0f;
    if (CGame::currArea != AREA_MAIN_MAP)
        radius = 40.0f;

    MinX = posn.x - radius;
    MaxX = posn.x + radius;
    MinY = posn.y - radius;
    MaxY = posn.y + radius;

    nMiddleX = SECTOR_FROM_COORD(posn.x);
    nMiddleY = SECTOR_FROM_COORD(posn.y);
    nLeft = MAX((Int32)CMaths::Floor(MinX / 50.0f + 60.0f), 0);
    nBottom = MAX((Int32)CMaths::Floor(MinY / 50.0f + 60.0f), 0);
    nRight = MIN((Int32)CMaths::Floor(MaxX / 50.0f + 60.0f), NUM_SECTORS_X - 1);
    nTop = MIN((Int32)CMaths::Floor(MaxY / 50.0f + 60.0f), NUM_SECTORS_Y - 1);

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CSector &sector = CWorld::GetSector(LoopX, LoopY);
            CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);
            InstanceLoadedModelsInSectorList(sector.GetOverlapBuildingPtrList());
            InstanceLoadedModelsInSectorList(rsector.GetOverlapObjectPtrList());
            InstanceLoadedModelsInSectorList(sector.GetOverlapDummyPtrList());
        }
    }
}

void CStreaming::InstanceLoadedModelsInSectorList(CPtrList &list)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->IsInCurrentArea() && !pEntity->GetRwObject())
            pEntity->CreateRwObject();
    }
}

bool CStreaming::IsObjectInCdImage(int32 index)
{
    uint32 posn, size;
    return ms_aInfoForModel[index].GetCdPosnAndSize(posn, size);
}

void CStreaming::RequestModel(int32 index, int32 flags)
{
    // FAKEMATCH (#4349): an invented dead call (rqa's), which only steers RequestAnimations' copy to its place. cl
    // holds the first precompiled partner of RequestModel's call cycle that it references: this makes that RequestIpl,
    // so RequestAnimations' copy comes out in the head run, as the original's (407120). C2 deletes it: the same bytes
    if (0)
        RequestIpl(index, flags);
#if defined(PLATFORM_LINUX)
    if (PortStreamingModelBroken(index))
        return;
    if (ms_aInfoForModel[index].GetStatus() != STRINFO_LOADED)
        PortNoteRequested(index);
#endif
    if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADREQUESTED)
    {
        if ((flags & STRFLAG_PRIORITY_LOAD) && !ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD))
        {
            ms_numPriorityRequests++;
            ms_aInfoForModel[index].SetFlag(STRFLAG_PRIORITY_LOAD);
        }
    }
    else if (ms_aInfoForModel[index].GetStatus() != STRINFO_NOTLOADED)
        flags &= ~STRFLAG_PRIORITY_LOAD;

    ms_aInfoForModel[index].SetFlag(flags);

    if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED)
    {
        if (ms_aInfoForModel[index].InList())
        {
            ms_aInfoForModel[index].RemoveFromList();
            if (index >= RESOURCE_ID_TXD || (CModelInfo::GetModelInfo(index)->GetModelType() != MI_TYPE_PED &&
                                             CModelInfo::GetModelInfo(index)->GetModelType() != MI_TYPE_VEHICLE))
            {
                if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
                    ms_aInfoForModel[index].AddToList(ms_pStartLoadedList);
            }
        }
    }
    else if (ms_aInfoForModel[index].GetStatus() != STRINFO_LOADING &&
             ms_aInfoForModel[index].GetStatus() != STRINFO_LOADREQUESTED &&
             ms_aInfoForModel[index].GetStatus() != STRINFO_LOADING_LARGEFILE)
    {
        if (ms_aInfoForModel[index].GetStatus() == STRINFO_NOTLOADED)
        {
            if (index < RESOURCE_ID_TXD)
            {
                CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
                RequestTxd(pModelInfo->GetTexDictionary(), flags);
                int32 animFileIndex = pModelInfo->GetAnimFileIndex();
                if (animFileIndex != -1)
                    RequestAnimations(animFileIndex, STRFLAG_FORCE_LOAD);
            }
            else if (index < RESOURCE_ID_COL)
            {
                int32 parent = CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD);
                if (parent != -1)
                    RequestTxd(parent, flags);
            }
            ms_aInfoForModel[index].AddToList(ms_pStartRequestedList);
            ms_numModelsRequested++;
            if (flags & STRFLAG_PRIORITY_LOAD)
                ms_numPriorityRequests++;
        }
        ms_aInfoForModel[index].ClearFlags();
        ms_aInfoForModel[index].SetFlag(flags);
        ms_aInfoForModel[index].SetStatus(STRINFO_LOADREQUESTED);
    }
}

void CStreaming::RemoveModel(int32 index)
{
#if defined(PLATFORM_LINUX)
    gPortNearRequest[index] = 0;  // Phase 7G: a removed request leaves the near tier (FlushRequestList comes here too)
#endif
    if (ms_aInfoForModel[index].GetStatus() == STRINFO_NOTLOADED)
        return;

    if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED)
    {
        if (index < RESOURCE_ID_TXD)
        {
#if defined(PLATFORM_LINUX)
            PortMaterialTexOnModelRemoved((int)index);
#endif
            CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
            pModelInfo->DeleteRwObject();
            if (pModelInfo->GetModelType() == MI_TYPE_PED)
            {
                for (int32 i = 0; i < MAX_PEDS_LOADED; i++)
                {
                    if (ms_pedsLoaded[i] == index)
                    {
                        ms_pedsLoaded[i] = -1;
                        ms_numPedsLoaded--;
                    }
                }
            }
            if (pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
                RemoveCarModel(index);
        }
        else if (index < RESOURCE_ID_COL)
            CTxdStore::RemoveTxd(index - RESOURCE_ID_TXD);
        else if (index < RESOURCE_ID_IPL)
            CColStore::RemoveCol(index - RESOURCE_ID_COL);
        else if (index < RESOURCE_ID_DAT)
            CIplStore::RemoveIpl(index - RESOURCE_ID_IPL);
        else if (index < RESOURCE_ID_IFP)
            ThePaths.UnLoadPathFindData(index - RESOURCE_ID_DAT);
        else if (index < RESOURCE_ID_RRR)
            CAnimManager::RemoveAnimBlock(index - RESOURCE_ID_IFP);
        else if (index < RESOURCE_ID_SCM)
        {
        }
        else
            CTheScripts::StreamedScripts.RemoveStreamedScriptFromMemory(index - RESOURCE_ID_SCM);

        ms_memoryUsed -= ms_aInfoForModel[index].GetCdSize() * CDSTREAM_SECTOR_SIZE;
    }

    if (ms_aInfoForModel[index].InList())
    {
        if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADREQUESTED)
        {
            ms_numModelsRequested--;
            if (ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD))
            {
                ms_aInfoForModel[index].ClearFlag(STRFLAG_PRIORITY_LOAD);
                ms_numPriorityRequests--;
            }
        }
        ms_aInfoForModel[index].RemoveFromList();
    }
    else if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADING)
    {
        for (int32 i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
        {
            if (ms_channel[0].currentLoading[i] == index)
                ms_channel[0].currentLoading[i] = -1;
            if (ms_channel[1].currentLoading[i] == index)
                ms_channel[1].currentLoading[i] = -1;
        }
    }

    if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADING_LARGEFILE)
    {
        if (index < RESOURCE_ID_TXD)
            RpClumpGtaCancelStream();
        else if (index < RESOURCE_ID_COL)
            CTxdStore::RemoveTxd(index - RESOURCE_ID_TXD);
        else if (index < RESOURCE_ID_IPL)
            CColStore::RemoveCol(index - RESOURCE_ID_COL);
        else if (index < RESOURCE_ID_DAT)
            CIplStore::RemoveIpl(index - RESOURCE_ID_IPL);
        else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
            CAnimManager::RemoveAnimBlock(index - RESOURCE_ID_IFP);
        else if (index >= RESOURCE_ID_SCM)
            CTheScripts::StreamedScripts.RemoveStreamedScriptFromMemory(index - RESOURCE_ID_SCM);
    }

    ms_aInfoForModel[index].SetStatus(STRINFO_NOTLOADED);
}

void CStreaming::RequestVehicleUpgrade(int32 modelId, int32 flags)
{
    RequestModel(modelId, flags);

    int32 otherModelId = CVehicleModelInfo::GetLinkedUpgradeList().FindOtherUpgrade(modelId);
    if (otherModelId != -1)
        RequestModel(otherModelId, flags);
}

bool CStreaming::HasVehicleUpgradeLoaded(int32 modelId)
{
    bool hasLoaded = HasModelLoaded(modelId);

    if (hasLoaded)
    {
        Int32 otherModelId = CVehicleModelInfo::GetLinkedUpgradeList().FindOtherUpgrade(modelId);
        if (otherModelId != -1)
            hasLoaded = HasModelLoaded(otherModelId);
    }
    return hasLoaded;
}

// Android's, with the PC's TXD arm and txd references written from the asm. size is the sector count and the byte
// length is `size * CDSTREAM_SECTOR_SIZE` at each use, as libGTASA's location list has it (`size` in r1 for the GetCdSize() load only).
// The `index >= RESOURCE_ID_TXD &&` that vanishes from the bytes keeps the parent's CTxdStore::GetTxd a call (the copy
// at 408340): the logging compiler scores that site weighted=100 with it and 64 without, against inlT=74. Android's
// pHasLoaded in the model arm's tail gives `mov al, [flags]; test al, 6; lea ecx, [info]` and the colouring order
// (pStream edi, the byte length ebp, index * 20 ebx), and in the tail's SetStatus it keeps the status store ahead of
// the GetCdSize() load. cl also emits the inline copies of CBaseModelInfo::SetAlpha and
// CAnimManager::GetAnimationBlock (406df0, 406f90) for this function.
// 2026-11-17: the TXD arm is written like the model arm, the parent test's failure as the else of the success path.
// The early return ahead of the flags test is gone; with this shape the second arm's IsFlagSet/AddToList also
// takes Android's pHasLoaded. pHasLoaded at the RequestModel and GetCdSize() sites still spills it to a stack slot
bool CStreaming::ConvertBufferToObject(char *pBuffer, int32 index, int32 ch)
{
    CBaseModelInfo *pModelInfo;
    CStreamingInfo *pHasLoaded = &ms_aInfoForModel[index];
    RwMemory memInfo;
    int32 size;
    bool fail = false, rt;  // fail is unused (libGTASA's DWARF: const 0)

    size = pHasLoaded->GetCdSize();
    memInfo.start = (RwUInt8 *)pBuffer;
    memInfo.length = size * CDSTREAM_SECTOR_SIZE;

    RwStream *pStream = _rwStreamInitialize(&gStreamingStream, FALSE, rwSTREAMMEMORY, rwSTREAMREAD, &memInfo);

    if (index < RESOURCE_ID_TXD)
    {
        pModelInfo = CModelInfo::GetModelInfo(index);
        int32 animBlockIndex = pModelInfo->GetAnimFileIndex();

#if defined(PLATFORM_LINUX)
        // v1.0.4 (v54): no TXD slot to load it with (CTxdStore::GetTxd has no check)
        if (!PortTxdSlotValid(pModelInfo->GetTexDictionary()))
        {
            gPortStream.invalidSlot++;
            PortStreamingMarkBroken(index, "its TXD slot is outside the TXD pool");
            RemoveModel(index);
            RwStreamClose(pStream, &memInfo);
            return false;
        }
#endif
        if (CTxdStore::GetTxd(pModelInfo->GetTexDictionary()) &&
            (animBlockIndex == -1 || CAnimManager::GetAnimationBlock(animBlockIndex)->m_loaded))
        {
            CTxdStore::AddRef(pModelInfo->GetTexDictionary());
            if (animBlockIndex != -1)
                CAnimManager::AddAnimBlockRef(animBlockIndex);

            CTxdStore::SetCurrentTxd(pModelInfo->GetTexDictionary());
#if defined(PLATFORM_LINUX)
            PortMaterialTexBeginModel((int)index, (int)pModelInfo->GetTexDictionary());
#endif

            if (pModelInfo->GetRwModelType() == rpATOMIC)
            {
                RtDict *pUVDict = NULL;
                RwChunkHeaderInfo chunkHeader;

                RwStreamReadChunkHeaderInfo(pStream, &chunkHeader);
                if (chunkHeader.type == rwID_UVANIMDICT)
                {
                    pUVDict = RtDictSchemaStreamReadDict(&_rpUVAnimDictSchema, pStream);
                    RtDictSchemaSetCurrentDict(&_rpUVAnimDictSchema, pUVDict);
                }
                RwStreamClose(pStream, &memInfo);
                RwStream *pStream =
                    _rwStreamInitialize(&gStreamingStream, FALSE, rwSTREAMMEMORY, rwSTREAMREAD, &memInfo);
                rt = CFileLoader::LoadAtomicFile(pStream, index);
                if (pUVDict)
                    RtDictDestroy(pUVDict);
            }
            else
            {
                if (pModelInfo->GetModelType() == MI_TYPE_PED)
                {
                }
                rt = CFileLoader::LoadClumpFile(pStream, index);
            }
#if defined(PLATFORM_LINUX)
            PortMaterialTexEndModel();
            // the file itself failed, not the vehicle list being full below
            bool portFileFailed = !rt;
#endif

            if (ms_aInfoForModel[index].GetStatus() != STRINFO_LOADING_LARGEFILE)
            {
                CTxdStore::RemoveRefWithoutDelete(pModelInfo->GetTexDictionary());
                if (animBlockIndex != -1)
                    CAnimManager::RemoveAnimBlockRefWithoutDelete(animBlockIndex);
                if (rt && pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
                    rt = AddToLoadedVehiclesList(index);
            }

            if (!rt)
            {
#if defined(PLATFORM_LINUX)
                PortNoteRefusal(index, portFileFailed ? "file failed" : "vehicle list full");
#endif
                RemoveModel(index);
#if defined(PLATFORM_LINUX)
                // a broken file is not read again and again (PortStreamingNoteLoad)
                if (!(portFileFailed ? PortStreamingNoteLoad(index, true) : PortStreamingModelBroken(index)))
#endif
                // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2832).
                // ms_aInfoForModel[index] for Android's pHasLoaded, which then takes a stack slot
                RequestModel(index, ms_aInfoForModel[index].GetFlags());
                RwStreamClose(pStream, &memInfo);
                return false;
            }
#if defined(PLATFORM_LINUX)
            PortStreamingNoteLoad(index, false);
#endif
        }
        else
        {
#if defined(PLATFORM_LINUX)
            PortNoteRefusal(index, CTxdStore::GetTxd(pModelInfo->GetTexDictionary()) ? "anim not loaded" : "txd missing");
            if (!CTxdStore::GetTxd(pModelInfo->GetTexDictionary()))
                gPortStream.txdMissing++;
            gPortStream.reread++;
#endif
            RemoveModel(index);
            // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2832).
            // ms_aInfoForModel[index] for Android's pHasLoaded, which then takes a stack slot
            RequestModel(index, ms_aInfoForModel[index].GetFlags());
            RwStreamClose(pStream, &memInfo);
            return false;
        }
    }
    else if (index >= RESOURCE_ID_TXD && index < RESOURCE_ID_COL)
    {
        int32 txd = index - RESOURCE_ID_TXD;
#if defined(PLATFORM_LINUX)
        // v1.0.4 (v54): a slot the pool does not hold, or a parent outside it
        if (!PortTxdSlotValid(txd) ||
            (CTxdStore::GetParentTxdSlot(txd) != -1 && !PortTxdSlotValid(CTxdStore::GetParentTxdSlot(txd))))
        {
            gPortStream.invalidSlot++;
            PortStreamingMarkBroken(index, "a TXD slot or its parent outside the TXD pool");
            RemoveModel(index);  // a TXD being read: RemoveModel does not touch the TXD store for it
            RwStreamClose(pStream, &memInfo);
            return false;
        }
#endif
        int32 parent = CTxdStore::GetParentTxdSlot(txd);

        if (parent == -1 || CTxdStore::GetTxd(parent))
        {
            if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED |
                                                   STRFLAG_FORCE_LOAD) &&
                !IsTxdUsedByRequestedModels(txd))
            {
#if defined(PLATFORM_LINUX)
                PortNoteRefusal(index, "txd not used by requested models");
#endif
                RemoveModel(index);
                RwStreamClose(pStream, &memInfo);
                return false;
            }
            if (ms_bLoadingBigModel)
            {
                rt = CTxdStore::StartLoadTxd(txd, pStream);
                if (rt)
                    ms_aInfoForModel[index].SetStatus(STRINFO_LOADING_LARGEFILE);
            }
            else
                rt = CTxdStore::LoadTxd(txd, pStream);

            if (!rt)
            {
#if defined(PLATFORM_LINUX)
                PortNoteRefusal(index, "txd file failed");
                gPortStream.txdFileFailed++;
                gPortStream.reread++;
#endif
                RemoveModel(index);
                RequestModel(index, ms_aInfoForModel[index].GetFlags());
                RwStreamClose(pStream, &memInfo);
                return false;
            }
        }
        else
        {
#if defined(PLATFORM_LINUX)
            PortNoteRefusal(index, "parent txd missing");
            gPortStream.parentMissing++;
            gPortStream.reread++;
#endif
            RemoveModel(index);
            RequestModel(index, ms_aInfoForModel[index].GetFlags());
            RwStreamClose(pStream, &memInfo);
            return false;
        }
    }
    else if (index >= RESOURCE_ID_COL && index < RESOURCE_ID_IPL)
    {
        if (!CColStore::LoadCol(index - RESOURCE_ID_COL, (uint8 *)pBuffer, size * CDSTREAM_SECTOR_SIZE))
        {
            RemoveModel(index);
            // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2832).
            // ms_aInfoForModel[index] for Android's pHasLoaded, which then takes a stack slot
            RequestModel(index, ms_aInfoForModel[index].GetFlags());
            RwStreamClose(pStream, &memInfo);
            return false;
        }
    }
    else if (index >= RESOURCE_ID_IPL && index < RESOURCE_ID_DAT)
    {
        if (!CIplStore::LoadIpl(index - RESOURCE_ID_IPL, (uint8 *)pBuffer, size * CDSTREAM_SECTOR_SIZE))
        {
            RemoveModel(index);
            // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2832).
            // ms_aInfoForModel[index] for Android's pHasLoaded, which then takes a stack slot
            RequestModel(index, ms_aInfoForModel[index].GetFlags());
            RwStreamClose(pStream, &memInfo);
            return false;
        }
    }
    else if (index >= RESOURCE_ID_DAT && index < RESOURCE_ID_IFP)
    {
        ThePaths.LoadPathFindData(pStream, index - RESOURCE_ID_DAT);
    }
    else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
    {
        if (!pHasLoaded->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD) &&
            !AreAnimsUsedByRequestedModels(index - RESOURCE_ID_IFP))
        {
#if defined(PLATFORM_LINUX)
            PortNoteRefusal(index, "anims not used by requested models");
#endif
            RemoveModel(index);
            RwStreamClose(pStream, &memInfo);
            return false;
        }
        CAnimManager::LoadAnimFile(pStream, true, NULL);
        CAnimManager::CreateAnimAssocGroups();
    }
    else if (index >= RESOURCE_ID_RRR && index < RESOURCE_ID_SCM)
    {
        CVehicleRecording::Load(pStream, index - RESOURCE_ID_RRR, size * CDSTREAM_SECTOR_SIZE);
    }
    else if (index >= RESOURCE_ID_SCM)
    {
        CTheScripts::StreamedScripts.LoadStreamedScript(pStream, index - RESOURCE_ID_SCM);
    }

    RwStreamClose(pStream, &memInfo);

    if (index < RESOURCE_ID_TXD)
    {
        if (pModelInfo->GetModelType() != MI_TYPE_VEHICLE && pModelInfo->GetModelType() != MI_TYPE_PED)
        {
            CAtomicModelInfo *pAtomicModelInfo = pModelInfo->AsAtomicModelInfoPtr();
            if (pAtomicModelInfo)
            {
                if (pHasLoaded->GetFlags() & (STRFLAG_LOADSCENE | STRFLAG_MISSION_REQUIRED))
                    pAtomicModelInfo->SetAlpha(255);
                else
                    pAtomicModelInfo->SetAlpha(0);
            }
            if (!pHasLoaded->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
                pHasLoaded->AddToList(ms_pStartLoadedList);
        }
    }
    else if (index < RESOURCE_ID_COL || (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR) ||
             index >= RESOURCE_ID_SCM)
    {
        if (!pHasLoaded->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
            pHasLoaded->AddToList(ms_pStartLoadedList);
    }

    if (pHasLoaded->GetStatus() != STRINFO_LOADING_LARGEFILE)
    {
#if defined(PLATFORM_LINUX)
        PortNoteLoaded(index);
#endif
        pHasLoaded->SetStatus(STRINFO_LOADED);
        // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2832).
        // ms_aInfoForModel[index] for Android's pHasLoaded, which then takes a stack slot
        ms_memoryUsed += ms_aInfoForModel[index].GetCdSize() * CDSTREAM_SECTOR_SIZE;
    }

    return true;
}

bool CStreaming::FinishLoadingLargeFile(char *pBuffer, int32 index)
{
    RwMemory memInfo;
    bool fail = false, rt;  // fail is unused (libGTASA's DWARF: const 0)
    CBaseModelInfo *pModelInfo;

    if (ms_aInfoForModel[index].GetStatus() != STRINFO_LOADING_LARGEFILE)
    {
        if (index < RESOURCE_ID_TXD)
            CModelInfo::GetModelInfo(index)->RemoveRef();
        return false;
    }

    memInfo.start = (RwUInt8 *)pBuffer;
    memInfo.length = ms_aInfoForModel[index].GetCdSize() * CDSTREAM_SECTOR_SIZE;

    RwStream *pStream = _rwStreamInitialize(&gStreamingStream, FALSE, rwSTREAMMEMORY, rwSTREAMREAD, &memInfo);

    if (index < RESOURCE_ID_TXD)
    {
        pModelInfo = CModelInfo::GetModelInfo(index);
        CTxdStore::SetCurrentTxd(pModelInfo->GetTexDictionary());
#if defined(PLATFORM_LINUX)
        PortMaterialTexBeginModel((int)index, (int)pModelInfo->GetTexDictionary());
#endif
        rt = CFileLoader::FinishLoadClumpFile(pStream, index);
#if defined(PLATFORM_LINUX)
        PortMaterialTexEndModel();
#endif
        if (rt)
            rt = AddToLoadedVehiclesList(index);
        pModelInfo->RemoveRef();
        CTxdStore::RemoveRefWithoutDelete(pModelInfo->GetTexDictionary());
        if (pModelInfo->GetAnimFileIndex() != -1)
            CAnimManager::RemoveAnimBlockRefWithoutDelete(pModelInfo->GetAnimFileIndex());
    }
    else if (index < RESOURCE_ID_COL)
    {
        CTxdStore::AddRef(index - RESOURCE_ID_TXD);
        rt = CTxdStore::FinishLoadTxd(index - RESOURCE_ID_TXD, pStream);
        CTxdStore::RemoveRefWithoutDelete(index - RESOURCE_ID_TXD);
    }

    RwStreamClose(pStream, &memInfo);

#if defined(PLATFORM_LINUX)
    PortNoteLoaded(index);
#endif
    ms_aInfoForModel[index].SetStatus(STRINFO_LOADED);
    ms_memoryUsed += ms_aInfoForModel[index].GetCdSize() * CDSTREAM_SECTOR_SIZE;

    if (!rt)
    {
        RemoveModel(index);
        RequestModel(index, ms_aInfoForModel[index].GetFlags());
        return false;
    }

    return true;
}

bool CStreaming::ProcessLoadingChannel(int32 ch)
{
    int32 status = CdStreamGetStatus(ch);
    int32 index;
    int32 i;
    int32 size;
    int32 txd;

    if (status == 0)
    {
#if defined(PLATFORM_LINUX)
        // v1.0.4 (v54): the IMG read's time, from its start to the first look that finds it ended
        if (gPortReadStartNs[ch])
        {
            uint32 us = (uint32)((PortNanoseconds() - gPortReadStartNs[ch]) / 1000ULL);
            gPortStream.imgReadUsSum += us;
            if (us > gPortStream.imgReadMaxUs)
                gPortStream.imgReadMaxUs = us;
            gPortReadStartNs[ch] = 0;
        }
#endif
        if (ms_channel[ch].status == STATUS_LOADING_LARGEFILE)
        {
            index = ms_channel[ch].currentLoading[0];
            ms_channel[ch].status = STATUS_IDLE;
#if defined(PLATFORM_LINUX)
            gPortRwConverting = index;  // v1.0.4 (v54): PortRwStreamReject's model
#endif
            FinishLoadingLargeFile(&ms_pStreamingBuffer[ch][ms_channel[ch].bufferOffset[0] * CDSTREAM_SECTOR_SIZE], index);
#if defined(PLATFORM_LINUX)
            gPortRwConverting = -1;
            if (index >= MODEL_SPECIAL01 && index <= MODEL_SPECIAL01 + 9)
                PortSpecialModelReport(index);
#endif
            ms_channel[ch].currentLoading[0] = -1;
        }
        else
        {
            ms_channel[ch].status = STATUS_IDLE;
            for (i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
            {
                index = ms_channel[ch].currentLoading[i];
                if (index == -1)
                    continue;

                size = ms_aInfoForModel[index].GetCdSize();

                if (index < RESOURCE_ID_TXD && CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_VEHICLE &&
                    ms_vehiclesLoaded.CountMembers() >= desiredNumVehiclesLoaded && !RemoveLoadedVehicle() &&
                    !ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
                {
                    txd = CModelInfo::GetModelInfo(index)->GetTexDictionary();
                    RemoveModel(index);
                    if (ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
                        RequestModel(index, ms_aInfoForModel[index].GetFlags());
                    else if (CTxdStore::GetNumRefs(txd) == 0)
                        RemoveTxd(txd);
                    continue;
                }

                if (index < RESOURCE_ID_IPL || index >= RESOURCE_ID_DAT)
                    MakeSpaceFor(size * CDSTREAM_SECTOR_SIZE);

#if defined(PLATFORM_LINUX)
                {
                    unsigned long long convertStart = PortNanoseconds();
                    gPortRwConverting = index;
                    bool converted = ConvertBufferToObject(
                        &ms_pStreamingBuffer[ch][ms_channel[ch].bufferOffset[i] * CDSTREAM_SECTOR_SIZE], index, ch);
                    gPortRwConverting = -1;
                    if (converted && index >= MODEL_SPECIAL01 && index <= MODEL_SPECIAL01 + 9)
                        PortSpecialModelReport(index);
                    if (!converted)
                        gPortEvictions.convertFailed++;
                    else if (index < RESOURCE_ID_COL)
                    {
                        // v1.0.4 (v54): a model's or TXD's conversion time
                        int kind = index < RESOURCE_ID_TXD ? 0 : 1;
                        uint32 us = (uint32)((PortNanoseconds() - convertStart) / 1000ULL);
                        gPortStream.convertUsSum[kind] += us;
                        gPortStream.convertCount[kind]++;
                        if (us > gPortStream.convertMaxUs[kind])
                            gPortStream.convertMaxUs[kind] = us;
                        if (kind == 0)
                            gPortStream.dffConverted++;
                        else
                            gPortStream.txdConverted++;
                    }
                }
#else
                ConvertBufferToObject(&ms_pStreamingBuffer[ch][ms_channel[ch].bufferOffset[i] * CDSTREAM_SECTOR_SIZE], index, ch);
#endif

                if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADING_LARGEFILE)
                {
                    ms_channel[ch].status = STATUS_LOADING_LARGEFILE;
                    ms_channel[ch].bufferOffset[0] = ms_channel[ch].bufferOffset[i];
                    ms_channel[ch].currentLoading[0] = index;
                    if (i == 0)
                        continue;
                }
                ms_channel[ch].currentLoading[i] = -1;
            }
        }

        if (ms_bLoadingBigModel && ms_channel[ch].status != STATUS_LOADING_LARGEFILE)
        {
            ms_bLoadingBigModel = false;
            for (i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
                ms_channel[1].currentLoading[i] = -1;
        }
        return true;
    }

    if (status == 255 || status == 250)
        return false;
    ms_channel[ch].error = status;
    ms_channel[ch].status = STATUS_ERROR;
    if (ms_channelError != -1)
        return false;
    ms_channelError = ch;
    RetryLoadFile(ch);
    return true;
}

#if defined(PLATFORM_LINUX)
// v1.0.4 (v54): GetNextFileOnCd with stream_dependency.h's rules. A file whose TXD, parent TXD or IFP is still being
// read in a channel waits for it (PC read it, and on Android the dependency's channel could end second: "txd
// missing"). A dependency not loaded is requested as PC does, with PC's flags. A priority request held back by a
// queued dependency does not stop the reads: the non-priority walk takes that dependency first. The priority counter
// is set to the priority requests really in the list, never to 0 while some wait (PC's L1927 reset)
static int gPortPriorityResyncLogged;

bool CStreaming::PortTxdSlotValid(int32 slot)
{
    return PortValidSlot(slot, TXDSTORE_SIZE) && CTxdStore::IsValidSlot(slot);
}

int32 CStreaming::PortCountPriorityRequests()
{
    int32 n = 0;
    for (CStreamingInfo *p = ms_pStartRequestedList->GetNext(); p != ms_pEndRequestedList; p = p->GetNext())
        if (p->IsFlagSet(STRFLAG_PRIORITY_LOAD))
            n++;
    return n;
}

void CStreaming::PortStreamStampReset(int32 index)
{
    if (index >= 0 && index < NUM_RESOURCE_IDS)
        PortStreamStampClear(index);
}

void CStreaming::PortTakeStreamLines(char *out, int size)
{
    static const char *const classNames[PORT_LAT_CLASSES] = {"near", "model", "txd"};
    const PortStreamCounters &c = gPortStream;
    int used = 0;
    out[0] = '\0';
    if (size <= 0)
        return;
    used += snprintf(out + used, size - used,
                     "[stream] converted %u dff, %u txd (%u near); deferred for a dependency in flight %u; txd missing "
                     "%u, parent missing %u, txd file failed %u, read again %u; empty batches %u; priority resync %u, "
                     "fallback %u (dependency first %u), wait %u, stale wait %u; invalid slots %u\n",
                     c.dffConverted, c.txdConverted, c.nearDone, c.depDeferred, c.txdMissing, c.parentMissing,
                     c.txdFileFailed, c.reread, c.emptyBatch, c.priorityResync, c.priorityFallback, c.hintPicked,
                     c.priorityWait, c.inFlightStale, c.invalidSlot);
    if (used < size - 1)
        used += snprintf(out + used, size - used,
                         "[stream] catch-up %u passes, %u conversions, %u stopped without progress, %u out of budget, "
                         "%u with no request waiting; longest %.2f ms, overshoot %.2f ms; img reads %u, %.2f ms "
                         "average, %.2f ms longest; convert dff %.2f/%.2f ms, txd %.2f/%.2f ms (average/longest)\n",
                         c.catchUpPasses, c.catchUpConversions, c.catchUpNoProgress, c.catchUpBudgetOut,
                         c.catchUpQueueEmpty, c.catchUpMaxUs / 1000.0, c.catchUpOvershootUs / 1000.0, c.imgReads,
                         c.imgReads ? c.imgReadUsSum / 1000.0 / c.imgReads : 0.0, c.imgReadMaxUs / 1000.0,
                         c.convertCount[0] ? c.convertUsSum[0] / 1000.0 / c.convertCount[0] : 0.0,
                         c.convertMaxUs[0] / 1000.0,
                         c.convertCount[1] ? c.convertUsSum[1] / 1000.0 / c.convertCount[1] : 0.0,
                         c.convertMaxUs[1] / 1000.0);
    for (int cls = 0; cls < PORT_LAT_CLASSES && used < size - 1; cls++)
    {
        const PortLatencyStats &l = gPortLatency;
        if (l.count[cls] == 0)
            continue;
        used += snprintf(out + used, size - used,
                         "[stream] latency %s: <=50 %u, 51-100 %u, 101-250 %u, 251-500 %u, 501-1000 %u, 1001-2000 %u, "
                         ">2000 %u ms; longest %u ms; worst",
                         classNames[cls], l.hist[cls][0], l.hist[cls][1], l.hist[cls][2], l.hist[cls][3],
                         l.hist[cls][4], l.hist[cls][5], l.hist[cls][6], l.maxMs[cls]);
        for (int k = 0; k < l.worstUsed[cls] && used < size - 1; k++)
            used += snprintf(out + used, size - used, " %d (%u ms)", (int)l.worstId[cls][k], l.worstMs[cls][k]);
        if (used < size - 1)
            used += snprintf(out + used, size - used, "\n");
    }
    gPortStream.Reset();
    gPortLatency.Reset();
}

int32 CStreaming::PortWalkRequests(int32 cdPosn, bool bUsePriority, const PortDepHints *prefer, PortDepHints *record)
{
    CStreamingInfo *pRequest, *pNextRequest;
    int32 index;
    PortCdPick pick, nearPick, hintPick;
    pick.Reset();
    nearPick.Reset();
    hintPick.Reset();
    const bool priorityTier = bUsePriority && ms_numPriorityRequests != 0;
    const bool nearTier = PortNearTierActive(bUsePriority, ms_numPriorityRequests);

    pRequest = ms_pStartRequestedList->GetNext();
    while (pRequest != ms_pEndRequestedList)
    {
        index = (int32)(pRequest - ms_aInfoForModel);
        pNextRequest = pRequest->GetNext();

        if (priorityTier && !pRequest->IsFlagSet(STRFLAG_PRIORITY_LOAD))
        {
            pRequest = pNextRequest;
            continue;
        }

        PortBlockKind block = PORT_BLOCK_NONE;
        int32 dep = -1;
        if (index < RESOURCE_ID_TXD)
        {
#if defined(PLATFORM_LINUX)
            PortMaterialTexOnModelRemoved((int)index);
#endif
            CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
            int32 txd = pModelInfo ? pModelInfo->GetTexDictionary() : -1;
            if (!pModelInfo || !PortTxdSlotValid(txd))
            {
                // no TXD slot to read it with (PC indexed the streaming info before the TXD range with -1): not
                // readable, and not requested again
                gPortStream.invalidSlot++;
                PortStreamingMarkBroken(index, "its TXD slot is outside the TXD pool");
                RemoveModel(index);
                pRequest = pNextRequest;
                continue;
            }
            dep = txd + RESOURCE_ID_TXD;
            PortDepState s = PortClassifyDep(ms_aInfoForModel[dep].GetStatus(), false);
            if (s == PORT_DEP_NEED_REQUEST)
                RequestModel(dep, ms_aInfoForModel[index].GetFlags());
            if (!PortDepAllowsRead(s))
            {
                block = PortBlockOf(s);
                // a near model's TXD is near too (jeffers4_lae.txd, laeroads2s.txd)
                if (gPortNearRequest[index])
                    gPortNearRequest[dep] = 1;
            }
            else
            {
                int32 animIndex = pModelInfo->GetAnimFileIndex();
                if (animIndex != -1)
                {
                    dep = animIndex + RESOURCE_ID_IFP;
                    s = PortClassifyDep(ms_aInfoForModel[dep].GetStatus(), false);
                    if (s == PORT_DEP_NEED_REQUEST)
                        RequestModel(dep, STRFLAG_FORCE_LOAD);
                    if (!PortDepAllowsRead(s))
                        block = PortBlockOf(s);
                }
            }
        }
        else if (index < RESOURCE_ID_COL)
        {
            if (!PortTxdSlotValid(index - RESOURCE_ID_TXD))
            {
                gPortStream.invalidSlot++;
                PortStreamingMarkBroken(index, "a TXD request for a slot the pool does not hold");
                RemoveModel(index);
                pRequest = pNextRequest;
                continue;
            }
            int32 parentTxd = CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD);
            if (parentTxd != -1)
            {
                if (!PortTxdSlotValid(parentTxd))
                {
                    gPortStream.invalidSlot++;
                    PortStreamingMarkBroken(index, "its parent TXD slot is outside the TXD pool");
                    RemoveModel(index);
                    pRequest = pNextRequest;
                    continue;
                }
                dep = parentTxd + RESOURCE_ID_TXD;
                PortDepState s = PortClassifyDep(ms_aInfoForModel[dep].GetStatus(), false);
                if (s == PORT_DEP_NEED_REQUEST)
                    RequestModel(dep, STRFLAG_FORCE_LOAD);
                if (!PortDepAllowsRead(s))
                {
                    block = PortBlockOf(s);
                    if (gPortNearRequest[index])
                        gPortNearRequest[dep] = 1;
                }
            }
        }
        else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
        {
            // model 7: its anims wait for it (unnamed)
            if (CCutsceneMgr::IsCutsceneProcessing())
                block = PORT_BLOCK_CONDITION;
            else if (ms_aInfoForModel[MODEL_MALE01].GetStatus() != STRINFO_LOADED)
            {
                // a MALE01 waiting for a channel is a queued dependency the fallback can read; otherwise a rule
                dep = MODEL_MALE01;
                block = ms_aInfoForModel[MODEL_MALE01].GetStatus() == STRINFO_LOADREQUESTED ? PORT_BLOCK_QUEUED
                                                                                         : PORT_BLOCK_CONDITION;
            }
        }

        if (block != PORT_BLOCK_NONE)
        {
            if (block == PORT_BLOCK_IN_FLIGHT)
                gPortStream.depDeferred++;
            if (record && priorityTier)
                record->Note(block, dep);
            pRequest = pNextRequest;
            continue;
        }

        uint32 posn = ms_aInfoForModel[index].GetCdPosn();
        pick.Offer(index, posn, cdPosn);
        if (nearTier && gPortNearRequest[index])
            nearPick.Offer(index, posn, cdPosn);
        if (prefer && prefer->Contains(index))
            hintPick.Offer(index, posn, cdPosn);
        pRequest = pNextRequest;
    }

    // a dependency a priority request waits for goes first, then a near file, then the image order
    int32 hintIndex = hintPick.Result();
    if (hintIndex != -1)
    {
        gPortStream.hintPicked++;
        return hintIndex;
    }
    // Phase 7G: a near file goes ahead of the distant ones (ms_numPriorityRequests and the purge are untouched)
    int32 nearIndex = nearPick.Result();
    int32 nextOnCdIndex = pick.Result();
    if (nearIndex != -1)
    {
        if (nearIndex != nextOnCdIndex && gPortNearPicksLogged < 4)
        {
            gPortNearPicksLogged++;
            fprintf(stderr, "[streaming] near-camera request %d read ahead of the image order%s\n", (int)nearIndex,
                    gPortNearPicksLogged == 4 ? "; no more are logged" : "");
        }
        return nearIndex;
    }
    return nextOnCdIndex;
}

int32 CStreaming::GetNextFileOnCd(int32 cdPosn, bool bUsePriority)
{
    PortDepHints hints;
    hints.Reset();
    int32 next = PortWalkRequests(cdPosn, bUsePriority, NULL, &hints);
    if (next != -1)
    {
        if (bUsePriority && ms_numPriorityRequests != 0)
            gPortInFlightWatch.Clear();
        return next;
    }
    if (ms_numPriorityRequests == 0)
        return -1;

    // nothing readable while the counter says priority requests wait: the counter as the list has it (PC set it to 0)
    int32 live = PortCountPriorityRequests();
    if (live != ms_numPriorityRequests)
    {
        gPortStream.priorityResync++;
        if (gPortPriorityResyncLogged < 4)
        {
            gPortPriorityResyncLogged++;
            fprintf(stderr, "[streaming] priority counter %d resynced to the %d priority request(s) in the list%s\n",
                    (int)ms_numPriorityRequests, (int)live, gPortPriorityResyncLogged == 4 ? "; no more are logged" : "");
        }
        ms_numPriorityRequests = PortResyncPriorityCount(live);
    }
    if (!bUsePriority)
        return -1;  // the walk without the priority tier found nothing: there is nothing to read

    // every priority request waits for a read in flight: wait for it, for so long, and only while a channel holds it
    bool stale = false;
    if (live > 0 && hints.inFlight && !hints.queued && !hints.condition)
    {
        bool inChannel = hints.flightCount == 0;
        for (int k = 0; k < hints.flightCount && !inChannel; k++)
        {
            int32 dep = hints.flight[k];
            for (int32 ch = 0; ch < 2; ch++)
                for (int32 i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
                    inChannel |= ms_channel[ch].status != STATUS_IDLE && ms_channel[ch].currentLoading[i] == dep;
        }
        stale = gPortInFlightWatch.Stale(PortMonoMs(), PORT_INFLIGHT_WAIT_MS) || !inChannel;
    }
    if (PortDecideNoPriorityCandidate(live, hints, stale) == PORT_PRI_WAIT)
    {
        gPortStream.priorityWait++;
        return -1;
    }
    if (stale)
        gPortStream.inFlightStale++;
    gPortInFlightWatch.Clear();
    if (live > 0)
        gPortStream.priorityFallback++;
    return PortWalkRequests(cdPosn, false, hints.count ? &hints : NULL, NULL);
}
#else
int32 CStreaming::GetNextFileOnCd(int32 cdPosn, bool bUsePriority)
{
    CStreamingInfo *pRequest, *pNextRequest;
    uint32 nextPosnOnCd = -1;
    uint32 firstPosnOnCd = -1;
    int32 firstOnCdIndex = -1;
    int32 nextOnCdIndex = -1;
    int32 index;
    uint32 posn;
#if defined(PLATFORM_LINUX)
    // Phase 7G: the near tier's own pick, in the same sector order (near_request.h)
    PortCdPick nearPick;
    nearPick.Reset();
    const bool nearTier = PortNearTierActive(bUsePriority, ms_numPriorityRequests);
#endif

    pRequest = ms_pStartRequestedList->GetNext();
    while (pRequest != ms_pEndRequestedList)
    {
        index = (int32)(pRequest - ms_aInfoForModel);
        pNextRequest = pRequest->GetNext();

        if (bUsePriority && ms_numPriorityRequests != 0 && !pRequest->IsFlagSet(STRFLAG_PRIORITY_LOAD))
        {
            pRequest = pNextRequest;
            continue;
        }

        if (index < RESOURCE_ID_TXD)
        {
#if defined(PLATFORM_LINUX)
            PortMaterialTexOnModelRemoved((int)index);
#endif
            CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
            int32 txd = pModelInfo->GetTexDictionary();
            int32 status = ms_aInfoForModel[txd + RESOURCE_ID_TXD].GetStatus();
            if (status != STRINFO_LOADED && status != STRINFO_LOADING)
            {
                pRequest = pNextRequest;
                RequestModel(txd + RESOURCE_ID_TXD, ms_aInfoForModel[index].GetFlags());
#if defined(PLATFORM_LINUX)
                // a near model's TXD is near too (jeffers4_lae.txd, laeroads2s.txd)
                if (gPortNearRequest[index])
                    gPortNearRequest[txd + RESOURCE_ID_TXD] = 1;
#endif
                continue;
            }
            int32 animIndex = pModelInfo->GetAnimFileIndex();
            if (animIndex != -1)
            {
                animIndex += RESOURCE_ID_IFP;
                status = ms_aInfoForModel[animIndex].GetStatus();
                if (status != STRINFO_LOADED && status != STRINFO_LOADING)
                {
                    pRequest = pNextRequest;
                    RequestModel(animIndex, STRFLAG_FORCE_LOAD);
                    continue;
                }
            }
        }
        else if (index < RESOURCE_ID_COL)
        {
            int32 parentTxd = CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD);
            if (parentTxd != -1)
            {
                parentTxd += RESOURCE_ID_TXD;
                int32 status = ms_aInfoForModel[parentTxd].GetStatus();
                if (status != STRINFO_LOADED && status != STRINFO_LOADING)
                {
                    pRequest = pNextRequest;
                    RequestModel(parentTxd, STRFLAG_FORCE_LOAD);
#if defined(PLATFORM_LINUX)
                    if (gPortNearRequest[index])
                        gPortNearRequest[parentTxd] = 1;
#endif
                    continue;
                }
            }
        }
        else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
        {
            // model 7: its anims wait for it (unnamed)
            if (CCutsceneMgr::IsCutsceneProcessing() || ms_aInfoForModel[MODEL_MALE01].GetStatus() != STRINFO_LOADED)
            {
                pRequest = pNextRequest;
                continue;
            }
        }

        posn = ms_aInfoForModel[index].GetCdPosn();
        if (posn < firstPosnOnCd)
        {
            firstPosnOnCd = posn;
            firstOnCdIndex = index;
        }
        if (posn < nextPosnOnCd && posn >= cdPosn)
        {
            nextPosnOnCd = posn;
            nextOnCdIndex = index;
        }
#if defined(PLATFORM_LINUX)
        if (nearTier && gPortNearRequest[index])
            nearPick.Offer(index, posn, cdPosn);
#endif
        pRequest = pNextRequest;
    }

#if defined(PLATFORM_LINUX)
    // Phase 7G: a near file goes ahead of the distant ones (ms_numPriorityRequests and the purge are untouched)
    int32 nearIndex = nearPick.Result();
    if (nearIndex != -1)
    {
        if (nearIndex != (nextOnCdIndex != -1 ? nextOnCdIndex : firstOnCdIndex) && gPortNearPicksLogged < 4)
        {
            gPortNearPicksLogged++;
            fprintf(stderr, "[streaming] near-camera request %d read ahead of the image order%s\n", (int)nearIndex,
                    gPortNearPicksLogged == 4 ? "; no more are logged" : "");
        }
        nextOnCdIndex = nearIndex;
    }
    else if (nextOnCdIndex == -1)
        nextOnCdIndex = firstOnCdIndex;
#else
    if (nextOnCdIndex == -1)
        nextOnCdIndex = firstOnCdIndex;
#endif

    if (nextOnCdIndex == -1 && ms_numPriorityRequests != 0)
    {
        ms_numPriorityRequests = 0;
        nextOnCdIndex = GetNextFileOnCd(cdPosn, false);
    }

    return nextOnCdIndex;
}
#endif

int32 CStreaming::GetCdImageOffset(int32 cdPosn)
{
    int32 nearestImg = -1;
    int32 nearestDist = 0x7fffffff;
    int32 dist;
    int32 i;

    if (cdPosn > ms_imageOffsets[ms_lastImageRead] && cdPosn <= ms_imageOffsets[ms_lastImageRead] + ms_imageSize)
        return ms_imageOffsets[ms_lastImageRead];

    if (CFileMgr::IsDVDDualLayer())
    {
        for (i = 0; i < NUM_STREAMING_IMAGES; i++)
        {
            if (ms_imageOffsets[i] != -1)
            {
                if (cdPosn <= ms_imageOffsets[i])
                    dist = ms_imageOffsets[i] - cdPosn;
                else
                    dist = cdPosn - ms_imageOffsets[i] - ms_imageSize;

                if (!(cdPosn < CFileMgr::GetDVDLayer1Start() && ms_imageOffsets[i] > CFileMgr::GetDVDLayer1Start()) &&
                    !(cdPosn > CFileMgr::GetDVDLayer1Start() && ms_imageOffsets[i] < CFileMgr::GetDVDLayer1Start()))
                {
                    if (dist < nearestDist)
                    {
                        nearestDist = dist;
                        nearestImg = i;
                    }
                }
            }
        }
    }

    if (nearestImg == -1)
    {
        for (i = 0; i < NUM_STREAMING_IMAGES; i++)
        {
            if (ms_imageOffsets[i] != -1)
            {
                if (cdPosn <= ms_imageOffsets[i])
                    dist = ms_imageOffsets[i] - cdPosn;
                else
                    dist = cdPosn - ms_imageOffsets[i] - ms_imageSize;

                if (dist < nearestDist)
                {
                    nearestDist = dist;
                    nearestImg = i;
                }
            }
        }
    }

    ms_lastImageRead = nearestImg;
    return ms_imageOffsets[nearestImg];
}

void CStreaming::ForceLayerToRead(int32 layer)
{
    gbForceLayerRead = true;
    gForcedLayer = layer;
}

// pToLoad is the DWARF's (a CStreamingInfo * with no location; Android's text declares it unused). Where the original
// used it is a guess read off the registers: the original keeps &ms_aInfoForModel[index] in ebp only for the status
// store, RemoveFromList's this and the ClearFlag store, and reads the rest through index * 20 in ebx, so pToLoad is set
// just before SetStatus and used for those three (SetStatus and one of the other two through it match too; reading
// IsFlagSet or GetNextModelOnCd through it, or setting it at the loop's top, doesn't). Without it cl swaps ebx and ebp, and the fill's reload of i then
// moves the breaks' block after the anim test (solo5's and free1's readings). The original stores loadSize before
// loadStart. PC's code has checks Android's doesn't (the TXD's IsTxdUsedByRequestedModels in the first loop, the model's TXD status,
// the aIndex stores), and ms_streamingBufferSize is signed, as in Android
void CStreaming::RequestModelStream(int32 ch)
{
    CStreamingInfo *pToLoad;
    uint32 startPosn;
    uint32 posn, size;
    int32 index;
    int32 totalSize = 0;
    int32 i;
    int32 cdPosn = CdStreamGetLastPosn();
    bool bIsLoadingPed = false;
    bool bIsLoadingLargeFile = false;
    // bOnHardDrive and bCopyToHardDrive are unused: libGTASA's DWARF (2589/2590, const 0)
    bool bOnHardDrive = false;
    bool bCopyToHardDrive = false;
    int32 aIndex[NUM_STREAMING_CHANNEL_MODELS];
    int32 numIndex = 0;

    index = GetNextFileOnCd(cdPosn, true);
    if (index == -1)
        return;

    while (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED |
                                              STRFLAG_FORCE_LOAD) &&
           (index >= RESOURCE_ID_TXD && index < RESOURCE_ID_COL && !IsTxdUsedByRequestedModels(index - RESOURCE_ID_TXD) ||
            index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR &&
                !AreAnimsUsedByRequestedModels(index - RESOURCE_ID_IFP)))
    {
#if defined(PLATFORM_LINUX)
        // not counted as a refusal before 7C: a TXD (or IFP) whose model had been purged, dropped before its read
        gPortEvictions.droppedBeforeRead++;
        PortNoteRefusal(index, "dropped before read: no request uses it");
#endif
        RemoveModel(index);
        ms_aInfoForModel[index].GetCdPosnAndSize(startPosn, size);
        index = GetNextFileOnCd(startPosn + size, true);
        if (index == -1)
            return;
    }

    if (index == -1)
        return;

    ms_aInfoForModel[index].GetCdPosnAndSize(startPosn, size);

#if defined(PLATFORM_LINUX)
    bool portSetBigModel = false;
#endif
    if (size > ms_streamingBufferSize)
    {
        if (ch == 1 || ms_channel[1].status != STATUS_IDLE)
            return;
        ms_bLoadingBigModel = true;
#if defined(PLATFORM_LINUX)
        portSetBigModel = true;
        gPortEvictions.bigModelLoads++;
#endif
    }

#if defined(PLATFORM_LINUX)
    // v1.0.4 (v54): the priority tier holds for this batch only when its first file is a priority request: the
    // fallback of GetNextFileOnCd may give a non-priority file (a dependency a priority request waits for) while the
    // counter still counts priority requests, and PC's test broke at the first file and read 0 bytes
    const bool portPriorityGate = ms_numPriorityRequests != 0 && ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD);
#endif
    for (i = 0; i < NUM_STREAMING_CHANNEL_MODELS && index != -1; i++)
    {
        if (ms_aInfoForModel[index].GetStatus() != STRINFO_LOADREQUESTED)
            break;

        ms_aInfoForModel[index].GetCdPosnAndSize(posn, size);

#if defined(PLATFORM_LINUX)
        if (PortBatchStopsAtNonPriority(portPriorityGate, ms_numPriorityRequests,
                                        ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD) != 0))
            break;
#else
        if (ms_numPriorityRequests != 0 && !ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD))
            break;
#endif

        if (index < RESOURCE_ID_TXD)
        {
#if defined(PLATFORM_LINUX)
            PortMaterialTexOnModelRemoved((int)index);
#endif
            CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
#if defined(PLATFORM_LINUX)
            if (!pModelInfo || !PortTxdSlotValid(pModelInfo->GetTexDictionary()))
                break;
#endif
            if (bIsLoadingPed && pModelInfo->GetModelType() == MI_TYPE_PED)
                break;
            if (bIsLoadingLargeFile && pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
                break;

            int32 txd = pModelInfo->GetTexDictionary() + RESOURCE_ID_TXD;
#if defined(PLATFORM_LINUX)
            // v1.0.4 (v54): a TXD being read goes with its model only from earlier in this batch (converted first);
            // one in the other channel may end after this read, the "txd missing" of port_TECNO_KL4_v53.log
            {
                bool inBatch = false;
                for (int32 k = 0; k < numIndex; k++)
                    inBatch |= aIndex[k] == txd;
                if (!PortDepAllowsRead(PortClassifyDep(ms_aInfoForModel[txd].GetStatus(), inBatch)))
                    break;
            }
#else
            if (ms_aInfoForModel[txd].GetStatus() != STRINFO_LOADED &&
                ms_aInfoForModel[txd].GetStatus() != STRINFO_LOADING)
                break;
#endif

            int32 animIndex = pModelInfo->GetAnimFileIndex();
            if (animIndex != -1)
            {
                animIndex += RESOURCE_ID_IFP;
#if defined(PLATFORM_LINUX)
                bool inBatch = false;
                for (int32 k = 0; k < numIndex; k++)
                    inBatch |= aIndex[k] == animIndex;
                if (!PortDepAllowsRead(PortClassifyDep(ms_aInfoForModel[animIndex].GetStatus(), inBatch)))
                    break;
#else
                if (ms_aInfoForModel[animIndex].GetStatus() != STRINFO_LOADED &&
                    ms_aInfoForModel[animIndex].GetStatus() != STRINFO_LOADING)
                    break;
#endif
            }
        }
#if defined(PLATFORM_LINUX)
        else if (index < RESOURCE_ID_COL)
        {
            // v1.0.4 (v54): a TXD with a parent goes only when the parent is loaded or earlier in this batch (PC read
            // the next TXDs on the disc without looking: "parent txd missing")
            if (!PortTxdSlotValid(index - RESOURCE_ID_TXD))
                break;
            int32 parent = CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD);
            if (parent != -1)
            {
                if (!PortTxdSlotValid(parent))
                    break;
                parent += RESOURCE_ID_TXD;
                bool inBatch = false;
                for (int32 k = 0; k < numIndex; k++)
                    inBatch |= aIndex[k] == parent;
                if (!PortDepAllowsRead(PortClassifyDep(ms_aInfoForModel[parent].GetStatus(), inBatch)))
                    break;
            }
            if (bIsLoadingLargeFile && size > 200)
                break;
        }
#endif
        else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
        {
            if (CCutsceneMgr::IsCutsceneProcessing() || ms_aInfoForModel[MODEL_MALE01].GetStatus() != STRINFO_LOADED)
                break;
        }
        else if (bIsLoadingLargeFile && size > 200)
            break;

        ms_channel[ch].currentLoading[i] = index;
        ms_channel[ch].bufferOffset[i] = totalSize;

        totalSize += size;

        if (totalSize > ms_streamingBufferSize && i > 0)
        {
            totalSize -= size;
            break;
        }

        aIndex[numIndex++] = index;

        if (index < RESOURCE_ID_TXD)
        {
            if (CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_PED)
                bIsLoadingPed = true;
            if (CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_VEHICLE)
                bIsLoadingLargeFile = true;
        }
        else
        {
            if (size > 200)
                bIsLoadingLargeFile = true;
        }

        pToLoad = &ms_aInfoForModel[index];
        pToLoad->SetStatus(STRINFO_LOADING);
        pToLoad->RemoveFromList();
        ms_numModelsRequested--;
        if (ms_aInfoForModel[index].IsFlagSet(STRFLAG_PRIORITY_LOAD))
        {
            pToLoad->ClearFlag(STRFLAG_PRIORITY_LOAD);
            ms_numPriorityRequests--;
        }

        index = ms_aInfoForModel[index].GetNextModelOnCd();
    }

    for (; i < NUM_STREAMING_CHANNEL_MODELS; i++)
        ms_channel[ch].currentLoading[i] = -1;

#if defined(PLATFORM_LINUX)
    // v1.0.4 (v54): nothing was taken (the first file stopped the batch): no read of 0 sectors, the channel stays idle
    if (numIndex == 0)
    {
        gPortStream.emptyBatch++;
        if (portSetBigModel)
            ms_bLoadingBigModel = false;
        return;
    }
    gPortReadsStarted++;
    gPortStream.imgReads++;
    gPortReadStartNs[ch] = PortNanoseconds();
#endif
    CdStreamRead(ch, ms_pStreamingBuffer[ch], startPosn, totalSize);

    ms_channel[ch].status = STATUS_LOADING;
    ms_channel[ch].loadTime = 0;
    ms_channel[ch].loadSize = totalSize;
    ms_channel[ch].loadStart = startPosn;
    ms_channel[ch].attempts = 0;

    if (gbForceLayerRead)
        gbForceLayerRead = false;
}

void CStreaming::LoadRequestedModels()
{
    static int32 currentChannel;

    if (ms_bLoadingBigModel)
        currentChannel = 0;

    if (ms_channel[currentChannel].status != STATUS_IDLE)
        ProcessLoadingChannel(currentChannel);

    if (!ms_bLoadingBigModel)
    {
        if (ms_channel[1 - currentChannel].status == STATUS_IDLE)
            RequestModelStream(1 - currentChannel);
        if (ms_channel[currentChannel].status == STATUS_IDLE && !ms_bLoadingBigModel)
            RequestModelStream(currentChannel);
    }

    if (ms_channel[currentChannel].status != STATUS_LOADING_LARGEFILE)
        currentChannel = 1 - currentChannel;
}

// Android's sorted, numberOfEntries, hasSortError, CompareRequest and SortRequests (a qsort of a request list by CD
// position, which nothing in libGTASA calls) aren't here: the PC binary has no such function, and this file's .bss
// (8e48a0-965524) is the definitions above with only alignment between them, so the three globals have no room

void CStreaming::LoadAllRequestedModels(bool bPriorityRequestsOnly)
{
    static bool bInsideLoadAll;
    int32 ch = 0;
    int32 numRequests;

    if (bInsideLoadAll)
        return;

    bInsideLoadAll = true;

    FlushChannels();

    numRequests = MAX(10, 2 * ms_numModelsRequested);

    while ((ms_pEndRequestedList->GetPrev() != ms_pStartRequestedList || ms_channel[0].status != STATUS_IDLE ||
            ms_channel[1].status != STATUS_IDLE) &&
           numRequests > 0)
    {
        if (ms_bLoadingBigModel)
            ch = 0;

        if (ms_channel[ch].status != STATUS_IDLE)
        {
            CdStreamSync(ch);
            ms_channel[ch].loadTime = 100;
        }

        if (ms_channel[ch].status == STATUS_LOADING)
        {
            ProcessLoadingChannel(ch);
            if (ms_channel[ch].status == STATUS_LOADING_LARGEFILE)
                ProcessLoadingChannel(ch);
        }

        if (bPriorityRequestsOnly && ms_numPriorityRequests == 0)
            break;

        if (!ms_bLoadingBigModel)
        {
            if (ms_channel[1 - ch].status == STATUS_IDLE)
                RequestModelStream(1 - ch);
            if (ms_channel[ch].status == STATUS_IDLE && !ms_bLoadingBigModel)
                RequestModelStream(ch);
        }

        if (ms_channel[0].status == STATUS_IDLE && ms_channel[1].status == STATUS_IDLE)
            break;

        ch = 1 - ch;
        numRequests--;
    }

    FlushChannels();
    bInsideLoadAll = false;

}

void CStreaming::SetLoadVehiclesInLoadScene(bool bLoad)
{
    bLoadVehiclesWhenLoadingScene = bLoad;
}

void CStreaming::RequestFilesInChannel(int32 ch)
{
    for (int32 i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
    {
        int32 index = ms_channel[ch].currentLoading[i];
        if (index != -1)
        {
            int32 flags = ms_aInfoForModel[index].GetFlags();
            RemoveModel(index);
            RequestModel(index, flags);
        }
    }
}

void CStreaming::FlushChannels()
{
    if (ms_channel[1].status == STATUS_LOADING_LARGEFILE)
        ProcessLoadingChannel(1);

    if (ms_channel[0].status == STATUS_LOADING)
    {
        CdStreamSync(0);
        ms_channel[0].loadTime = 100;
        ProcessLoadingChannel(0);
    }
    if (ms_channel[0].status == STATUS_LOADING_LARGEFILE)
        ProcessLoadingChannel(0);

    if (ms_channel[1].status == STATUS_LOADING)
    {
        CdStreamSync(1);
        ms_channel[1].loadTime = 100;
        ProcessLoadingChannel(1);
    }
    if (ms_channel[1].status == STATUS_LOADING_LARGEFILE)
        ProcessLoadingChannel(1);

}

void CStreaming::FlushRequestList()
{
    CStreamingInfo *pRequest;
    CStreamingInfo *pNextRequest;

    pRequest = ms_pStartRequestedList->GetNext();
    while (pRequest != ms_pEndRequestedList)
    {
        pNextRequest = pRequest->GetNext();
        RemoveModel((int32)(pRequest - ms_aInfoForModel));
        pRequest = pNextRequest;
    }
    FlushChannels();
}

void CStreaming::LoadScene(const CVector &posn)
{
    eLevelName level = CTheZones::GetLevelFromPosition(&posn);
    CVector playerCoors(0.0f, 0.0f, 0.0f);

    bLoadingScene = true;

    if (CWorld::Players[0].pPed)
        playerCoors = FindPlayerCoors();

    CStreamingInfo *pToDelete, *pPrev;
    int32 index;

    pToDelete = ms_pEndRequestedList->GetPrev();
    while (pToDelete != ms_pStartRequestedList)
    {
        index = (int32)(pToDelete - ms_aInfoForModel);
        pPrev = pToDelete->GetPrev();
        if (!pToDelete->IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD |
                                  STRFLAG_PRIORITY_LOAD | STRFLAG_LOADSCENE))
            RemoveModel(index);
        pToDelete = pPrev;
    }

    CRenderer::SetIsLoadingPriority(false);
    DeleteAllRwObjects();
    RequestBigBuildings(posn);
    CIplStore::LoadIpls(posn, true);
    LoadAllRequestedModels(false);
    AddModelsToRequestList(posn, STRFLAG_LOADSCENE);
    CRadar::StreamRadarSections(posn);
    ThePaths.LoadSceneForPathNodes(posn);

    if (CGame::currArea == AREA_MAIN_MAP)
    {
        if (bLoadVehiclesWhenLoadingScene &&
            CTheZones::GetZoneInfo(&posn, NULL) != CTheZones::GetZoneInfo(&playerCoors, NULL))
        {
            for (int32 i = 0; i < 5; i++)
                LoadZoneVehicle(posn);
        }
        StreamCopModels(level);
    }

    LoadAllRequestedModels(false);
    InstanceLoadedModels(posn);
    ClearFlagForAll(STRFLAG_LOADSCENE);
    bLoadingScene = false;

    if (CWorld::Players[0].pPed)
        CPopulation::ManageAllPopulation();
}

// Equivalent: only the padding differs, as the original has a jmp over three nops, which no source gives. It stays out of
// #ifdef NONMATCHING, as LoadScene inlines it
// The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
void CStreaming::ClearFlagForAll(uint32 flag)
{
    for (int32 i = 0; i < NUM_RESOURCE_IDS; i++)
        ms_aInfoForModel[i].ClearFlag(flag);
}

void CStreaming::LoadSceneCollision(const CVector &posn)
{
    CColStore::LoadCollision(posn, true);
    CIplStore::LoadIpls(posn, true);
    LoadAllRequestedModels(false);
}

void CStreaming::DeleteFarAwayRwObjects(const CVector &posn)
{
}

void CStreaming::DeleteAllRwObjects()
{
    CVector cameraPosn;
    int32 posnSectorX, posnSectorY;
    int32 nLeft, nBottom, nRight, nTop;
    int32 i;

    cameraPosn = TheCamera.GetPosition();
    posnSectorX = floor(cameraPosn.x / 50.0f + 60.0f);
    posnSectorY = floor(cameraPosn.y / 50.0f + 60.0f);

    for (i = 0; i < NUM_SECTORS_X; i++)
    {
        for (int32 j = 0; j < NUM_SECTORS_Y; j++)
        {
            DeleteRwObjectsInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList());
            DeleteRwObjectsInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList());
            DeleteRwObjectsInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList());
        }
    }
}

void CStreaming::DeleteRwObjectsAfterDeath(const CVector &posn)
{
    CVector cameraPosn;
    int32 posnSectorX, posnSectorY;
    int32 nLeft, nBottom, nRight, nTop;
    int32 i;

    posnSectorX = SECTOR_FROM_COORD(posn.x);
    posnSectorY = SECTOR_FROM_COORD(posn.y);

    for (i = 0; i < NUM_SECTORS_X; i++)
    {
        for (int32 j = 0; j < NUM_SECTORS_Y; j++)
        {
            if (CMaths::Abs(posnSectorX - i) <= 3.0f || CMaths::Abs(posnSectorY - j) <= 3.0f)
                continue;

            DeleteRwObjectsInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList());
            DeleteRwObjectsInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList());
            DeleteRwObjectsInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList());
        }
    }
}

void CStreaming::DeleteRwObjectsInSectorList(CPtrList &list, Int32 x, Int32 y)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (x < 0 || pEntity->LivesInThisNonOverlapSector(x, y))
        {
            if (pEntity->m_nFlags.bImBeingRendered || pEntity->m_nFlags.bStreamingDontDelete)
                continue;

            pEntity->DeleteRwObject();
        }
    }
}

void CStreaming::RemoveBigBuildings()
{
    CBuildingPool &pool = CPools::GetBuildingPool();
    CEntity *pEntity;
    int32 i;

    for (i = pool.GetSize(); i--;)
    {
        pEntity = pool.GetSlot(i);
        if (pEntity && pEntity->m_nFlags.bIsBIGBuilding)
        {
            CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
            if (!pEntity->m_nFlags.bImBeingRendered)
            {
                pEntity->DeleteRwObject();
                if (pModelInfo->GetNumRefs() == 0)
                    RemoveModel(pEntity->GetModelIndex());
            }
        }
    }
}

void CStreaming::RequestBigBuildings(const CVector &posn)
{
    int32 i;

    CBuildingPool &pool = CPools::GetBuildingPool();
    CEntity *pEntity;
    i = pool.GetSize();
    float farPlane = RwCameraGetFarClipPlane(TheCamera.m_pRwCamera);

    while (i--)
    {
        pEntity = pool.GetSlot(i);
        if (pEntity && pEntity->m_nFlags.bIsBIGBuilding)
        {
            if (CRenderer::ShouldModelBeStreamed(pEntity, posn, farPlane))
                RequestModel(pEntity->GetModelIndex(), 0);
        }
    }
}

void CStreaming::RemoveBuildingsNotInArea(int32 area)
{
    int32 i;
    CBuildingPool &pool = CPools::GetBuildingPool();
    CEntity *pEntity;

    for (i = pool.GetSize(); i--;)
    {
        pEntity = pool.GetSlot(i);
        if (pEntity && pEntity->GetRwObject())
        {
            if (!pEntity->IsInArea(area) && !pEntity->m_nFlags.bIsBIGBuilding && !pEntity->m_nFlags.bImBeingRendered)
            {
                CBaseModelInfo *pModelInfo;
                pEntity->DeleteRwObject();
            }
        }
    }

    CObjectPool &pool3 = CPools::GetObjectPool();
    CObject *pObject;

    for (i = pool3.GetSize(); i--;)
    {
        pObject = pool3.GetSlot(i);
        if (pObject && pObject->GetRwObject())
        {
            if (!pObject->IsInArea(area) && !pObject->m_nFlags.bImBeingRendered &&
                pObject->ObjectCreatedBy == RANDOM_OBJECT)
            {
                CBaseModelInfo *pModelInfo;
                pObject->DeleteRwObject();
            }
        }
    }

    CDummyPool &pool4 = CPools::GetDummyPool();

    for (i = pool4.GetSize(); i--;)
    {
        pEntity = pool4.GetSlot(i);
        if (pEntity && pEntity->GetRwObject())
        {
            if (!pEntity->IsInArea(area) && !pEntity->m_nFlags.bImBeingRendered)
            {
                CBaseModelInfo *pModelInfo;
                pEntity->DeleteRwObject();
            }
        }
    }
}

void CStreaming::RequestAllModels()
{
    CEntity *pEntity;
    int32 i;
    CBuildingPool &pool = CPools::GetBuildingPool();
    CDummyPool &pool3 = CPools::GetDummyPool();

    for (i = pool.GetSize(); i--;)
    {
        pEntity = pool.GetSlot(i);
        if (pEntity)
            RequestModel(pEntity->GetModelIndex(), 0);
    }

    for (i = pool3.GetSize(); i--;)
    {
        pEntity = pool3.GetSlot(i);
        if (pEntity)
            RequestModel(pEntity->GetModelIndex(), 0);
    }
}

// Equivalent: only the padding differs, and the original has junk after its ret, which no source gives
// The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
void CStreaming::RemoveAllUnusedModels()
{
    bool bOnHardDrive = false;  // unused: libGTASA's DWARF (3881, const 0)

    for (int32 i = 0; i < 50; i++)
        RemoveLoadedVehicle();

    for (int32 i = 1000; i < RESOURCE_ID_TXD; i++)
    {
        if (ms_aInfoForModel[i].GetStatus() == STRINFO_LOADED && CModelInfo::GetModelInfo(i)->GetNumRefs() == 0)
        {
            RemoveModel(i);
            ms_aInfoForModel[i].ClearFlags();
        }
    }
}

#if defined(PLATFORM_LINUX)
// v1.0.4 (v54): the memory watch's trim (osw_linux.cpp's MemoryTick) in a mission: RemoveAllUnusedModels as it is,
// but a model a script asked for (STRFLAG_MISSION_REQUIRED) or the game keeps (STRFLAG_DONTDELETE) stays loaded with its
// flags. PC's loop above removes every unreferenced model from 1000 on and clears its flags, which is what ReInit wants
// (a new game drops them all) but took a DYOM object between its HAS_MODEL_LOADED and its CREATE_OBJECT when the trim
// came in between. The vehicles' part (RemoveLoadedVehicle) already keeps them (CarIsCandateForRemoval)
int32 CStreaming::PortTrimUnusedModels()
{
    int32 removed = 0;
    for (int32 i = 0; i < 50; i++)
        RemoveLoadedVehicle();

    for (int32 i = 1000; i < RESOURCE_ID_TXD; i++)
    {
        if (ms_aInfoForModel[i].GetStatus() == STRINFO_LOADED && CModelInfo::GetModelInfo(i) &&
            CModelInfo::GetModelInfo(i)->GetNumRefs() == 0 &&
            !ms_aInfoForModel[i].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED))
        {
            RemoveModel(i);
            ms_aInfoForModel[i].ClearFlags();
            removed++;
        }
    }
    return removed;
}
#endif
void CStreaming::RemoveUnusedModelsInLoadedList()
{
}

void CStreaming::MakeSpaceFor(int32 bytes)
{
    // never assigned: the DWARF has it constant 0 over the whole function, and the test calls RemoveLeastUsedModel
    bool deleted = false;

    while (ms_memoryUsed >= ms_memoryAvailable - bytes)
    {
        if (!RemoveLeastUsedModel(STRFLAG_LOADSCENE))
        {
#if defined(PLATFORM_LINUX)
            gPortEvictions.behindCamera++;
#endif
            DeleteRwObjectsBehindCamera(ms_memoryAvailable - bytes);
            return;
        }
#if defined(PLATFORM_LINUX)
        gPortEvictions.modelsFreed++;
#endif
    }
}

#if defined(GTA_FIXES)
#include "fluff.h"

// An escalator's owner deletes the escalator's step objects with its RwObject (CEntity::DeleteRwObject ->
// RemoveEscalatorsForEntity -> CEscalator::SwitchOff). AddEntity's eviction runs inside CreateRwObject, mostly in the
// middle of CRenderer's world scan, so evicting an owner deletes steps the scan is still using: the step being created
// (its CreateRwObject then reads its NULL m_pRwObject: the crash at 1716,-1618, Commerce), or steps already on this
// frame's render lists (CRenderer::PreRender then calls into freed objects) (#4860)
static bool EntityOwnsActiveEscalator(CEntity *pEntity)
{
    for (Int32 C = 0; C < NUM_ESCALATORS; C++)
    {
        if (CEscalators::aArray[C].bUsed && CEscalators::aArray[C].bActive &&
            CEscalators::aArray[C].pOwnerEntity == pEntity)
            return true;
    }
    return false;
}
#endif

CLink<CEntity *> *CStreaming::AddEntity(CEntity *pEntity)
{
    if (pEntity->GetIsTypePed() || pEntity->GetIsTypeVehicle())
        return NULL;

    CLink<CEntity *> *pLink = ms_rwObjectInstances.Insert(pEntity);
    if (pLink == NULL)
    {
        CLink<CEntity *> *pLastLink = ms_rwObjectInstances.GetLast()->GetPrevious();
        while (pLastLink != ms_rwObjectInstances.GetFirst())
        {
#if defined(GTA_FIXES)
            // never an escalator's owner with its steps out: deleting its RwObject deletes them, perhaps pEntity
            if (!pLastLink->item->m_nFlags.bImBeingRendered && !pLastLink->item->m_nFlags.bStreamingDontDelete &&
                !EntityOwnsActiveEscalator(pLastLink->item))
#else
            if (!pLastLink->item->m_nFlags.bImBeingRendered && !pLastLink->item->m_nFlags.bStreamingDontDelete)
#endif
            {
#if defined(PLATFORM_LINUX)
                gPortEvictions.listFull++;
#endif
                pLastLink->item->DeleteRwObject();
                break;
            }
            pLastLink = pLastLink->GetPrevious();
        }
        pLink = ms_rwObjectInstances.Insert(pEntity);
    }
    return pLink;
}

void CStreaming::StartRenderEntities()
{
    pCurrentRenderLink = ms_rwObjectInstances.GetFirst();
}

void CStreaming::RenderEntity(CLink<CEntity *> *pLink)
{
    if (pLink && pLink != pCurrentRenderLink)
    {
        pLink->Remove();
        pCurrentRenderLink->Insert(pLink);
        pCurrentRenderLink = pLink;
    }
}

void CStreaming::RemoveEntity(CLink<CEntity *> *pLink)
{
    if (pLink)
    {
        if (pLink == pCurrentRenderLink)
            pCurrentRenderLink = pCurrentRenderLink->GetPrevious();
        ms_rwObjectInstances.Remove(pLink);
    }
}

bool CStreaming::DeleteLeastUsedEntityRwObject(bool bVisibleOnly, uint32 ignoreFlags)
{
    CLink<CEntity *> *pLastLink = ms_rwObjectInstances.GetLast()->GetPrevious();
    CPlayerPed *pPlayerPed = FindPlayerPed();
    float farPlane = RwCameraGetFarClipPlane(TheCamera.m_pRwCamera);

    while (pLastLink != ms_rwObjectInstances.GetFirst())
    {
        CEntity *pEntity = pLastLink->item;
        pLastLink = pLastLink->GetPrevious();

        if (!pEntity->m_nFlags.bImBeingRendered && !pEntity->m_nFlags.bStreamingDontDelete)
        {
            int32 index = pEntity->GetModelIndex();
            float lodDist = CModelInfo::GetModelInfo(index)->GetLodDistance();
            if (pEntity->m_nFlags.bIsBIGBuilding)
                lodDist *= CRenderer::GetLowLodDistanceScale();

            CVector distV;
            CEntity *pLod = pEntity->GetLod();
            if (pLod)
                distV = pLod->GetPosition();
            else
                distV = pEntity->GetPosition();
            distV -= TheCamera.GetPosition();

            float dist = distV.Magnitude();

            pLod = pEntity;
            while (pLod->m_pLod)
                pLod = pLod->m_pLod;

            if (bLoadingScene || (bVisibleOnly && !pLod->GetIsOnScreen()) || !pEntity->IsInCurrentArea() ||
                dist > lodDist + 50.0f ||
                dist > farPlane + pEntity->GetBoundRadius())
            {
                if (ms_aInfoForModel[index].InList() && !ms_aInfoForModel[index].IsFlagSet(ignoreFlags))
                {
                    if (pPlayerPed == NULL || pPlayerPed->m_nPedFlags.bInVehicle ||
                        pPlayerPed->m_pEntityStandingOn != pEntity)
                    {
                        pEntity->DeleteRwObject();
                        if (CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
                        {
                            RemoveModel(index);
                            return true;
                        }
                    }
                }
            }
        }
    }

    return false;
}

// how many sectors either side of the camera, and ahead of it, DeleteRwObjectsBehindCamera looks through. Real name
// unknown: Android has the literal
#define BEHIND_CAMERA_SECTORS 10  // real name unknown

// PC calls RemoveLeastUsedTxds before the last loop of the y branch, which Android doesn't. The second pass's bounds are nStart
// (the near end) and nEnd (the far end), walked from nEnd back, where Android swaps the two names: the original keeps
// the second pass's start in the first pass's nEnd slot and its end in the slot nStart shares with dirX.
void CStreaming::DeleteRwObjectsBehindCamera(int32 memory)
{
    float dirY, dirX;
    int32 i, j;
    int32 posnSectorX, posnSectorY;
    int32 nLeft, nBottom, nRight, nTop;
    int32 nStart, nEnd;
    int32 direction;

    if (ms_memoryUsed < memory)
        return;

    posnSectorX = SECTOR_FROM_COORD(TheCamera.GetPosition().x);
    posnSectorY = SECTOR_FROM_COORD(TheCamera.GetPosition().y);

    // the forward vector's members read in place, not through CMatrix::GetForward: libGTASA's DWARF has no GetForward
    // inlined here (GetPosition, two lines up, is), and the original has GetForward's copy (41bd10) among carai.cpp's,
    // a later object (#3751)
    dirX = TheCamera.GetMatrix().xy;
    dirY = TheCamera.GetMatrix().yy;

    if (CMaths::Abs(dirX) > CMaths::Abs(dirY))
    {
        nBottom = posnSectorY - BEHIND_CAMERA_SECTORS > 0 ? posnSectorY - BEHIND_CAMERA_SECTORS : 0;
        nTop = posnSectorY + BEHIND_CAMERA_SECTORS < NUM_SECTORS_Y - 1
                   ? posnSectorY + BEHIND_CAMERA_SECTORS : NUM_SECTORS_Y - 1;

        if (dirX > 0.0f)
        {
            nStart = posnSectorX - BEHIND_CAMERA_SECTORS > 0 ? posnSectorX - BEHIND_CAMERA_SECTORS : 0;
            nEnd = posnSectorX - 2 > 0 ? posnSectorX - 2 : 0;
            direction = 1;
        }
        else
        {
            nEnd = posnSectorX + 2 < NUM_SECTORS_X - 1 ? posnSectorX + 2 : NUM_SECTORS_X - 1;
            nStart = posnSectorX + BEHIND_CAMERA_SECTORS < NUM_SECTORS_X - 1
                         ? posnSectorX + BEHIND_CAMERA_SECTORS : NUM_SECTORS_X - 1;
            direction = -1;
        }

        CWorld::AdvanceCurrentScanCode();
        for (i = nStart; i != nEnd; i += direction)
        {
            for (j = nBottom; j <= nTop; j++)
            {
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(),
                                                            memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(),
                                                            memory))
                    return;
            }
        }

        if (dirX > 0.0f)
        {
            nStart = posnSectorX - 2 > 0 ? posnSectorX - 2 : 0;
            nEnd = posnSectorX + BEHIND_CAMERA_SECTORS < NUM_SECTORS_X - 1
                       ? posnSectorX + BEHIND_CAMERA_SECTORS : NUM_SECTORS_X - 1;
            direction = 1;
        }
        else
        {
            nStart = posnSectorX + 2 < NUM_SECTORS_X - 1 ? posnSectorX + 2 : NUM_SECTORS_X - 1;
            nEnd = posnSectorX - BEHIND_CAMERA_SECTORS > 0 ? posnSectorX - BEHIND_CAMERA_SECTORS : 0;
            direction = -1;
        }

        CWorld::AdvanceCurrentScanCode();
        for (i = nEnd; i != nStart; i -= direction)
        {
            for (j = nBottom; j <= nTop; j++)
            {
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(),
                                                            memory))
                    return;
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(),
                                                            memory))
                    return;
            }
        }

        CWorld::AdvanceCurrentScanCode();
        for (i = nEnd; i != nStart; i -= direction)
        {
            for (j = nBottom; j <= nTop; j++)
            {
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(),
                                                            memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(),
                                                            memory))
                    return;
            }
        }
    }
    else
    {
        nLeft = posnSectorX - BEHIND_CAMERA_SECTORS > 0 ? posnSectorX - BEHIND_CAMERA_SECTORS : 0;
        nRight = posnSectorX + BEHIND_CAMERA_SECTORS < NUM_SECTORS_X - 1
                     ? posnSectorX + BEHIND_CAMERA_SECTORS : NUM_SECTORS_X - 1;

        if (dirY > 0.0f)
        {
            nStart = posnSectorY - BEHIND_CAMERA_SECTORS > 0 ? posnSectorY - BEHIND_CAMERA_SECTORS : 0;
            nEnd = posnSectorY - 2 > 0 ? posnSectorY - 2 : 0;
            direction = 1;
        }
        else
        {
            nEnd = posnSectorY + 2 < NUM_SECTORS_Y - 1 ? posnSectorY + 2 : NUM_SECTORS_Y - 1;
            nStart = posnSectorY + BEHIND_CAMERA_SECTORS < NUM_SECTORS_Y - 1
                         ? posnSectorY + BEHIND_CAMERA_SECTORS : NUM_SECTORS_Y - 1;
            direction = -1;
        }

        CWorld::AdvanceCurrentScanCode();
        for (j = nStart; j != nEnd; j += direction)
        {
            for (i = nLeft; i <= nRight; i++)
            {
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(),
                                                            memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(),
                                                            memory))
                    return;
            }
        }

        if (dirY > 0.0f)
        {
            nStart = posnSectorY - 2 > 0 ? posnSectorY - 2 : 0;
            nEnd = posnSectorY + BEHIND_CAMERA_SECTORS < NUM_SECTORS_Y - 1
                       ? posnSectorY + BEHIND_CAMERA_SECTORS : NUM_SECTORS_Y - 1;
            direction = 1;
        }
        else
        {
            nStart = posnSectorY + 2 < NUM_SECTORS_Y - 1 ? posnSectorY + 2 : NUM_SECTORS_Y - 1;
            nEnd = posnSectorY - BEHIND_CAMERA_SECTORS > 0 ? posnSectorY - BEHIND_CAMERA_SECTORS : 0;
            direction = -1;
        }

        CWorld::AdvanceCurrentScanCode();
        for (j = nEnd; j != nStart; j -= direction)
        {
            for (i = nLeft; i <= nRight; i++)
            {
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(),
                                                            memory))
                    return;
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsNotInFrustumInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(),
                                                            memory))
                    return;
            }
        }

        if (RemoveLeastUsedTxds(memory))
            return;

        for (j = nEnd; j != nStart; j -= direction)
        {
            for (i = nLeft; i <= nRight; i++)
            {
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapBuildingPtrList(),
                                                            memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetSector(i, j).GetOverlapDummyPtrList(), memory))
                    return;
                if (DeleteRwObjectsBehindCameraInSectorList(CWorld::GetRepeatSector(i, j).GetOverlapObjectPtrList(),
                                                            memory))
                    return;
            }
        }
    }

    while (ms_memoryUsed >= memory)
    {
        if (!RemoveLeastUsedModel(0))
            break;
    }
}

// the only user of CStreamedScripts::GetNumUsersOfStreamedScript's inline copy (407060). PC tests for TXDs (with
// IsTxdUsedByRequestedModels) where Android doesn't, and steps the index down in place for each kind, so each removal
// is RemoveModel of the index stepped back up: RemoveTxd's, RemoveAnimations' and RemoveScript's bodies. The original
// has the three copies together among this file's (40c180, 40c1a0, 40c1c0), and nothing else here calls
// RemoveAnimations, so they're written as the calls (#3751)
bool CStreaming::RemoveLeastUsedModel(uint32 ignoreFlags)
{
    CStreamingInfo *pToDelete;
    int32 index;

    pToDelete = ms_pEndLoadedList->GetPrev();
    while (pToDelete != ms_pStartLoadedList)
    {
        index = (int32)(pToDelete - ms_aInfoForModel);
        if (pToDelete->IsFlagSet(ignoreFlags))
        {
            pToDelete = pToDelete->GetPrev();
            continue;
        }
        if (index < RESOURCE_ID_TXD)
        {
            if (CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
            {
                RemoveModel(index);
                return true;
            }
        }
        else if (index < RESOURCE_ID_COL)
        {
            index -= RESOURCE_ID_TXD;
            if (CTxdStore::GetNumRefs(index) == 0 && !IsTxdUsedByRequestedModels(index))
            {
                RemoveTxd(index);
                return true;
            }
        }
        else if (index >= RESOURCE_ID_IFP && index < RESOURCE_ID_RRR)
        {
            index -= RESOURCE_ID_IFP;
            if (CAnimManager::GetNumRefsToAnimBlock(index) == 0 && !AreAnimsUsedByRequestedModels(index))
            {
                RemoveAnimations(index);
                return true;
            }
        }
        else if (index >= RESOURCE_ID_SCM)
        {
            index -= RESOURCE_ID_SCM;
            if (CTheScripts::StreamedScripts.GetNumUsersOfStreamedScript(index) == 0)
            {
                RemoveScript(index);
                return true;
            }
        }
        pToDelete = pToDelete->GetPrev();
    }

    if (TheCamera.GetPosition().z - TheCamera.CalculateGroundHeight(0) > 50.0f)
    {
        if (ms_numPedsLoaded > 4 && RemoveLoadedZoneModel())
            return true;
        if (ms_vehiclesLoaded.CountMembers() > 4 && RemoveLoadedVehicle())
            return true;
    }

    if (!bLoadingScene)
    {
        if (DeleteLeastUsedEntityRwObject(false, ignoreFlags))
            return true;
        if (ms_numPedsLoaded > 4 && RemoveLoadedZoneModel())
            return true;
        if ((ms_vehiclesLoaded.CountMembers() > 7 || (CGame::currArea != AREA_MAIN_MAP && ms_vehiclesLoaded.CountMembers() > 4)) &&
            RemoveLoadedVehicle())
            return true;
    }

    if (DeleteLeastUsedEntityRwObject(true, ignoreFlags))
        return true;
    if ((ms_vehiclesLoaded.CountMembers() > 7 || (CGame::currArea != AREA_MAIN_MAP && ms_vehiclesLoaded.CountMembers() > 4)) &&
        RemoveLoadedVehicle())
        return true;
    if (ms_numPedsLoaded > 4 && RemoveLoadedZoneModel())
        return true;

    return false;
}

bool CStreaming::DeleteRwObjectsBehindCameraInSectorList(CPtrList &list, int32 memory)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (!pEntity->m_nFlags.bImBeingRendered && !pEntity->m_nFlags.bStreamingDontDelete && pEntity->m_pRwObject)
            {
                int32 index = pEntity->GetModelIndex();
                if (ms_aInfoForModel[index].InList() && FindPlayerPed()->m_pEntityStandingOn != pEntity)
                {
                    pEntity->DeleteRwObject();
                    if (CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
                    {
                        RemoveModel(index);
                        if (ms_memoryUsed < memory)
                            return true;
                    }
                }
            }
        }
    }

    return false;
}

bool CStreaming::DeleteRwObjectsNotInFrustumInSectorList(CPtrList &list, int32 memory)
{
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (!pEntity->m_nFlags.bImBeingRendered && !pEntity->m_nFlags.bStreamingDontDelete &&
                pEntity->m_pRwObject && (!pEntity->IsVisible() || pEntity->m_nFlags.bOffscreen))
            {
                int32 index = pEntity->GetModelIndex();
                if (ms_aInfoForModel[index].InList())
                {
                    pEntity->DeleteRwObject();
                    if (CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
                    {
                        RemoveModel(index);
                        if (ms_memoryUsed < memory)
                            return true;
                    }
                }
            }
        }
    }

    return false;
}

bool CStreaming::RemoveUnusedTxds(int32 memory)
{
    for (int32 i = 0; i < TXDSTORE_SIZE; i++)
    {
        if (CTxdStore::IsValidSlot(i) && CTxdStore::GetTxd(i) && CTxdStore::GetNumRefs(i) == 0 && !IsTxdUsedByRequestedModels(i))
        {
            RemoveModel(i + RESOURCE_ID_TXD);
            if (ms_memoryUsed < memory)
                return true;
        }
    }

    return false;
}

// Equivalent: written from the asm. The crack moved it, and try-func.py --equivalent finds its instructions are cl's but
// for how the crack encoded them. The original tests the loop's counter, not the model, for a txd in the channels: it
// compares i with both ends of the txd range, which its loop has turned into pointers
bool CStreaming::IsTxdUsedByRequestedModels(int32 txd)
{
#if defined(PLATFORM_LINUX)
    // Secondary dictionaries requested for live materials have no queued DFF owner.
    if (PortMaterialTexAwaitingTxd(txd))
        return true;
#endif
    CStreamingInfo *pRequest = ms_pStartRequestedList->GetNext();
    int32 index;

    while (pRequest != ms_pEndRequestedList)
    {
        index = (int32)(pRequest - ms_aInfoForModel);
        if (index < RESOURCE_ID_TXD)
        {
            if (CModelInfo::GetModelInfo(index)->GetTexDictionary() == txd)
                return true;
        }
        else if (index < RESOURCE_ID_COL)
        {
            if (CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD) == txd)
                return true;
        }
        pRequest = pRequest->GetNext();
    }

    for (int32 i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
    {
        index = ms_channel[0].currentLoading[i];
        if (index != -1)
        {
            if (index < RESOURCE_ID_TXD)
            {
                if (CModelInfo::GetModelInfo(index)->GetTexDictionary() == txd)
                    return true;
            }
#if defined(PLATFORM_LINUX)
            // v1.0.4 (v54): the resource in the channel, not the loop's counter (PC's test of i was never true, so a
            // child TXD being read did not keep its parent: the parent was dropped before its read)
            else if (index >= RESOURCE_ID_TXD && index < RESOURCE_ID_COL)
            {
                if (CStreaming::PortTxdSlotValid(index - RESOURCE_ID_TXD) &&
                    CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD) == txd)
                    return true;
            }
#else
            else if (i >= RESOURCE_ID_TXD && i < RESOURCE_ID_COL)
            {
                if (CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD) == txd)
                    return true;
            }
#endif
        }
        index = ms_channel[1].currentLoading[i];
        if (index != -1)
        {
            if (index < RESOURCE_ID_TXD)
            {
                if (CModelInfo::GetModelInfo(index)->GetTexDictionary() == txd)
                    return true;
            }
#if defined(PLATFORM_LINUX)
            // v1.0.4 (v54): the resource in the channel, not the loop's counter (PC's test of i was never true, so a
            // child TXD being read did not keep its parent: the parent was dropped before its read)
            else if (index >= RESOURCE_ID_TXD && index < RESOURCE_ID_COL)
            {
                if (CStreaming::PortTxdSlotValid(index - RESOURCE_ID_TXD) &&
                    CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD) == txd)
                    return true;
            }
#else
            else if (i >= RESOURCE_ID_TXD && i < RESOURCE_ID_COL)
            {
                if (CTxdStore::GetParentTxdSlot(index - RESOURCE_ID_TXD) == txd)
                    return true;
            }
#endif
        }
    }

    return false;
}

bool CStreaming::RemoveLeastUsedTxds(int32 memory)
{
    CStreamingInfo *pToDelete;
    CStreamingInfo *pPrev;
    int32 index;

    pToDelete = ms_pEndLoadedList->GetPrev();
    while (pToDelete != ms_pStartLoadedList)
    {
        index = (int32)(pToDelete - ms_aInfoForModel);
        pPrev = pToDelete->GetPrev();
        if (index >= RESOURCE_ID_TXD && index < RESOURCE_ID_COL && !pToDelete->IsFlagSet(STRFLAG_LOADSCENE))
        {
            index -= RESOURCE_ID_TXD;
            if (CTxdStore::GetNumRefs(index) == 0)
            {
                // RemoveTxd: the same call, and the original waits on its late copy (40c180), coming out after
                // RemoveUnusedTxds as this does (#3750)
                RemoveTxd(index);
                if (ms_memoryUsed < memory)
                    return true;
            }
        }
        pToDelete = pPrev;
    }

    return false;
}

bool CStreaming::AreAnimsUsedByRequestedModels(int32 index)
{
    CBaseModelInfo *pModelInfo;
    CStreamingInfo *pRequest = ms_pStartRequestedList->GetNext();
    int32 i;

    while (pRequest != ms_pEndRequestedList)
    {
        if (pRequest - ms_aInfoForModel < RESOURCE_ID_TXD)
        {
            pModelInfo = CModelInfo::GetModelInfo((int32)(pRequest - ms_aInfoForModel));
            if (pModelInfo->GetAnimFileIndex() == index)
                return true;
        }
        pRequest = pRequest->GetNext();
    }

    for (i = 0; i < NUM_STREAMING_CHANNEL_MODELS; i++)
    {
        if (ms_channel[0].currentLoading[i] != -1 && ms_channel[0].currentLoading[i] < RESOURCE_ID_TXD)
        {
            pModelInfo = CModelInfo::GetModelInfo(ms_channel[0].currentLoading[i]);
            if (pModelInfo->GetAnimFileIndex() == index)
                return true;
        }
        if (ms_channel[1].currentLoading[i] != -1 && ms_channel[1].currentLoading[i] < RESOURCE_ID_TXD)
        {
            pModelInfo = CModelInfo::GetModelInfo(ms_channel[1].currentLoading[i]);
            if (pModelInfo->GetAnimFileIndex() == index)
                return true;
        }
    }

    return false;
}

void CStreaming::RemoveModelsNotVisibleFromCullzone()
{
}

void CStreaming::RemoveModelsNotVisibleFromCullzoneInSectorList(CPtrList &list)
{
}

void CStreaming::ImGonnaUseStreamingMemory()
{
}

void CStreaming::IHaveUsedStreamingMemory()
{
}

// The flag test is an `&&` whose operator starts a continuation line (the surviving test's branch has column 3 on
// the line after the `if`, here and in SetMissionDoesntRequireModel), one operand being the flag just cleared. Read
// through GetModelFlags, the tests' loads reach instruction selection unforwarded, so the cleared flags are computed
// before the old ones are tested, as in the original. All-IsFlagSet operands also match, but only with the other
// flag first in each function (the columns rule the same order out); plain m_flags reads don't (unconfirmed which).
void CStreaming::SetModelIsDeletable(int32 index)
{
    ms_aInfoForModel[index].ClearFlag(STRFLAG_DONTDELETE);
    if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_MISSION_REQUIRED))
    {
        if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED)
        {
            if (!ms_aInfoForModel[index].InList())
                ms_aInfoForModel[index].AddToList(ms_pStartLoadedList);
        }
        else if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_FORCE_LOAD))
            RemoveModel(index);
    }
}

void CStreaming::SetModelTxdIsDeletable(int32 index)
{
    SetModelIsDeletable(CModelInfo::GetModelInfo(index)->GetTexDictionary() + RESOURCE_ID_TXD);
}

void CStreaming::SetMissionDoesntRequireModel(int32 index)
{
    ms_aInfoForModel[index].ClearFlag(STRFLAG_MISSION_REQUIRED);
    if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_DONTDELETE))
    {
        if (ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED)
        {
            if (!ms_aInfoForModel[index].InList())
                ms_aInfoForModel[index].AddToList(ms_pStartLoadedList);
        }
        else if (!ms_aInfoForModel[index].IsFlagSet(STRFLAG_FORCE_LOAD))
            RemoveModel(index);
    }

    if (index < RESOURCE_ID_TXD)
    {
        int32 txdIndex = CModelInfo::GetModelInfo(index)->GetTexDictionary();
        SetMissionDoesntRequireModel(txdIndex + RESOURCE_ID_TXD);
    }
}

void CStreaming::RequestSpecialModel(int32 index, const char *pName, int32 flags)
{
    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);
    uint32 size, posn;
    int32 txdIndex;
    bool rt;
    int32 PoolIndex;
    CPed *pPed;
    CObject *pObj;

    if (CKeyGen::GetUppercaseKey(pName) == pModelInfo->GetHashKey() &&
        ms_aInfoForModel[index].GetCdPosnAndSize(posn, size))
    {
        RequestModel(index, flags);
        return;
    }
#if defined(PLATFORM_LINUX)
    // the slot gets another file: what was broken about the last one does not hold for it
    if (index >= 0 && index < RESOURCE_ID_TXD)
        gPortModelFailures[index] = 0;
    // v1.0.4 (v54): and its request's clock starts again (stream_telemetry.h)
    PortStreamStampReset(index);
#endif

    if (pModelInfo->GetNumRefs() > 0)
    {
        PoolIndex = CPools::GetPedPool().GetSize();

        while ((PoolIndex--) && pModelInfo->GetNumRefs() > 0)
        {
            pPed = CPools::GetPedPool().GetSlot(PoolIndex);
            // Nested ifs, each a level deeper (line table); `== false` from the IsPlayer call's column.
            if (pPed)
            {
                if (pPed->GetModelIndex() == index)
                {
                    if (pPed->IsPlayer() == false)
                    {
                        if (pPed->CanBeDeletedEvenInVehicle())
                            CTheScripts::RemoveThisPed(pPed);
                    }
                }
            }
        }

        PoolIndex = CPools::GetObjectPool().GetSize();

        while ((PoolIndex--) && pModelInfo->GetNumRefs() > 0)
        {
            pObj = CPools::GetObjectPool().GetSlot(PoolIndex);
            if (pObj)
            {
                if (pObj->GetModelIndex() == index)
                {
                    if (pObj->CanBeDeleted())
                    {
                        CWorld::Remove(pObj);
                        CWorld::RemoveReferencesToDeletedObject(pObj);
                        delete pObj;
                    }
                }
            }
        }
    }

    uint32 oldHashKey = pModelInfo->GetHashKey();
    pModelInfo->SetModelName(pName);

    CBaseModelInfo *pOtherModelInfo = NULL;
    for (int32 i = 0; i < 1000; i++)
    {
        if (CModelInfo::GetModelInfo(i) && CModelInfo::GetModelInfo(i)->GetHashKey() == oldHashKey)
            pOtherModelInfo = CModelInfo::GetModelInfo(i);
    }

    if (pOtherModelInfo)
    {
        txdIndex = pOtherModelInfo->GetTexDictionary();
        if (txdIndex != -1 && CTxdStore::GetTxd(txdIndex))
        {
            CTxdStore::AddRef(txdIndex);
            RemoveModel(index);
            CTxdStore::RemoveRefWithoutDelete(txdIndex);
        }
        else
            RemoveModel(index);
    }
    else
        RemoveModel(index);

    rt = ms_pExtraObjectsDir->FindItem(pName, posn, size);
#if defined(PLATFORM_LINUX)
    // a name the images don't have left posn and size as the stack had them: an empty slot fails cleanly instead,
    // and the log says which name was asked for (CLEO's skin_o.cs, DYOM's actors)
    if (!rt)
    {
        posn = 0;
        size = 0;
    }
    fprintf(stderr, "[streaming] special model %d \"%s\": %s (image %u, %u sectors), txd %s\n", (int)index, pName,
            rt ? "found" : "NOT FOUND in the images' extra models", rt ? (unsigned)(posn >> CDSTREAM_IMAGE_SHIFT) : 0u,
            (unsigned)size, CTxdStore::FindTxdSlot(pName) == -1 ? "generic" : pName);
    // nothing to read: not requested (RequestModel below returns), until the slot is given another name
    if (!rt)
        PortStreamingMarkBroken(index, "its name is in none of the images");
#endif

    pModelInfo->ClearTexDictionary();
    if (CTxdStore::FindTxdSlot(pName) == -1)
        pModelInfo->SetTexDictionary("generic");
    else
        pModelInfo->SetTexDictionary(pName);

    ms_aInfoForModel[index].SetCdPosnAndSize(posn & CDSTREAM_SECTOR_MASK, size);
    ms_aInfoForModel[index].SetCdImage(posn >> CDSTREAM_IMAGE_SHIFT);
    ms_aInfoForModel[index].SetNextModelOnCd(-1);
    RequestModel(index, flags);
}

// an early return for the model already loaded: written as one if round the reload, index and pModelInfo swap registers
void CStreaming::RequestPlayerSection(int32 index, const char *pName, int32 flags)
{
    CClumpModelInfo *pModelInfo = (CClumpModelInfo *)CModelInfo::GetModelInfo(index);
    uint32 size, posn;
    bool rt;

    if (CKeyGen::GetUppercaseKey(pName) == pModelInfo->GetHashKey())
    {
        RequestModel(index, flags);
        return;
    }

    RemoveModel(index);
    pModelInfo->SetModelName(pName);
    pModelInfo->SetHasComplexHierarchy(true);
    rt = ms_pExtraObjectsDir->FindItem(pName, posn, size);
    ms_aInfoForModel[index].SetCdPosnAndSize(posn & CDSTREAM_SECTOR_MASK, size);
    ms_aInfoForModel[index].SetCdImage(posn >> CDSTREAM_IMAGE_SHIFT);
    RequestModel(index, flags);
}

void CStreaming::RequestFile(int32 index, int32 posn, int32 size, int32 image, int32 flags)
{
    uint32 oldSize, oldPosn;

    posn |= image << 24;

    if (ms_aInfoForModel[index].GetCdPosnAndSize(oldPosn, oldSize))
    {
        if (oldPosn == posn && oldSize == size)
        {
            RequestModel(index, flags);
            return;
        }
    }

    RemoveModel(index);
    ms_aInfoForModel[index].SetCdPosnAndSize(posn & CDSTREAM_SECTOR_MASK, size);
    ms_aInfoForModel[index].SetCdImage(image);
    RequestModel(index, flags);
}

void CStreaming::LoadInitialPeds()
{
    RequestModel(MODEL_MALE01, STRFLAG_DONTDELETE);
    StreamCopModels(LEVEL_LOSANGELES);
}

void CStreaming::LoadInitialWeapons()
{
    RequestModel(MODEL_COLT45, STRFLAG_DONTDELETE);
    RequestModel(MODEL_NITESTICK, STRFLAG_DONTDELETE);
    RequestModel(MODEL_MISSILE, STRFLAG_DONTDELETE);
}

// Equivalent: only an encoding differs: cmp bl, dl is 38 d3 in the original, where cl writes 3a da
// The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
int32 CStreaming::GetDefaultCopModel()
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    int32 desiredCop = gCopList[level];

    if (HasModelLoaded(desiredCop))
        return desiredCop;

    for (int32 i = 0; i < MAX_LEVELS; i++)
    {
        if (HasModelLoaded(gCopList[i]))
            return gCopList[i];
    }
    return -1;
}

int32 CStreaming::GetDefaultCopCarModel(Bool bNoBikes)
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    int32 desiredCop;
    int32 desiredCopCar;

    if (gGenerateCopsOnBikes && !bNoBikes && HasModelLoaded(gCopList[COP_LIST_BIKE]) &&
        HasModelLoaded(gCopCarList[COP_LIST_BIKE]))
        return gCopCarList[COP_LIST_BIKE];

    desiredCop = gCopList[level];
    desiredCopCar = gCopCarList[level];

    if (HasModelLoaded(desiredCop) && HasModelLoaded(desiredCopCar))
        return desiredCopCar;

    Int32 LoopMax = COP_LIST_BIKE + 1;
    if (bNoBikes)
        LoopMax = MAX_LEVELS;

    for (int32 i = 0; i < LoopMax; i++)
    {
        if (HasModelLoaded(gCopList[i]) && HasModelLoaded(gCopCarList[i]))
            return gCopCarList[i];
    }
    return -1;
}

// Equivalent: only the encoding of one instruction differs, which no source gives: the original's cmp al, cl at 40a1f1 is 38 c8,
// where cl emits 3a c1. The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
void CStreaming::StreamCopModels(int32 level)
{
    if (CGame::currArea != AREA_MAIN_MAP)
        return;

    if (FindPlayerWanted() && FindPlayerWanted()->GetWantedLevel() < WANTED_LEVEL3 && level != LEVEL_GENERIC &&
        !gDisableCopsOnBikes)
    {
        if (gTimeBeforeChangeVehicles < CTimer::GetTimeInMilliseconds())
        {
            gGenerateCopsOnBikes = !gGenerateCopsOnBikes;
            gTimeBeforeChangeVehicles = CTimer::GetTimeInMilliseconds() + CGeneral::GetRandomNumberInRange(30000, 50000);
        }
        if (gGenerateCopsOnBikes)
            level = COP_LIST_BIKE;
    }
    else
        gGenerateCopsOnBikes = false;

    bool bLoaded = HasModelLoaded(gCopList[level]);
    bool bCarLoaded = HasModelLoaded(gCopCarList[level]);

    if (bLoaded && bCarLoaded)
    {
        for (int32 i = 0; i < MAX_LEVELS; i++)
        {
            if (i != level)
            {
                if (level != COP_LIST_BIKE)
                {
                    SetModelIsDeletable(gCopList[i]);
                    SetModelTxdIsDeletable(gCopList[i]);
                }
                SetModelIsDeletable(gCopCarList[i]);
                SetModelTxdIsDeletable(gCopCarList[i]);
            }
        }
    }

    RequestModel(gCopList[level], STRFLAG_DONTDELETE);
    RequestModel(gCopCarList[level], STRFLAG_DONTDELETE);
}

void CStreaming::DisableCopBikes(bool disable)
{
    gDisableCopsOnBikes = disable;
}

int32 CStreaming::GetDefaultMedicModel()
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    return gMedicList[level];
}

int32 CStreaming::GetDefaultAmbulanceModel()
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    return gAmbulanceList[level];
}

int32 CStreaming::GetDefaultFiremanModel()
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    return gFiremanList[level];
}

int32 CStreaming::GetDefaultCabDriverModel()
{
    static int32 lastCabbie;
    int32 cabbie = gCabDriverList[lastCabbie];

    if (ms_aInfoForModel[cabbie].GetStatus() != STRINFO_NOTLOADED)
        return cabbie;

    int32 level = CTheZones::GetLevelPlayerIsIn();
    if (level != LEVEL_GENERIC)
        lastCabbie = level * 2 + CGeneral::GetRandomNumberInRange(0, 2) - 2;

    return gCabDriverList[lastCabbie];
}

int32 CStreaming::GetDefaultFireEngineModel()
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    return gFireEngineList[level];
}

bool CStreaming::StreamAmbulanceAndMedic(bool bInMemory)
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    // medic and ambulance are unused: libGTASA's DWARF declares them here, with no location
    int32 medic;
    int32 ambulance;

    SetModelIsDeletable(gMedicList[LEVEL_LOSANGELES]);
    SetModelTxdIsDeletable(gMedicList[LEVEL_LOSANGELES]);
    SetModelIsDeletable(gMedicList[LEVEL_SANFRANCISCO]);
    SetModelTxdIsDeletable(gMedicList[LEVEL_SANFRANCISCO]);
    SetModelIsDeletable(gMedicList[LEVEL_LASVEGAS]);
    SetModelTxdIsDeletable(gMedicList[LEVEL_LASVEGAS]);
    SetModelIsDeletable(gAmbulanceList[LEVEL_LOSANGELES]);
    SetModelTxdIsDeletable(gAmbulanceList[LEVEL_LOSANGELES]);
    SetModelIsDeletable(gAmbulanceList[LEVEL_SANFRANCISCO]);
    SetModelTxdIsDeletable(gAmbulanceList[LEVEL_SANFRANCISCO]);
    SetModelIsDeletable(gAmbulanceList[LEVEL_LASVEGAS]);
    SetModelTxdIsDeletable(gAmbulanceList[LEVEL_LASVEGAS]);

    if (level == LEVEL_GENERIC || !bInMemory)
        return false;
    RequestModel(gMedicList[level], STRFLAG_FORCE_LOAD);
    RequestModel(gAmbulanceList[level], STRFLAG_FORCE_LOAD);
    if (HasModelLoaded(gMedicList[level]) && HasModelLoaded(gAmbulanceList[level]))
        return true;
    return false;
}

// Equivalent: only an encoding differs, near the end, 2 bytes
// The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
bool CStreaming::StreamFireEngineAndFireman(bool bInMemory)
{
    int32 level = CTheZones::GetLevelPlayerIsIn();
    // medic and ambulance are unused: libGTASA's DWARF declares them here, with no location
    int32 medic;
    int32 ambulance;

    SetModelIsDeletable(gFiremanList[LEVEL_LOSANGELES]);
    SetModelTxdIsDeletable(gFiremanList[LEVEL_LOSANGELES]);
    SetModelIsDeletable(gFiremanList[LEVEL_SANFRANCISCO]);
    SetModelTxdIsDeletable(gFiremanList[LEVEL_SANFRANCISCO]);
    SetModelIsDeletable(gFiremanList[LEVEL_LASVEGAS]);
    SetModelTxdIsDeletable(gFiremanList[LEVEL_LASVEGAS]);
    SetModelIsDeletable(gFireEngineList[LEVEL_LOSANGELES]);
    SetModelTxdIsDeletable(gFireEngineList[LEVEL_LOSANGELES]);
    SetModelIsDeletable(gFireEngineList[LEVEL_SANFRANCISCO]);
    SetModelTxdIsDeletable(gFireEngineList[LEVEL_SANFRANCISCO]);
    SetModelIsDeletable(gFireEngineList[LEVEL_LASVEGAS]);
    SetModelTxdIsDeletable(gFireEngineList[LEVEL_LASVEGAS]);

    if (level == LEVEL_GENERIC || !bInMemory)
        return false;
    RequestModel(gFiremanList[level], STRFLAG_FORCE_LOAD);
    RequestModel(gFireEngineList[level], STRFLAG_FORCE_LOAD);
    if (HasModelLoaded(gFiremanList[level]) && HasModelLoaded(gFireEngineList[level]))
        return true;
    return false;
}

void CStreaming::StreamZoneModels(const CVector &posn)
{
    int32 index, i, index2;

    if (!CPopCycle::m_pCurrZoneInfo)
        return;

    if (CCheat::IsPopulationCheatActive())
        return;

    if (CPopCycle::m_pCurrZoneInfo->ZonePopulationType != ms_currentZoneType)
    {
        int32 pedsLoaded = ms_numPedsLoaded;

        for (i = 0; i < MAX_PEDS_LOADED; i++)
        {
            if (ms_pedsLoaded[i] >= 0)
            {
                SetModelIsDeletable(ms_pedsLoaded[i]);
                SetModelTxdIsDeletable(ms_pedsLoaded[i]);
                ms_pedsLoaded[i] = -1;
            }
        }

        ms_currentZoneType = CPopCycle::m_pCurrZoneInfo->ZonePopulationType;
        ms_numPedsLoaded = 0;

        if (pedsLoaded < 4)
            pedsLoaded = 4;
        for (i = 0; i < pedsLoaded; i++)
        {
            index = CPopCycle::PickPedMIToStreamInForCurrentZone();
            if (index >= 0)
            {
                RequestModel(index, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
                ms_aInfoForModel[index].ClearFlag(STRFLAG_DONTDELETE);
                ms_pedsLoaded[i] = index;
                ms_numPedsLoaded++;
            }
            else
                ms_pedsLoaded[i] = -1;
        }

        timeBeforeNextLoad = 300;
    }

    if (timeBeforeNextLoad < 0)
    {
        for (i = 0; i < MAX_PEDS_LOADED; i++)
        {
            index = ms_pedsLoaded[i];
            if (index == -1 || CModelInfo::GetModelInfo(index)->GetNumRefs() == 0)
                break;
        }

        if (i != MAX_PEDS_LOADED)
        {
            index2 = CPopCycle::PickPedMIToStreamInForCurrentZone();
            if (index2 != index && index2 >= 0)
            {
                RequestModel(index2, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
                ms_aInfoForModel[index2].ClearFlag(STRFLAG_DONTDELETE);
                if (ms_numPedsLoaded == MAX_PEDS_LOADED)
                {
                    SetModelIsDeletable(index);
                    SetModelTxdIsDeletable(index);
                    ms_pedsLoaded[i] = -1;
                }
                else
                {
                    ms_numPedsLoaded++;
                }

                i = 0;
                while (ms_pedsLoaded[i] >= 0)
                    i++;
                ms_pedsLoaded[i] = index2;
                timeBeforeNextLoad = 300;
            }
        }
    }
    else
        timeBeforeNextLoad--;

    if (timeBeforeNextGangLoad < 0)
    {
        timeBeforeNextGangLoad = 550;
        Int32 OldGangMemberToLoad = CurrentGangMemberToLoad;
        CurrentGangMemberToLoad = (CurrentGangMemberToLoad + 1) % MAX_PEDS_IN_PED_GROUP;

        // ped groups 18 to 27: the gangs (unnamed)
        for (i = 0; i < NUM_GANGS; i++)
        {
            int32 mask = 1 << i;
            if (ms_loadedGangs & mask)
            {
                Int32 NumPedsInGroup = CPopulation::GetNumPedsInGroup(i + POPCYCLE_TYPEGROUPS, POP_WORLD_ZONE_DEFAULT);
                Int32 OldInMemory1 = OldGangMemberToLoad % NumPedsInGroup;
                Int32 OldInMemory2 = (OldGangMemberToLoad + 1) % NumPedsInGroup;
                Int32 NewInMemory1 = CurrentGangMemberToLoad % NumPedsInGroup;
                Int32 NewInMemory2 = (CurrentGangMemberToLoad + 1) % NumPedsInGroup;

                for (Int32 Index = 0; Index < NumPedsInGroup; Index++)
                {
                    if ((Index == OldInMemory1 || Index == OldInMemory2) &&
                        !(Index == NewInMemory1 || Index == NewInMemory2))
                    {
                        SetModelIsDeletable(
                            CPopulation::GetPedGroupPed(i + POPCYCLE_TYPEGROUPS, Index, POP_WORLD_ZONE_DEFAULT));
                        SetModelTxdIsDeletable(
                            CPopulation::GetPedGroupPed(i + POPCYCLE_TYPEGROUPS, Index, POP_WORLD_ZONE_DEFAULT));
                    }
                    else if ((Index == NewInMemory1 || Index == NewInMemory2) &&
                             !(Index == OldInMemory1 || Index == OldInMemory2))
                        RequestModel(
                            CPopulation::GetPedGroupPed(i + POPCYCLE_TYPEGROUPS, Index, POP_WORLD_ZONE_DEFAULT),
                            STRFLAG_DONTDELETE);
                }
            }
        }
    }
    else
        timeBeforeNextGangLoad--;
}

void CStreaming::StreamZoneModels_Gangs(const CVector &posn)
{
    Int32 i;

    if (!CPopCycle::m_pCurrZoneInfo)
        return;

    int32 requiredGangs = 0;
    int32 requiredGangCars = 0;

    // ped and car groups 18 to 27: the gangs (unnamed)
    for (i = 0; i < NUM_GANGS; i++)
    {
        if (CPopCycle::m_pCurrZoneInfo->aGangStrengths[i])
            requiredGangs |= 1 << i;
    }

    if (CCheat::IsCheatActive(CCheat::GANGLAND_CHEAT))
        requiredGangs |= 0xff;

    CGangWars::TellStreamingWhichGangsAreNeeded(&requiredGangs);

    requiredGangCars = requiredGangs;

    if (requiredGangs != ms_loadedGangs || requiredGangCars != ms_loadedGangCars)
    {
        for (i = 0; i < NUM_GANGS; i++)
        {
            int32 mask = 1 << i;

            if ((requiredGangs & mask) && !(ms_loadedGangs & mask))
            {
                RequestModel(CPopulation::GetPedGroupPed(i + POPCYCLE_TYPEGROUPS,
                                                         CurrentGangMemberToLoad %
                                                             CPopulation::GetNumPedsInGroup(i + POPCYCLE_TYPEGROUPS,
                                                                                            POP_WORLD_ZONE_DEFAULT),
                                                         POP_WORLD_ZONE_DEFAULT),
                             STRFLAG_FORCE_LOAD);
                RequestModel(CPopulation::GetPedGroupPed(i + POPCYCLE_TYPEGROUPS,
                                                         (CurrentGangMemberToLoad + 1) %
                                                             CPopulation::GetNumPedsInGroup(i + POPCYCLE_TYPEGROUPS,
                                                                                            POP_WORLD_ZONE_DEFAULT),
                                                         POP_WORLD_ZONE_DEFAULT),
                             STRFLAG_FORCE_LOAD);
                ms_loadedGangs |= mask;
            }
            else if (!(requiredGangs & mask) && (ms_loadedGangs & mask))
            {
                for (Int32 C = 0; C < CPopulation::GetNumPedsInGroup(i + POPCYCLE_TYPEGROUPS, POP_WORLD_ZONE_DEFAULT);
                     C++)
                {
                    SetModelIsDeletable(
                        CPopulation::GetPedGroupPed(i + POPCYCLE_TYPEGROUPS, C, POP_WORLD_ZONE_DEFAULT));
                    SetModelTxdIsDeletable(
                        CPopulation::GetPedGroupPed(i + POPCYCLE_TYPEGROUPS, C, POP_WORLD_ZONE_DEFAULT));
                }
                ms_loadedGangs &= ~mask;
            }

            if (CPopulation::m_LoadedGangCars[i].CountMembers() >= 1)
                continue;

            if ((requiredGangCars & mask) && !(ms_loadedGangCars & mask))
            {
                Int32 RandomIndex =
                    CGeneral::GetRandomNumber() % CPopulation::GetNumCarsInGroup(i + POPCYCLE_TYPEGROUPS);
                Int32 MI = CPopulation::GetCarGroupCar(i + POPCYCLE_TYPEGROUPS, RandomIndex);
                if (!HasModelLoaded(MI))
                    RequestModel(MI, STRFLAG_FORCE_LOAD);
            }
            else if (!(requiredGangCars & mask) && (ms_loadedGangCars & mask))
            {
                CLoadedCarGroup TempList = CPopulation::m_LoadedGangCars[i];
                for (Int32 C = 0; C < TempList.CountMembers(); C++)
                {
                    Int32 ToBeRemovedMI = TempList.GetMember(C);
                    bool bStillNeeded = false;

                    for (Int32 A = 0; A < CPopulation::m_AppropriateLoadedCars.CountMembers(); A++)
                    {
                        if (ToBeRemovedMI == CPopulation::m_AppropriateLoadedCars.GetMember(A))
                            bStillNeeded = true;
                    }

                    for (Int32 GangLoop = 0; GangLoop < NUM_GANGS; GangLoop++)
                    {
                        if (GangLoop != i)
                        {
                            if (ms_loadedGangs & (1 << GangLoop))
                            {
                                for (Int32 K = 0; K < MAX_CARS_IN_CAR_GROUP; K++)
                                {
                                    if (!CPopulation::GetCarGroupCarIsEmpty(GangLoop + POPCYCLE_TYPEGROUPS, K))
                                    {
                                        if (CPopulation::GetCarGroupCar(GangLoop + POPCYCLE_TYPEGROUPS, K) ==
                                            ToBeRemovedMI)
                                            bStillNeeded = true;
                                    }
                                }
                            }
                        }
                    }

                    if (!bStillNeeded)
                    {
                        SetModelIsDeletable(ToBeRemovedMI);
                        SetModelTxdIsDeletable(ToBeRemovedMI);
                    }
                }
            }
        }

        ms_loadedGangCars = requiredGangCars;
    }
}

void CStreaming::ReclassifyLoadedCars()
{
    CLoadedCarGroup Temp1 = CPopulation::m_AppropriateLoadedCars;
    CLoadedCarGroup Temp2 = CPopulation::m_InAppropriateLoadedCars;

    CPopulation::m_AppropriateLoadedCars.Clear();
    CPopulation::m_InAppropriateLoadedCars.Clear();

    for (Int32 C = 0; C < Temp1.CountMembers(); C++)
    {
        Int32 MI = Temp1.GetMember(C);
        if (IsCarModelNeededInCurrentZone(MI))
            CPopulation::m_AppropriateLoadedCars.AddMember(MI);
        else
            CPopulation::m_InAppropriateLoadedCars.AddMember(MI);
    }

    for (Int32 C = 0; C < Temp2.CountMembers(); C++)
    {
        Int32 MI = Temp2.GetMember(C);
        if (IsCarModelNeededInCurrentZone(MI))
            CPopulation::m_AppropriateLoadedCars.AddMember(MI);
        else
            CPopulation::m_InAppropriateLoadedCars.AddMember(MI);
    }
}

// Equivalent: only the padding differs: a 2-byte lea ebx, [ebx] in the original, which no source gives
// The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
bool CStreaming::IsCarModelNeededInCurrentZone(Int32 MI)
{
    if (!CPopCycle::m_pCurrZoneInfo)
        return false;

    if (CCheat::IsCheatActive(CCheat::BEACHPARTY_CHEAT))
        return CPopulation::IsCarInCarGroup(POPCYCLE_GROUP_BEACHFOLK, MI);
    if (CCheat::IsCheatActive(CCheat::COUNTRYSIDEINVASION_CHEAT))
        return CPopulation::IsCarInCarGroup(POPCYCLE_GROUP_FARMERS, MI);
    if (CCheat::IsCheatActive(CCheat::ALLCARSARESHIT_CHEAT))
        return CPopulation::IsCarInCarGroup(POP_CAR_GROUP_CHEAP_CARS, MI);
    if (CCheat::IsCheatActive(CCheat::ALLCARSAREGREAT_CHEAT))
        return CPopulation::IsCarInCarGroup(POP_CAR_GROUP_GREAT_CARS, MI);
    if (CCheat::IsCheatActive(CCheat::NINJA_CHEAT))
        return CPopulation::IsCarInCarGroup(POP_CAR_GROUP_NINJA, MI);
    if (CCheat::IsCheatActive(CCheat::FUNHOUSE_CHEAT))
        return CPopulation::IsCarInCarGroup(POP_CAR_GROUP_FUNHOUSE, MI);

    for (Int32 PopGroup = 0; PopGroup < POPCYCLE_TYPEGROUPS; PopGroup++)
    {
        if (CPopCycle::m_nPercTypeGroup[CPopCycle::m_nCurrentTimeIndex][CPopCycle::m_nCurrentTimeOfWeek]
                                       [CPopCycle::m_pCurrZoneInfo->ZonePopulationType][PopGroup] > 0 &&
            CPopulation::IsCarInCarGroup(PopGroup, MI))
            return true;
    }

    for (Int32 Gang = 0; Gang < NUM_GANGS; Gang++)
    {
        if (CPopCycle::m_pCurrZoneInfo->aGangStrengths[Gang] > 0 && CPopulation::IsCarInCarGroup(Gang + POPCYCLE_TYPEGROUPS, MI))
            return true;
    }

    return false;
}

// Equivalent: only padding differs, which no source gives: the original's two loop-alignment leas are 8d 1b and 8d 09, where cl
// emits 8d 9b 00000000 and 8d 49 00, and the five bytes this saves sit after its ret as ff eb 99 eb 81. The cracked exe
// jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
void CStreaming::RemoveCurrentZonesModels()
{
    int32 i;

    for (i = 0; i < MAX_PEDS_LOADED; i++)
    {
        if (ms_pedsLoaded[i] >= 0)
        {
            SetModelIsDeletable(ms_pedsLoaded[i]);
            SetModelTxdIsDeletable(ms_pedsLoaded[i]);
            ms_pedsLoaded[i] = -1;
        }
    }
    ms_numPedsLoaded = 0;

    RequestModel(MODEL_MALE01, STRFLAG_DONTDELETE);

    for (i = 0; i < NUM_GANGS; i++)
    {
        for (Int32 C = 0; C < 5; C++)
        {
            if (!CPopulation::GetPedGroupPedIsEmpty(i + POPCYCLE_TYPEGROUPS, C, POP_WORLD_ZONE_DEFAULT))
            {
                SetModelIsDeletable(
                    CPopulation::m_PedGroups[CPopulation::m_TranslationArray[i + POPCYCLE_TYPEGROUPS][0]][C]);
                SetModelTxdIsDeletable(
                    CPopulation::m_PedGroups[CPopulation::m_TranslationArray[i + POPCYCLE_TYPEGROUPS][0]][C]);
            }
        }
    }

    ms_currentZoneType = -1;
    ms_loadedGangs = 0;
    ms_loadedGangCars = 0;
}

bool CStreaming::RemoveLoadedZoneModel()
{
    Int32 i, MI;

    if (ms_currentZoneType == -1)
        return false;

    if (CCheat::IsPopulationCheatActive())
        return false;

    for (i = 0; i < MAX_PEDS_LOADED; i++)
    {
        MI = ms_pedsLoaded[i];
        if (MI >= 0)
        {
            if (HasModelLoaded(MI) &&
                !ms_aInfoForModel[MI].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED) &&
                CModelInfo::GetModelInfo(MI)->GetNumRefs() == 0)
            {
                RemoveModel(MI);
                return true;
            }
        }
    }

    return false;
}

void CStreaming::RemoveInappropriatePedModels()
{
    if (CPopCycle::m_pCurrZoneInfo)
    {
        for (Int32 i = 0; i < MAX_PEDS_LOADED; i++)
        {
            if (ms_pedsLoaded[i] >= 0 && !CPopCycle::IsPedAppropriateForCurrentZone(ms_pedsLoaded[i]))
            {
                SetModelIsDeletable(ms_pedsLoaded[i]);
                SetModelTxdIsDeletable(ms_pedsLoaded[i]);
                ms_pedsLoaded[i] = -1;
                ms_numPedsLoaded--;
            }
        }
    }
    else
    {
        for (Int32 i = 0; i < MAX_PEDS_LOADED; i++)
        {
            if (ms_pedsLoaded[i] >= 0)
            {
                SetModelIsDeletable(ms_pedsLoaded[i]);
                SetModelTxdIsDeletable(ms_pedsLoaded[i]);
                ms_pedsLoaded[i] = -1;
            }
        }
        ms_numPedsLoaded = 0;
    }
}

void CStreaming::RequestSpecialChar(int32 index, const char *pName, int32 flags)
{
    RequestSpecialModel(index + MODEL_SPECIAL01, pName, flags);
}

bool CStreaming::HasSpecialCharLoaded(int32 index)
{
    return HasModelLoaded(index + MODEL_SPECIAL01);
}

void CStreaming::SetSpecialCharIsDeletable(int32 index)
{
    SetModelIsDeletable(index + MODEL_SPECIAL01);
}

void CStreaming::SetMissionDoesntRequireSpecialChar(int32 index)
{
    SetMissionDoesntRequireModel(index + MODEL_SPECIAL01);
}

void CStreaming::LoadInitialVehicles()
{
}

void CStreaming::LoadZoneVehicle(const CVector &posn)
{
    if (CPopCycle::m_pCurrZoneInfo == NULL)
        return;
    CZoneInfo *pCurrZoneInfo;
    int32 CarModel;

    pCurrZoneInfo = CTheZones::GetZoneInfo(&posn, NULL);
    CarModel = CCarCtrl::ChooseCarModelToLoad(CPopCycle::PickARandomGroupOfOtherPeds());
    if (CarModel >= 0)
    {
        RequestModel(CarModel, STRFLAG_FORCE_LOAD);
    }
}

// Equivalent: only the encoding of one instruction differs, which no source gives: the original's cmp cl, al at 40b5b0 is 38 c1,
// where cl emits 3a c8. The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
void CStreaming::StreamOneNewCar()
{
    Int32 MI = -1;

    if (!CPopCycle::m_pCurrZoneInfo)
        return;

    if (CCheat::IsCheatActive(CCheat::BEACHPARTY_CHEAT))
        MI = CCarCtrl::ChooseCarModelToLoad(POPCYCLE_GROUP_BEACHFOLK);
    else if (CCheat::IsCheatActive(CCheat::COUNTRYSIDEINVASION_CHEAT))
        MI = CCarCtrl::ChooseCarModelToLoad(POPCYCLE_GROUP_FARMERS);
    else if (CCheat::IsCheatActive(CCheat::ALLCARSARESHIT_CHEAT))
        MI = CCarCtrl::ChooseCarModelToLoad(POP_CAR_GROUP_CHEAP_CARS);
    else if (CCheat::IsCheatActive(CCheat::ALLCARSAREGREAT_CHEAT))
        MI = CCarCtrl::ChooseCarModelToLoad(POP_CAR_GROUP_GREAT_CARS);
    else if (CCheat::IsCheatActive(CCheat::NINJA_CHEAT))
        MI = CCarCtrl::ChooseCarModelToLoad(POP_CAR_GROUP_NINJA);
    else if (CCheat::IsCheatActive(CCheat::FUNHOUSE_CHEAT))
        MI = CCarCtrl::ChooseCarModelToLoad(POP_CAR_GROUP_FUNHOUSE);
    else
    {
        if (m_bBoatsNeeded)
        {
            if (CPopulation::m_LoadedBoats.CountMembers() < 2 ||
                (CPopulation::m_LoadedBoats.CountMembers() <= 2 && (CGeneral::GetRandomNumber() & 7) == 3))
            {
                MI = CCarCtrl::ChooseCarModelToLoad(POP_CAR_GROUP_BOATS);
            }
        }

        if (MI < 0)
        {
            static UInt32 LastLoadedTaxi;
            Int32 TaxiToLoad = -1;

            // the taxis (models 420 and 438, unnamed)
            if (!HasModelLoaded(MODEL_TAXI) && !HasModelLoaded(MODEL_CABBIE))
            {
                if (LastLoadedTaxi == MODEL_TAXI)
                {
                    if (IsCarModelNeededInCurrentZone(MODEL_CABBIE))
                        TaxiToLoad = MODEL_CABBIE;
                    else if (IsCarModelNeededInCurrentZone(MODEL_TAXI))
                        TaxiToLoad = MODEL_TAXI;
                }
                else
                {
                    if (IsCarModelNeededInCurrentZone(MODEL_TAXI))
                        TaxiToLoad = MODEL_TAXI;
                    else if (IsCarModelNeededInCurrentZone(MODEL_CABBIE))
                        TaxiToLoad = MODEL_CABBIE;
                }

                if (TaxiToLoad != -1)
                {
                    MI = TaxiToLoad;
                    LastLoadedTaxi = TaxiToLoad;
                }
            }

            if (MI < 0)
            {
                Int32 Group = CPopCycle::PickARandomGroupOfOtherPeds();
                MI = CCarCtrl::ChooseCarModelToLoad(Group);
            }
        }
    }

    if (MI >= 0)
    {
        RequestModel(MI, STRFLAG_FORCE_LOAD);
        CPopulation::LoadSpecificDriverModelsForCar(MI);
    }
}

bool CStreaming::PlayerIsFlyingFast()
{
    CVehicle *pVeh = FindPlayerVehicle();

    if (pVeh)
    {
        if (pVeh->GetVehicleType() == VEHICLE_TYPE_PLANE ||
            (pVeh->GetVehicleType() == VEHICLE_TYPE_HELI && pVeh->GetMoveSpeed().Magnitude2D() > 0.1f))
            return true;
    }
    return false;
}

void CStreaming::StreamVehiclesAndPeds_Always(const CVector &posn)
{
    if (PlayerIsFlyingFast())
        return;

    if (!(CTimer::m_FrameCounter & 63))
    {
        if (CPopulation::m_AppropriateLoadedCars.CountMembers() < 3)
            StreamOneNewCar();
    }

    StreamZoneModels_Gangs(posn);

    static Int32 LoadCarPopType;
    if (CPopCycle::m_pCurrZoneInfo && CPopCycle::m_pCurrZoneInfo->ZonePopulationType != LoadCarPopType)
    {
        ReclassifyLoadedCars();
        LoadCarPopType = CPopCycle::m_pCurrZoneInfo->ZonePopulationType;
    }
}

void CStreaming::StreamVehiclesAndPeds()
{
    static int32 timeBeforeNextLoad;
    // unused; libGTASA's DWARF lists it with the statics (its DIE before the located locals, no location)
    static int32 modelQualityClass;
    int32 time;

    // models (unnamed): 427 enforcer, 285 swat, 490 fbi rancher, 286 fbi, 432 rhino, 433 barracks, 287 army,
    // 497 police maverick, 488 news chopper; ped group 28: the dealers
    StreamCopModels(CTheZones::GetLevelPlayerIsIn());

    if (FindPlayerWanted()->AreSwatRequired())
    {
        RequestModel(MODEL_ENFORCER, STRFLAG_DONTDELETE);
        RequestModel(MODEL_SWAT, STRFLAG_DONTDELETE);
    }
    else
    {
        SetModelIsDeletable(MODEL_ENFORCER);
        if (!HasModelLoaded(MODEL_ENFORCER))
        {
            SetModelIsDeletable(MODEL_SWAT);
        }
    }

    if (FindPlayerWanted()->AreFbiRequired())
    {
        RequestModel(MODEL_FBIRANCH, STRFLAG_DONTDELETE);
        RequestModel(MODEL_FBI, STRFLAG_DONTDELETE);
    }
    else
    {
        SetModelIsDeletable(MODEL_FBIRANCH);
        if (!HasModelLoaded(MODEL_FBIRANCH))
        {
            SetModelIsDeletable(MODEL_FBI);
        }
    }

    if (FindPlayerWanted()->AreArmyRequired())
    {
        RequestModel(MODEL_RHINO, STRFLAG_DONTDELETE);
        RequestModel(MODEL_BARRACKS, STRFLAG_DONTDELETE);
        RequestModel(MODEL_ARMY, STRFLAG_DONTDELETE);
    }
    else
    {
        SetModelIsDeletable(MODEL_BARRACKS);
        SetModelIsDeletable(MODEL_RHINO);
        if (!HasModelLoaded(MODEL_BARRACKS) && !HasModelLoaded(MODEL_RHINO))
        {
            SetModelIsDeletable(MODEL_ARMY);
        }
    }

    if (FindPlayerWanted()->NumOfHelisRequired() > 0)
    {
        RequestModel(MODEL_POLMAV, STRFLAG_DONTDELETE);
        if (FindPlayerWanted()->NumOfHelisRequired() > 1 && CWanted::bUseNewsHeliInAdditionToPolice)
            RequestModel(MODEL_VCNMAV, STRFLAG_DONTDELETE);
        else
        {
            SetModelIsDeletable(MODEL_VCNMAV);
        }
    }
    else
    {
        SetModelIsDeletable(MODEL_VCNMAV);
        SetModelIsDeletable(MODEL_POLMAV);
    }

    Int32 WhichDealer = -1;
    if (CPopCycle::ShouldDealerBeStreamedIn())
    {
        if (CWeather::WeatherRegion == WEATHERREGION_SF)
            WhichDealer = 3;
        else if (CPopCycle::m_pCurrZoneInfo)
        {
            if (CPopCycle::m_pCurrZoneInfo->ZonePopulationRace & POPRACE_B)
                WhichDealer = 0;
            else if (CPopCycle::m_pCurrZoneInfo->ZonePopulationRace & POPRACE_W)
                WhichDealer = 1;
            else
                WhichDealer = 2;
        }
    }

    for (Int32 C = 0; C < CPopulation::GetNumPedsInGroup(POP_PED_GROUP_DEALERS, POP_WORLD_ZONE_DEFAULT); C++)
    {
        if (C == WhichDealer)
            RequestModel(CPopulation::GetPedGroupPed(POP_PED_GROUP_DEALERS, C, POP_WORLD_ZONE_DEFAULT),
                         STRFLAG_DONTDELETE);
        else
        {
            SetModelIsDeletable(CPopulation::GetPedGroupPed(POP_PED_GROUP_DEALERS, C, POP_WORLD_ZONE_DEFAULT));
        }
    }

    if (timeBeforeNextLoad < 0)
    {
        if (ms_vehiclesLoaded.CountMembers() <= desiredNumVehiclesLoaded && CPopCycle::m_pCurrZoneInfo)
        {
            StreamOneNewCar();
            timeBeforeNextLoad = 350;
        }
    }
    else
        timeBeforeNextLoad--;

    if (m_bStreamHarvesterModelsThisFrame)
    {
        RequestModel(MI_HARVESTERBODYPART1, STRFLAG_DONTDELETE);
        RequestModel(MI_HARVESTERBODYPART2, STRFLAG_DONTDELETE);
        RequestModel(MI_HARVESTERBODYPART3, STRFLAG_DONTDELETE);
        RequestModel(MI_HARVESTERBODYPART4, STRFLAG_DONTDELETE);
        m_bHarvesterModelsRequested = true;
    }
    else
    {
        if (m_bHarvesterModelsRequested)
        {
            RemoveModel(MI_HARVESTERBODYPART1);
            RemoveModel(MI_HARVESTERBODYPART2);
            RemoveModel(MI_HARVESTERBODYPART3);
            RemoveModel(MI_HARVESTERBODYPART4);
            m_bHarvesterModelsRequested = false;
        }
    }
    m_bStreamHarvesterModelsThisFrame = false;
}

void CStreaming::PossiblyStreamCarOutAfterCreation(Int32 MI)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(MI);

    if (pModelInfo->GetFlag(VEHICLE_MODINFO_FLAGS_STREAM_OUT_QUICKLY))
    {
        if (CGeneral::GetRandomNumber() & 1)
            SetModelIsDeletable(MI);
    }
}

bool CStreaming::WeAreTryingToPhaseVehicleOut(Int32 MI)
{
    return ms_aInfoForModel[MI].GetStatus() == STRINFO_LOADED &&
           (ms_aInfoForModel[MI].m_nextIndex >= 0 || ms_aInfoForModel[MI].m_prevIndex >= 0);
}

void CStreaming::ClearSlots(Int32 SlotsToClear)
{
    for (Int32 C = 0; C < SlotsToClear; C++)
    {
        if (ms_pedsLoaded[C] >= 0)
        {
            SetModelIsDeletable(ms_pedsLoaded[C]);
            SetModelTxdIsDeletable(ms_pedsLoaded[C]);
            ms_pedsLoaded[C] = -1;
            ms_numPedsLoaded--;
        }
    }
}

void CStreaming::StreamPedsForInterior(Int32 InteriorType)
{
    // ped groups 29 to 32: the shop keepers, office workers, husbands and wives (unnamed)
    switch (InteriorType)
    {
    case 0:
    {
        Int32 IndexHusband =
            CGeneral::GetRandomNumber() %
            CPopulation::GetNumPedsInGroup(POP_PED_GROUP_HUSBANDS, POP_WORLD_ZONE_DEFAULT);
        Int32 IndexWife = IndexHusband - CGeneral::GetRandomNumberInRange(-3, 3);
        IndexWife = MAX(0, IndexWife);
        IndexWife = MIN(CPopulation::GetNumPedsInGroup(POP_PED_GROUP_WIVES, POP_WORLD_ZONE_DEFAULT) - 1, IndexWife);
        Int32 HusbandMI =
            CPopulation::GetPedGroupPed(POP_PED_GROUP_HUSBANDS, IndexHusband, CPopulation::CurrentWorldZone);
        Int32 WifeMI = CPopulation::GetPedGroupPed(POP_PED_GROUP_WIVES, IndexWife, CPopulation::CurrentWorldZone);

        ClearSlots(2);

        RequestModel(HusbandMI, STRFLAG_FORCE_LOAD);
        ms_pedsLoaded[0] = HusbandMI;
        ms_numPedsLoaded++;

        RequestModel(WifeMI, STRFLAG_FORCE_LOAD);
        ms_pedsLoaded[1] = WifeMI;
        ms_numPedsLoaded++;
        break;
    }
    case 1:
    {
        Int32 IndexShopKeeper =
            CGeneral::GetRandomNumber() %
            CPopulation::GetNumPedsInGroup(POP_PED_GROUP_SHOPKEEPERS, POP_WORLD_ZONE_DEFAULT);
        Int32 ShopKeeperMI =
            CPopulation::GetPedGroupPed(POP_PED_GROUP_SHOPKEEPERS, IndexShopKeeper, CPopulation::CurrentWorldZone);

        ClearSlots(1);

        RequestModel(ShopKeeperMI, STRFLAG_FORCE_LOAD);
        ms_pedsLoaded[0] = ShopKeeperMI;
        ms_numPedsLoaded++;
        break;
    }
    case 2:
    {
        ClearSlots(MAX_PEDS_LOADED);

        Int32 RandomIndex =
            CGeneral::GetRandomNumberInRange(0, CPopulation::GetNumPedsInGroup(POP_PED_GROUP_OFFICE_WORKERS,
                                                                               POP_WORLD_ZONE_DEFAULT));
        for (Int32 C = 0; C < MAX_PEDS_LOADED; C++)
        {
            Int32 OfficeWorkerMI = CPopulation::GetPedGroupPed(
                POP_PED_GROUP_OFFICE_WORKERS,
                (RandomIndex + C) %
                    CPopulation::GetNumPedsInGroup(POP_PED_GROUP_OFFICE_WORKERS, POP_WORLD_ZONE_DEFAULT),
                CPopulation::CurrentWorldZone);
            RequestModel(OfficeWorkerMI, STRFLAG_FORCE_LOAD);
            ms_pedsLoaded[C] = OfficeWorkerMI;
            ms_numPedsLoaded++;
        }
        break;
    }
    }
}

Int32 CStreaming::FindMIPedSlotForInterior(Int32 Slot)
{
    for (Int32 C = 0; C < MAX_PEDS_LOADED; C++)
    {
        Int32 MI = ms_pedsLoaded[(Slot + C) % MAX_PEDS_LOADED];
        if (MI >= 0 && HasModelLoaded(MI))
            return MI;
    }
    return MODEL_MALE01;
}

bool CStreaming::AddToLoadedVehiclesList(Int32 MI)
{
    ((CVehicleModelInfo *)CModelInfo::GetModelInfo(MI))->ResetNumTimesUsed();

    if (CPopulation::IsCarInCarGroup(POP_CAR_GROUP_BOATS, MI))
        CPopulation::m_LoadedBoats.AddMember(MI);
    else
    {
        if (IsCarModelNeededInCurrentZone(MI))
            CPopulation::m_AppropriateLoadedCars.AddMember(MI);
        else
            CPopulation::m_InAppropriateLoadedCars.AddMember(MI);
    }

    for (Int32 Gang = 0; Gang < NUM_GANGS; Gang++)
    {
        if (CPopulation::IsCarInCarGroup(Gang + POPCYCLE_TYPEGROUPS, MI))
            CPopulation::m_LoadedGangCars[Gang].AddMember(MI);
    }

    ms_vehiclesLoaded.AddMember(MI);
    return true;
}

// Equivalent: only encodings and padding differ, which no source gives: the original's loop-alignment lea is 8d 09 where cl
// emits 8d 49 00, its [esi + edi] loads swap base and index (8b 04 3e, where cl emits 8b 04 37), and the byte this saves
// sits after its ret. The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
void CStreaming::StreamPedsIntoRandomSlots(Int32 *pMI)
{
    for (Int32 C = 0; C < MAX_PEDS_LOADED; C++)
    {
        if (pMI[C] >= 0)
        {
            if (ms_pedsLoaded[C] >= 0)
            {
                SetModelIsDeletable(ms_pedsLoaded[C]);
                SetModelTxdIsDeletable(ms_pedsLoaded[C]);
                ms_pedsLoaded[C] = -1;
                ms_numPedsLoaded--;
            }
            RequestModel(pMI[C], STRFLAG_FORCE_LOAD);
            ms_pedsLoaded[C] = pMI[C];
            ms_numPedsLoaded++;
        }
        else if (pMI[C] == -2)
        {
            if (ms_pedsLoaded[C] >= 0)
            {
                SetModelIsDeletable(ms_pedsLoaded[C]);
                SetModelTxdIsDeletable(ms_pedsLoaded[C]);
                ms_pedsLoaded[C] = -1;
                ms_numPedsLoaded--;
            }
        }
    }
}

void CStreaming::RemoveDodgyPedsFromRandomSlots()
{
    for (Int32 i = 0; i < MAX_PEDS_LOADED; i++)
    {
        switch (ms_pedsLoaded[i])
        {
        case MODEL_VWFYST1:
        case MODEL_VBFYST2:
        case MODEL_VHFYST3:
        case MODEL_SBFYSTR:
        case MODEL_SWFYSTR:
            SetModelIsDeletable(ms_pedsLoaded[i]);
            SetModelTxdIsDeletable(ms_pedsLoaded[i]);
            ms_pedsLoaded[i] = -1;
            ms_numPedsLoaded--;
            break;
        }
    }
}

bool CStreaming::CarIsCandateForRemoval(Int32 MI)
{
    return CModelInfo::GetModelInfo(MI)->GetNumRefs() == 0 &&
           !ms_aInfoForModel[MI].IsFlagSet(STRFLAG_DONTDELETE | STRFLAG_MISSION_REQUIRED) && HasModelLoaded(MI);
}

bool CStreaming::RemoveLoadedVehicle()
{
    for (Int32 C = 0; C < CPopulation::m_InAppropriateLoadedCars.CountMembers(); C++)
    {
        Int32 MI = CPopulation::m_InAppropriateLoadedCars.GetMember(C);
        if (CarIsCandateForRemoval(MI))
        {
            RemoveModel(MI);
            return true;
        }
    }

    Int32 NumBoatsWanted = 0;
    if (m_bBoatsNeeded)
        NumBoatsWanted = 2;

    if (CPopulation::m_LoadedBoats.CountMembers() > NumBoatsWanted)
    {
        for (Int32 C = 0; C < CPopulation::m_LoadedBoats.CountMembers(); C++)
        {
            Int32 MI = CPopulation::m_LoadedBoats.GetMember(C);
            if (CarIsCandateForRemoval(MI))
            {
                RemoveModel(MI);
                return true;
            }
        }
    }

    CLoadedCarGroup Temp = CPopulation::m_AppropriateLoadedCars;
    Temp.SortBasedOnUsage();
    for (Int32 C = 0; C < Temp.CountMembers(); C++)
    {
        Int32 MI = Temp.GetMember(C);
        if (CarIsCandateForRemoval(MI))
        {
            RemoveModel(MI);
            return true;
        }
    }

    return false;
}

// Equivalent: only the padding differs: a 3-byte lea esp, [esp] in the original, which no source gives
// The cracked exe jumps into .HOODLUM at this function's start, so the protection rewrote these bytes
void CStreaming::RemoveCarModel(Int32 modelId)
{
    CPopulation::m_AppropriateLoadedCars.RemoveMember(modelId);
    CPopulation::m_InAppropriateLoadedCars.RemoveMember(modelId);
    CPopulation::m_LoadedBoats.RemoveMember(modelId);
    for (Int32 C = 0; C < NUM_LOADED_GANG_CAR_GROUPS; C++)
        CPopulation::m_LoadedGangCars[C].RemoveMember(modelId);
    ms_vehiclesLoaded.RemoveMember(modelId);
    CPopulation::RemoveSpecificDriverModelsForCar(modelId);
}

int32 CStreaming::GetGta3ImageIndex()
{
    return gGta3ImageIndex;
}

#if defined(PLATFORM_LINUX)
int32 CStreaming::GetModLoaderImageIndex()
{
    return gModLoaderImageIndex;
}
#endif
