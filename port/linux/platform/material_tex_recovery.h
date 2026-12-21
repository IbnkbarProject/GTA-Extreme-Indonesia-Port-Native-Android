// Build 70 hotfix: generic missing-material TXD fallback, delayed material recovery, grass raster safety, and bounded
// [material-tex] diagnostics. Pure C99 hook declarations at top; C++98 host-testable core below.
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

void PortMaterialTexClearLastMissing(void);
void PortMaterialTexRecordLastMissing(const char *texName, const char *maskName);
void *PortMaterialTexOnMissing(void *materialPtr);
void PortMaterialTexOnMaterialDestroy(void *materialPtr);
void PortMaterialTexBeginModel(int modelId, int txdSlot);
void PortMaterialTexEndModel(void);
void PortMaterialTexOnModelRemoved(int modelId);
void PortMaterialTexOnTxdRegistered(int txdSlot, const char *txdName);
int PortMaterialTexAwaitingTxd(int txdSlot);
void PortMaterialTexOnTxdLoaded(int txdSlot);
void PortMaterialTexOnTxdRemoved(int txdSlot);
void PortMaterialTexNoteModelName(int modelId, const char *modelName);
void PortMaterialTexNoteGrassMissing(const char *texName, const char *reason);
void PortMaterialTexReset(void);
void PortMaterialTexUpdate(void);
int PortMaterialTexHasAnyMissingNote(void);

#ifdef __cplusplus
}

#include <stddef.h>
#include <stdio.h>
#include <string.h>

struct PortVegTxdFallbackRule
{
    const char *childTxd;
    const char *parentTxd;
};

static inline char PortTexToUpperAscii(char c)
{
    return (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
}

static inline bool PortMaterialTexEqIgnoreCase(const char *a, const char *b)
{
    if (!a || !b)
        return false;
    while (*a && *b)
    {
        if (PortTexToUpperAscii(*a) != PortTexToUpperAscii(*b))
            return false;
        ++a;
        ++b;
    }
    return *a == *b;
}

static inline bool PortMaterialTexStartsWithIgnoreCase(const char *s, const char *prefix)
{
    if (!s || !prefix)
        return false;
    while (*prefix)
    {
        if (PortTexToUpperAscii(*s) != PortTexToUpperAscii(*prefix))
            return false;
        ++s;
        ++prefix;
    }
    return true;
}

static inline void PortMaterialTexCopyStr(char *dst, size_t dstCap, const char *src)
{
    if (!dst || dstCap == 0)
        return;
    if (!src)
    {
        dst[0] = '\0';
        return;
    }
    size_t i = 0;
    for (; i + 1 < dstCap && src[i] != '\0'; ++i)
        dst[i] = src[i];
    dst[i] = '\0';
}

static inline unsigned int PortMaterialTexHashIgnoreCase(const char *s)
{
    unsigned int h = 2166136261u;
    if (!s)
        return h;
    for (; *s; ++s)
    {
        h ^= (unsigned char)PortTexToUpperAscii(*s);
        h *= 16777619u;
    }
    return h;
}

static inline bool PortIsVegetationTxdName(const char *name)
{
    if (!name || !name[0])
        return false;
    return PortMaterialTexStartsWithIgnoreCase(name, "veg_") ||
           PortMaterialTexStartsWithIgnoreCase(name, "gta_proc") ||
           PortMaterialTexStartsWithIgnoreCase(name, "gta_tree") ||
           PortMaterialTexStartsWithIgnoreCase(name, "tree1prc") ||
           PortMaterialTexStartsWithIgnoreCase(name, "tree2prc") ||
           PortMaterialTexStartsWithIgnoreCase(name, "tree3prc") ||
           PortMaterialTexStartsWithIgnoreCase(name, "dead_tree_") ||
           PortMaterialTexEqIgnoreCase(name, "lawest1");
}

static inline bool PortGrassShouldRender(bool hasTexture, bool hasRaster)
{
    return hasTexture && hasRaster;
}

// Checks whether assigning parentSlot as parent of childSlot creates a cycle (following getParentFn up to maxDepth).
template <typename GetParentFn>
static inline bool PortTxdChainCreatesCycle(int childSlot, int parentSlot, GetParentFn getParentFn, int maxDepth)
{
    if (childSlot < 0 || parentSlot < 0)
        return false;
    if (childSlot == parentSlot)
        return true;
    int cur = parentSlot;
    for (int depth = 0; depth < maxDepth && cur >= 0; ++depth)
    {
        if (cur == childSlot)
            return true;
        int next = getParentFn(cur);
        if (next == cur)
            return true;
        cur = next;
    }
    // If we exhausted maxDepth without hitting -1, treat as cyclic/unsafe
    return cur >= 0;
}

// Primary TXDP parent rules applied during CStreaming::Init2 when the child TXD has no parent yet.
// Ordered leaf -> parent -> root so multi-level chains (e.g. gta_tree_pineprc -> tree2prc -> bsor_tree_prc) stay valid.
static inline const PortVegTxdFallbackRule *PortGetVegPrimaryFallbackRules(int *outCount)
{
    static const PortVegTxdFallbackRule kRules[] = {
        {"gta_potplants", "gta_tree_palm"},
        {"gta_tree_palm", "gta_tree_bevhills"},
        {"veg_fuzzyplant", "gta_procflowers"},
        {"gta_tree_pineprc", "tree2prc"},
        {"tree2prc", "bsor_tree_prc"},
        {"tree1prc", "bsor_tree_prc"},
        {"tree3prc", "bsor_tree_prc"},
        {"gta_proc_bigbush", "gta_proc_bush"},
        {"gta_procdesert", "gta_deserttrees"},
        {"lawest1", "law_beach2"},
        {"dead_tree_9", "gta_brokentrees"},
        {"dead_tree_11", "gta_brokentrees"},
        {"dead_tree_19", "gta_brokentrees"}
    };
    if (outCount)
        *outCount = (int)(sizeof(kRules) / sizeof(kRules[0]));
    return kRules;
}

// Secondary candidate pairs checked in order if a material texture lookup still misses in the current TXD + TXDP chain.
static inline const PortVegTxdFallbackRule *PortGetVegSecondaryFallbackRules(int *outCount)
{
    static const PortVegTxdFallbackRule kSecondary[] = {
        // EI model 748. The three bush/leaf/bark textures also occur in badlands.
        {"gtarock_deserts", "badlands"},
        {"gtarock_deserts", "gta_procdesert"},
        {"veg_fuzzyplant", "gta_procflowers"},
        {"gta_tree_pineprc", "tree2prc"},
        {"gta_tree_pineprc", "bsor_tree_prc"},
        {"tree3prc", "gta_tree_pineprc"},
        {"tree3prc", "tree2prc"},
        {"tree3prc", "bsor_tree_prc"},
        {"tree2prc", "bsor_tree_prc"},
        {"tree2prc", "gta_tree_pineprc"},
        {"tree1prc", "bsor_tree_prc"},
        {"tree1prc", "tree2prc"},
        {"gta_potplants", "gta_tree_palm"},
        {"gta_potplants", "gta_tree_bevhills"},
        {"gta_tree_palm", "gta_tree_bevhills"},
        {"gta_tree_palm", "gta_potplants"},
        {"gta_proc_bigbush", "gta_proc_bush"},
        {"gta_procdesert", "gta_deserttrees"},
        {"lawest1", "law_beach2"},
        {"dead_tree_9", "gta_brokentrees"},
        {"dead_tree_11", "gta_brokentrees"},
        {"dead_tree_19", "gta_brokentrees"}
    };
    if (outCount)
        *outCount = (int)(sizeof(kSecondary) / sizeof(kSecondary[0]));
    return kSecondary;
}

struct PortMaterialRecoveryOps
{
    const char *(*getTxdName)(int txdSlot);
    const char *(*getModelName)(int modelId);
    int (*findTxdSlot)(const char *txdName);
    int (*getTxdParent)(int txdSlot);
    bool (*isTxdLoaded)(int txdSlot);
    bool (*hasTxdCdData)(int txdSlot);
    void (*requestTxd)(int txdSlot);
    void *(*findTexInTxdWithAddRef)(int txdSlot, const char *texName);
    bool (*assignMaterialTex)(void *material, void *texture);
    void (*logLine)(const char *msg);
    // -2 while indexing, -1 for absent/ambiguous. Never returns a texture pointer.
    int (*autoOwner)(const char *texture);
    PortMaterialRecoveryOps() : autoOwner(NULL) {}
};

class PortMaterialRecoveryEngine
{
public:
    enum
    {
        kMaxPending = 512,
        kMaxCandidatesPerSlot = 12,
        kMaxOnceLog = 128,
        kMaxParentChainDepth = 16
    };

    PortMaterialRecoveryEngine()
    {
        Reset();
    }

    void Reset()
    {
        for (int i = 0; i < kMaxPending; ++i)
            m_pending[i].active = false;
        m_activeCount = 0;
        m_onceCount = 0;
        m_suppressedLogs = 0;
        m_currentModelId = -1;
        m_currentTxdSlot = -1;
        m_lastTexName[0] = '\0';
        m_lastMaskName[0] = '\0';
    }

    void ClearLastMissing()
    {
        m_lastTexName[0] = '\0';
        m_lastMaskName[0] = '\0';
    }

    void RecordLastMissing(const char *texName, const char *maskName)
    {
        PortMaterialTexCopyStr(m_lastTexName, sizeof(m_lastTexName), texName);
        PortMaterialTexCopyStr(m_lastMaskName, sizeof(m_lastMaskName), maskName);
    }

    void BeginModel(int modelId, int txdSlot)
    {
        m_currentModelId = modelId;
        m_currentTxdSlot = txdSlot;
        ClearLastMissing();
    }

    void EndModel()
    {
        m_currentModelId = -1;
        m_currentTxdSlot = -1;
        ClearLastMissing();
    }

    enum { kIndexing = -2 };

    int ActivePendingCount() const
    {
        return m_activeCount;
    }

    int UniqueLogCount() const
    {
        return m_onceCount;
    }

    void *OnMissingMaterial(const PortMaterialRecoveryOps &ops, void *materialPtr)
    {
        if (!materialPtr || m_lastTexName[0] == '\0')
        {
            ClearLastMissing();
            return NULL;
        }

        char texName[32];
        char maskName[32];
        PortMaterialTexCopyStr(texName, sizeof(texName), m_lastTexName);
        PortMaterialTexCopyStr(maskName, sizeof(maskName), m_lastMaskName);
        ClearLastMissing();

        const int modelId = m_currentModelId;
        const int primarySlot = m_currentTxdSlot;

        int candidates[kMaxCandidatesPerSlot];
        int candCount = CollectCandidateSlots(ops, primarySlot, candidates, kMaxCandidatesPerSlot);
        // Many IDEs name "generic" even though the DFF has its own matching TXD.
        const char *model = modelId>=0 && ops.getModelName ? ops.getModelName(modelId) : NULL;
        if (model && model[0] && ops.findTxdSlot)
            AddCandidateUnique(candidates,candCount,kMaxCandidatesPerSlot,ops.findTxdSlot(model));

        // 1. Immediate lookup across primary parent chain (in case parent was loaded later than RW link) and
        //    secondary fallback TXDs that are already in memory.
        for (int i = 0; i < candCount; ++i)
        {
            const int cand = candidates[i];
            if (cand >= 0 && ops.isTxdLoaded && ops.isTxdLoaded(cand) && ops.findTexInTxdWithAddRef)
            {
                void *tex = ops.findTexInTxdWithAddRef(cand, texName);
                if (tex != NULL)
                {
                    LogRecoveredOnce(ops, "resolved_fallback", modelId, primarySlot, texName, cand);
                    return tex;
                }
            }
        }

        // 2. Determine whether an unstreamed candidate TXD exists on disk that can be requested now for deferred recovery.
        int awaitSlot = -1;
        bool hasAnyCdCandidate = false;
        for (int i = 0; i < candCount; ++i)
        {
            const int cand = candidates[i];
            if (cand >= 0 && ops.isTxdLoaded && !ops.isTxdLoaded(cand) && ops.hasTxdCdData && ops.hasTxdCdData(cand))
            {
                hasAnyCdCandidate = true;
                if (awaitSlot == -1)
                    awaitSlot = cand;
            }
        }

        // Only query the index after normal lookup has failed. Do not borrow
        // arbitrary eye/skin textures or substitute white as a colour.
        if (!hasAnyCdCandidate && ops.autoOwner && primarySlot>=0 && modelId>=0 && strlen(texName)>=6)
        {
            int owner=ops.autoOwner(texName);
            if (owner==kIndexing)
                awaitSlot=kIndexing;
            else if (owner>=0 && owner!=primarySlot && ops.isTxdLoaded)
            {
                if (ops.isTxdLoaded(owner) && ops.findTexInTxdWithAddRef)
                {
                    void *tex=ops.findTexInTxdWithAddRef(owner,texName);
                    if (tex)
                    {
                        LogRecoveredOnce(ops,"auto_resolved",modelId,primarySlot,texName,owner);
                        return tex;
                    }
                }
                else if (ops.hasTxdCdData && ops.hasTxdCdData(owner))
                {
                    awaitSlot=owner;
                    hasAnyCdCandidate=true;
                }
            }
        }

        const bool primaryLoaded = (primarySlot >= 0 && ops.isTxdLoaded) ? ops.isTxdLoaded(primarySlot) : true;
        const char *reason = awaitSlot==kIndexing ? "auto_index_pending" : !primaryLoaded
                                 ? "txd_not_loaded"
                                 : (hasAnyCdCandidate ? "not_in_txd_or_parent_awaiting_fallback"
                                                      : "not_in_txd_or_fallback");

        LogMissingOnce(ops, modelId, primarySlot, texName, maskName, reason);

        if (hasAnyCdCandidate || !primaryLoaded || awaitSlot==kIndexing)
        {
            const bool alreadyAwaited = (awaitSlot >= 0) && AwaitingTxd(awaitSlot);
            TrackPending(materialPtr, modelId, primarySlot, awaitSlot, texName, maskName);
            if (awaitSlot >= 0 && !alreadyAwaited && ops.requestTxd)
                ops.requestTxd(awaitSlot);
        }

        return NULL;
    }

    // Retry a bounded batch on the game thread. A material destroyed during
    // the background scan has already been removed by OnMaterialDestroy.
    int ResolveIndexed(const PortMaterialRecoveryOps &ops, int cursor)
    {
        if (cursor<0 || !m_activeCount || !ops.autoOwner)
            return -1;
        int budget=4;
        for (;cursor<kMaxPending;++cursor)
        {
            PendingEntry &e=m_pending[cursor];
            if (!e.active || e.awaitedSlot!=kIndexing)
                continue;
            int slot=ops.autoOwner(e.texName);
            if (slot==kIndexing)
                return cursor;
            bool keep=false, resolved=false;
            if (slot>=0 && slot!=e.primaryTxdSlot && ops.isTxdLoaded)
            {
                if (ops.isTxdLoaded(slot))
                {
                    if (ops.assignMaterialTex && ops.findTexInTxdWithAddRef)
                    {
                        void *tex=ops.findTexInTxdWithAddRef(slot,e.texName);
                        if (tex && ops.assignMaterialTex(e.material,tex))
                        {
                            LogRecoveredOnce(ops,"auto_recovered",e.modelId,e.primaryTxdSlot,e.texName,slot);
                            resolved=true;
                        }
                    }
                }
                else if (ops.hasTxdCdData && ops.hasTxdCdData(slot) && ops.requestTxd)
                {
                    const bool alreadyAwaited = AwaitingTxd(slot);
                    e.awaitedSlot=slot;
                    keep=true;
                    if (!alreadyAwaited)
                        ops.requestTxd(slot);
                }
            }
            if (!keep)
            {
                if (!resolved)
                    LogMissingOnce(ops,e.modelId,e.primaryTxdSlot,e.texName,e.maskName,"no_unique_usable_copy");
                e.active=false;
                --m_activeCount;
            }
            if (!--budget)
                return cursor+1;
        }
        return -1;
    }

    bool AwaitingTxd(int slot) const
    {
        if (!m_activeCount || slot < 0)
            return false;
        for (int i = 0; i < kMaxPending; ++i)
            if (m_pending[i].active && m_pending[i].awaitedSlot == slot)
                return true;
        return false;
    }

    void OnTxdLoaded(const PortMaterialRecoveryOps &ops, int loadedSlot)
    {
        if (m_activeCount == 0 || loadedSlot < 0 || !ops.isTxdLoaded || !ops.isTxdLoaded(loadedSlot) ||
            !ops.findTexInTxdWithAddRef || !ops.assignMaterialTex)
        {
            return;
        }

        for (int i = 0; i < kMaxPending; ++i)
        {
            if (!m_pending[i].active)
                continue;
            const bool requested = m_pending[i].awaitedSlot == loadedSlot;
            if (requested)
                m_pending[i].awaitedSlot = -1;
            if (!requested && (m_pending[i].awaitedSlot==kIndexing ||
                               !IsSlotCandidateFor(ops, m_pending[i].primaryTxdSlot, loadedSlot)))
                continue;

            void *tex = ops.findTexInTxdWithAddRef(loadedSlot, m_pending[i].texName);
            // A replacement pack may ship a different badlands. Advance only
            // forward, never ping-pong between two evicted dictionaries.
            if (!tex && requested && ops.requestTxd && ops.hasTxdCdData)
            {
                int slots[kMaxCandidatesPerSlot];
                int count = CollectCandidateSlots(ops, m_pending[i].primaryTxdSlot, slots, kMaxCandidatesPerSlot);
                int j = 0;
                while (j < count && slots[j] != loadedSlot)
                    ++j;
                for (++j; j < count; ++j)
                {
                    if (!ops.isTxdLoaded(slots[j]) && ops.hasTxdCdData(slots[j]))
                    {
                        m_pending[i].awaitedSlot = slots[j];
                        ops.requestTxd(slots[j]);
                        break;
                    }
                }
            }
            if (!tex && requested && m_pending[i].awaitedSlot==-1)
            {
                LogMissingOnce(ops,m_pending[i].modelId,m_pending[i].primaryTxdSlot,m_pending[i].texName,
                               m_pending[i].maskName,"streamed_copy_missing");
                m_pending[i].active=false;
                --m_activeCount;
            }
            if (tex != NULL)
            {
                // assignMaterialTex (RpMaterialSetTexture) calls texture->refCount++, while findTexInTxdWithAddRef
                // was only requested for lookup OR Wait: see note in material_tex_recovery.cpp!
                if (ops.assignMaterialTex(m_pending[i].material, tex))
                {
                    LogRecoveredOnce(ops, "recovered", m_pending[i].modelId, m_pending[i].primaryTxdSlot,
                                     m_pending[i].texName, loadedSlot);
                }
                m_pending[i].active = false;
                if (m_activeCount > 0)
                    --m_activeCount;
            }
        }
    }

    void OnMaterialDestroy(void *materialPtr)
    {
        if (m_activeCount == 0 || !materialPtr)
            return;
        for (int i = 0; i < kMaxPending; ++i)
        {
            if (m_pending[i].active && m_pending[i].material == materialPtr)
            {
                m_pending[i].active = false;
                if (m_activeCount > 0)
                    --m_activeCount;
            }
        }
    }

    void OnModelRemoved(int modelId)
    {
        if (m_activeCount == 0 || modelId < 0)
            return;
        for (int i = 0; i < kMaxPending; ++i)
        {
            if (m_pending[i].active && m_pending[i].modelId == modelId)
            {
                m_pending[i].active = false;
                if (m_activeCount > 0)
                    --m_activeCount;
            }
        }
    }

    void NoteGrassMissing(const PortMaterialRecoveryOps &ops, const char *texName, const char *reason)
    {
        LogMissingOnce(ops, -1, -1, texName ? texName : "-", "-", reason ? reason : "grass_texture_missing");
    }

private:
    struct PendingEntry
    {
        void *material;
        int modelId;
        int primaryTxdSlot;
        int awaitedSlot;
        char texName[32];
        char maskName[32];
        bool active;
    };

    struct OnceKey
    {
        int modelId;
        int txdSlot;
        unsigned int texHash;
        unsigned int tagHash;
    };

    PendingEntry m_pending[kMaxPending];
    int m_activeCount;
    OnceKey m_onceKeys[kMaxOnceLog];
    int m_onceCount;
    int m_suppressedLogs;
    int m_currentModelId;
    int m_currentTxdSlot;
    char m_lastTexName[32];
    char m_lastMaskName[32];

    static void AddCandidateUnique(int *out, int &count, int maxOut, int slot)
    {
        if (slot < 0 || count >= maxOut)
            return;
        for (int i = 0; i < count; ++i)
        {
            if (out[i] == slot)
                return;
        }
        out[count++] = slot;
    }

    int CollectCandidateSlots(const PortMaterialRecoveryOps &ops, int primarySlot, int *out, int maxOut) const
    {
        int count = 0;
        if (primarySlot >= 0)
        {
            // Include primary itself (for delayed/re-stream cases) and its parent chain
            AddCandidateUnique(out, count, maxOut, primarySlot);
            if (ops.getTxdParent)
            {
                int cur = ops.getTxdParent(primarySlot);
                for (int d = 0; d < kMaxParentChainDepth && cur >= 0; ++d)
                {
                    int prevCount = count;
                    AddCandidateUnique(out, count, maxOut, cur);
                    if (count == prevCount)
                        break; // cycle break
                    cur = ops.getTxdParent(cur);
                }
            }
            const char *primaryName = ops.getTxdName ? ops.getTxdName(primarySlot) : NULL;
            if (primaryName && primaryName[0] && ops.findTxdSlot)
            {
                int secCount = 0;
                const PortVegTxdFallbackRule *secRules = PortGetVegSecondaryFallbackRules(&secCount);
                for (int i = 0; i < secCount; ++i)
                {
                    if (PortMaterialTexEqIgnoreCase(primaryName, secRules[i].childTxd))
                    {
                        AddCandidateUnique(out, count, maxOut, ops.findTxdSlot(secRules[i].parentTxd));
                    }
                }
                if (PortIsVegetationTxdName(primaryName))
                {
                    AddCandidateUnique(out, count, maxOut, ops.findTxdSlot("grass_pc"));
                }
            }
        }
        if (ops.findTxdSlot)
        {
            AddCandidateUnique(out, count, maxOut, ops.findTxdSlot("generic"));
        }
        return count;
    }

    bool IsSlotCandidateFor(const PortMaterialRecoveryOps &ops, int primarySlot, int loadedSlot) const
    {
        int cands[kMaxCandidatesPerSlot];
        const int n = CollectCandidateSlots(ops, primarySlot, cands, kMaxCandidatesPerSlot);
        for (int i = 0; i < n; ++i)
        {
            if (cands[i] == loadedSlot)
                return true;
        }
        return false;
    }

    void TrackPending(void *materialPtr, int modelId, int primaryTxdSlot, int awaitedSlot, const char *texName, const char *maskName)
    {
        int freeIdx = -1;
        for (int i = 0; i < kMaxPending; ++i)
        {
            if (m_pending[i].active)
            {
                if (m_pending[i].material == materialPtr)
                {
                    m_pending[i].modelId = modelId;
                    m_pending[i].awaitedSlot = awaitedSlot;
                    m_pending[i].primaryTxdSlot = primaryTxdSlot;
                    PortMaterialTexCopyStr(m_pending[i].texName, sizeof(m_pending[i].texName), texName);
                    PortMaterialTexCopyStr(m_pending[i].maskName, sizeof(m_pending[i].maskName), maskName);
                    return;
                }
            }
            else if (freeIdx == -1)
            {
                freeIdx = i;
            }
        }
        if (freeIdx != -1)
        {
            m_pending[freeIdx].material = materialPtr;
            m_pending[freeIdx].modelId = modelId;
            m_pending[freeIdx].awaitedSlot = awaitedSlot;
            m_pending[freeIdx].primaryTxdSlot = primaryTxdSlot;
            PortMaterialTexCopyStr(m_pending[freeIdx].texName, sizeof(m_pending[freeIdx].texName), texName);
            PortMaterialTexCopyStr(m_pending[freeIdx].maskName, sizeof(m_pending[freeIdx].maskName), maskName);
            m_pending[freeIdx].active = true;
            ++m_activeCount;
        }
    }

    bool MarkOnce(const PortMaterialRecoveryOps &ops, int modelId, int txdSlot, const char *texName, const char *tag)
    {
        const unsigned int th = PortMaterialTexHashIgnoreCase(texName);
        const unsigned int gh = PortMaterialTexHashIgnoreCase(tag);
        for (int i = 0; i < m_onceCount; ++i)
        {
            if (m_onceKeys[i].modelId == modelId && m_onceKeys[i].txdSlot == txdSlot &&
                m_onceKeys[i].texHash == th && m_onceKeys[i].tagHash == gh)
            {
                return false;
            }
        }
        if (m_onceCount >= kMaxOnceLog)
        {
            if (m_suppressedLogs == 0 && ops.logLine)
                ops.logLine("diagnostic budget reached (128 unique events); further notes suppressed");
            ++m_suppressedLogs;
            return false;
        }
        m_onceKeys[m_onceCount].modelId = modelId;
        m_onceKeys[m_onceCount].txdSlot = txdSlot;
        m_onceKeys[m_onceCount].texHash = th;
        m_onceKeys[m_onceCount].tagHash = gh;
        ++m_onceCount;
        return true;
    }

    void LogMissingOnce(const PortMaterialRecoveryOps &ops, int modelId, int txdSlot, const char *texName,
                        const char *maskName, const char *reason)
    {
        if (!ops.logLine || !MarkOnce(ops, modelId, txdSlot, texName, reason))
            return;
        const char *mName = (modelId >= 0 && ops.getModelName) ? ops.getModelName(modelId) : NULL;
        const char *tName = (txdSlot >= 0 && ops.getTxdName) ? ops.getTxdName(txdSlot) : NULL;
        char buf[384];
        snprintf(buf, sizeof(buf), "missing model=%d name=%s txd=%s tex=%s mask=%s reason=%s", modelId,
                 (mName && mName[0]) ? mName : "-", (tName && tName[0]) ? tName : "-",
                 (texName && texName[0]) ? texName : "-", (maskName && maskName[0]) ? maskName : "-",
                 reason ? reason : "unknown");
        ops.logLine(buf);
    }

    void LogRecoveredOnce(const PortMaterialRecoveryOps &ops, const char *tag, int modelId, int txdSlot,
                          const char *texName, int fromSlot)
    {
        if (!ops.logLine || !MarkOnce(ops, modelId, txdSlot, texName, tag))
            return;
        const char *mName = (modelId >= 0 && ops.getModelName) ? ops.getModelName(modelId) : NULL;
        const char *tName = (txdSlot >= 0 && ops.getTxdName) ? ops.getTxdName(txdSlot) : NULL;
        const char *fName = (fromSlot >= 0 && ops.getTxdName) ? ops.getTxdName(fromSlot) : NULL;
        char buf[384];
        snprintf(buf, sizeof(buf), "%s model=%d name=%s txd=%s tex=%s from_txd=%s", tag ? tag : "recovered", modelId,
                 (mName && mName[0]) ? mName : "-", (tName && tName[0]) ? tName : "-",
                 (texName && texName[0]) ? texName : "-", (fName && fName[0]) ? fName : "-");
        ops.logLine(buf);
    }
};

#endif
