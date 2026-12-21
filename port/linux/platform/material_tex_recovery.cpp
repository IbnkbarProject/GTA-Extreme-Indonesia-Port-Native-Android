// Build 70 hotfix: game-side RenderWare / CTxdStore / CStreaming bridge for material_tex_recovery.h.
#include "material_tex_recovery.h"

#include "port_log.h"

#include "ModelInfo/ModelInfo.h"
#include "Renderer/Streaming.h"
#include "RwStuff/TxdStore.h"

#include <rwcore.h>
#include <rpworld.h>
#include <string.h>

// Uses CStreaming::PortTxdSlotValid and CTxdStore directly.

extern bool PortTextureOwner(const char *texture, const char **owner);
extern bool PortTextureIndexReady();

namespace
{
int gResolveCursor=-1;

int GameAutoOwner(const char *name)
{
    const char *owner=NULL;
    if (!PortTextureOwner(name,&owner))
        return PortMaterialRecoveryEngine::kIndexing;
    return owner ? CTxdStore::FindTxdSlot(owner) : -1;
}


enum
{
    kMaxTrackedTxdSlots = TXDSTORE_SIZE,
    kMaxTrackedModels = NUM_MODEL_INFOS
};

static char gTxdNames[kMaxTrackedTxdSlots][24];
static char gModelNames[kMaxTrackedModels][24];
static PortMaterialRecoveryEngine gEngine;

const char *GameGetTxdName(int txdSlot)
{
    if (txdSlot < 0 || txdSlot >= kMaxTrackedTxdSlots)
        return NULL;
    return gTxdNames[txdSlot][0] ? gTxdNames[txdSlot] : NULL;
}

const char *GameGetModelName(int modelId)
{
    if (modelId < 0 || modelId >= kMaxTrackedModels)
        return NULL;
    return gModelNames[modelId][0] ? gModelNames[modelId] : NULL;
}

int GameFindTxdSlot(const char *txdName)
{
    if (!txdName || !txdName[0])
        return -1;
    return (int)CTxdStore::FindTxdSlot(txdName);
}

int GameGetTxdParent(int txdSlot)
{
    if (txdSlot < 0 || txdSlot >= kMaxTrackedTxdSlots || !CStreaming::PortTxdSlotValid(txdSlot))
        return -1;
    return (int)CTxdStore::GetParentTxdSlot(txdSlot);
}

bool GameIsTxdLoaded(int txdSlot)
{
    if (txdSlot < 0 || txdSlot >= kMaxTrackedTxdSlots || !CStreaming::PortTxdSlotValid(txdSlot))
        return false;
    return CTxdStore::GetTxd(txdSlot) != NULL;
}

bool GameHasTxdCdData(int txdSlot)
{
    if (txdSlot < 0 || txdSlot >= kMaxTrackedTxdSlots || !CStreaming::PortTxdSlotValid(txdSlot))
        return false;
    return CStreaming::ms_aInfoForModel[RESOURCE_ID_TXD + txdSlot].GetCdSize() > 0;
}

void GameRequestTxd(int txdSlot)
{
    if (txdSlot < 0 || txdSlot >= kMaxTrackedTxdSlots || !CStreaming::PortTxdSlotValid(txdSlot))
        return;
    const int32 streamIdx = RESOURCE_ID_TXD + txdSlot;
    if (CStreaming::ms_aInfoForModel[streamIdx].GetStatus() == STRINFO_NOTLOADED &&
        CStreaming::ms_aInfoForModel[streamIdx].GetCdSize() > 0)
    {
        CStreaming::RequestModel(streamIdx, 0);
    }
}

void *GameFindTexInTxdNoAddRef(int txdSlot, const char *texName)
{
    if (!texName || !texName[0] || !GameIsTxdLoaded(txdSlot))
        return NULL;
    RwTexDictionary *dict = CTxdStore::GetTxd(txdSlot);
    if (!dict)
        return NULL;
    return (void *)RwTexDictionaryFindNamedTexture(dict, texName);
}

void *GameFindTexInTxdWithAddRef(int txdSlot, const char *texName)
{
    RwTexture *tex = (RwTexture *)GameFindTexInTxdNoAddRef(txdSlot, texName);
    if (!tex || !tex->raster)
        return NULL;
    tex->refCount++;
    return (void *)tex;
}

bool GameAssignMaterialTex(void *materialPtr, void *texturePtr)
{
    if (!materialPtr || !texturePtr)
        return false;
    // RpMaterialSetTexture increments texture->refCount; GameFindTexInTxdWithAddRef already added +1 for immediate
    // stream-return usage, so undo that extra reference once assigned here.
    RpMaterial *mat = (RpMaterial *)materialPtr;
    RwTexture *tex = (RwTexture *)texturePtr;
    // A mod may already have replaced the diffuse map during the scan.
    if (mat->texture)
    {
        RwTextureDestroy(tex);
        return false;
    }
    RpMaterialSetTexture(mat, tex);
    RwTextureDestroy(tex);
    return mat->texture == tex;
}

void GameLogLine(const char *msg)
{
    if (msg && msg[0])
        PortLogf("[material-tex] ", "%s", msg);
}

PortMaterialRecoveryOps GameOps()
{
    PortMaterialRecoveryOps ops;
    ops.getTxdName = GameGetTxdName;
    ops.getModelName = GameGetModelName;
    ops.findTxdSlot = GameFindTxdSlot;
    ops.getTxdParent = GameGetTxdParent;
    ops.isTxdLoaded = GameIsTxdLoaded;
    ops.hasTxdCdData = GameHasTxdCdData;
    ops.requestTxd = GameRequestTxd;
    ops.findTexInTxdWithAddRef = GameFindTexInTxdWithAddRef;
    ops.assignMaterialTex = GameAssignMaterialTex;
    ops.logLine = GameLogLine;
    ops.autoOwner = GameAutoOwner;
    return ops;
}

}  // namespace

extern "C" void PortMaterialTexClearLastMissing(void)
{
    gEngine.ClearLastMissing();
}

extern "C" void PortMaterialTexRecordLastMissing(const char *texName, const char *maskName)
{
    gEngine.RecordLastMissing(texName, maskName);
}

extern "C" void *PortMaterialTexOnMissing(void *materialPtr)
{
    return gEngine.OnMissingMaterial(GameOps(), materialPtr);
}

extern "C" void PortMaterialTexOnMaterialDestroy(void *materialPtr)
{
    gEngine.OnMaterialDestroy(materialPtr);
}

extern "C" void PortMaterialTexBeginModel(int modelId, int txdSlot)
{
    gEngine.BeginModel(modelId, txdSlot);
}

extern "C" void PortMaterialTexEndModel(void)
{
    gEngine.EndModel();
}

extern "C" void PortMaterialTexOnModelRemoved(int modelId)
{
    gEngine.OnModelRemoved(modelId);
}

extern "C" void PortMaterialTexOnTxdRegistered(int txdSlot, const char *txdName)
{
    if (txdSlot < 0 || txdSlot >= kMaxTrackedTxdSlots)
        return;
    PortMaterialTexCopyStr(gTxdNames[txdSlot], sizeof(gTxdNames[txdSlot]), txdName);
}

extern "C" int PortMaterialTexAwaitingTxd(int txdSlot)
{
    return gEngine.AwaitingTxd(txdSlot);
}

extern "C" void PortMaterialTexOnTxdLoaded(int txdSlot)
{
    if (gEngine.ActivePendingCount() == 0)
        return;
    gEngine.OnTxdLoaded(GameOps(), txdSlot);
}

extern "C" void PortMaterialTexOnTxdRemoved(int txdSlot)
{
    (void)txdSlot;
}

extern "C" void PortMaterialTexNoteModelName(int modelId, const char *modelName)
{
    if (modelId < 0 || modelId >= kMaxTrackedModels)
        return;
    PortMaterialTexCopyStr(gModelNames[modelId], sizeof(gModelNames[modelId]), modelName);
}

extern "C" void PortMaterialTexNoteGrassMissing(const char *texName, const char *reason)
{
    gEngine.NoteGrassMissing(GameOps(), texName, reason);
}

extern "C" void PortMaterialTexUpdate(void)
{
    if (PortTextureIndexReady())
        gResolveCursor=0;
    if (gResolveCursor>=0)
        gResolveCursor=gEngine.ResolveIndexed(GameOps(),gResolveCursor);
}

extern "C" void PortMaterialTexReset(void)
{
    gResolveCursor=-1;
    gEngine.Reset();
    memset(gTxdNames, 0, sizeof(gTxdNames));
    memset(gModelNames, 0, sizeof(gModelNames));
}

extern "C" int PortMaterialTexHasAnyMissingNote(void)
{
    return gEngine.UniqueLogCount();
}

bool PortTxdWouldCycle(int32 childSlot, int32 parentSlot)
{
    return PortTxdChainCreatesCycle((int)childSlot, (int)parentSlot, GameGetTxdParent,
                                    PortMaterialRecoveryEngine::kMaxParentChainDepth);
}

void PortApplyVegTxdParentFallbacks(void)
{
    int count = 0;
    const PortVegTxdFallbackRule *rules = PortGetVegPrimaryFallbackRules(&count);
    for (int i = 0; i < count; ++i)
    {
        const int32 child = CTxdStore::FindTxdSlot(rules[i].childTxd);
        const int32 parent = CTxdStore::FindTxdSlot(rules[i].parentTxd);
        if (child < 0 || parent < 0 || child == parent || !CStreaming::PortTxdSlotValid(child) ||
            !CStreaming::PortTxdSlotValid(parent))
            continue;
        if (CTxdStore::GetParentTxdSlot(child) != -1 || CTxdStore::GetTxd(child) != NULL)
            continue;
        if (CStreaming::ms_aInfoForModel[RESOURCE_ID_TXD + child].GetCdSize() == 0 ||
            CStreaming::ms_aInfoForModel[RESOURCE_ID_TXD + parent].GetCdSize() == 0)
        {
            continue;
        }
        if (PortTxdWouldCycle(child, parent))
            continue;
        CTxdStore::SetParentTxdSlot(child, parent);
        PortLogf("[txd] ", "%s: fallback %s for missing materials", rules[i].childTxd, rules[i].parentTxd);
    }
}
