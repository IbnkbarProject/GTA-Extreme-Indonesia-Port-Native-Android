// EOL 73 P05: Pure C++98 validation helpers for ped skin & hand-accessory (CHandObject) bone hierarchies.
// Protects against missing hierarchies, negative or out-of-range forearm bone indices, last-bone OOB zero-scaling,
// malformed PUSH/POP flags, missing materials/atomics, and full-body rigs placed in hand accessory slots.
#pragma once

#include <stddef.h>

namespace gtaind_rig
{

enum
{
    kMaxSafeNodes = 256
};

static inline bool IsValidHierarchyBasic(bool hasClump, bool hasHierarchy, bool hasNodeInfo, bool hasMatrixArray,
                                         int numNodes)
{
    return hasClump && hasHierarchy && hasNodeInfo && hasMatrixArray && numNodes > 0 && numNodes <= kMaxSafeNodes;
}

static inline bool ValidateForearmBoneIndex(int boneIndex, int numNodes)
{
    return numNodes > 0 && numNodes <= kMaxSafeNodes && boneIndex >= 0 && boneIndex < numNodes;
}

// Preserves v72 FHANDL detection: a real hand rig has <= ~17 finger/wrist bones and lacks head + both thighs.
static inline bool IsFullPedBodyRig(const int *nodeIds, int numNodes, int lThighId, int rThighId, int headId)
{
    if (!nodeIds || numNodes <= 0)
        return false;
    bool hasLThigh = false, hasRThigh = false, hasHead = false;
    const int limit = numNodes > kMaxSafeNodes ? kMaxSafeNodes : numNodes;
    for (int i = 0; i < limit; ++i)
    {
        if (nodeIds[i] == lThighId)
            hasLThigh = true;
        else if (nodeIds[i] == rThighId)
            hasRThigh = true;
        else if (nodeIds[i] == headId)
            hasHead = true;
    }
    return hasLThigh && hasRThigh && hasHead;
}

// Computes the bounded half-open range [outStart, outEnd) of descendant bone indices after boneIndex
// that CHandObject::PreRender should zero-scale. Strictly guarantees 0 <= outStart <= outEnd <= numNodes,
// stopping safely even when boneIndex is the last bone or PUSH/POP flags are malformed.
static inline int ComputeSubtreeZeroRange(const unsigned int *nodeFlags, int numNodes, int boneIndex,
                                          unsigned int pushFlag, unsigned int popFlag, int *outStart, int *outEnd)
{
    if (outStart)
        *outStart = 0;
    if (outEnd)
        *outEnd = 0;
    if (!nodeFlags || !ValidateForearmBoneIndex(boneIndex, numNodes))
        return 0;

    int start = boneIndex + 1;
    if (start >= numNodes)
        return 0;

    int index = start;
    int stackDepth = 0;
    while (index < numNodes && stackDepth >= 0)
    {
        const unsigned int f = nodeFlags[index];
        if (f & pushFlag)
            stackDepth++;
        if (f & popFlag)
            stackDepth--;
        index++;
    }

    if (outStart)
        *outStart = start;
    if (outEnd)
        *outEnd = index;
    return index - start;
}

// Unified gate deciding whether a CHandObject accessory can be safely attached to a ped.
// When false, TaskAnims falls back cleanly to normal body gesture animation without spawning broken meshes.
static inline bool CanAttachHandAccessory(bool ownerHasClump, bool ownerHasValidHierarchy, int ownerNumNodes,
                                          int ownerForearmBoneIndex, bool handModelLoaded, bool handHasAtomic,
                                          bool handHasGeometry, int handNumMaterials, bool handIsFullBody)
{
    if (!ownerHasClump || !ownerHasValidHierarchy)
        return false;
    if (!ValidateForearmBoneIndex(ownerForearmBoneIndex, ownerNumNodes))
        return false;
    if (!handModelLoaded || !handHasAtomic || !handHasGeometry || handNumMaterials <= 0 || handIsFullBody)
        return false;
    return true;
}

}  // namespace gtaind_rig
