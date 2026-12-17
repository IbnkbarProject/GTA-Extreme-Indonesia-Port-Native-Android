// v1.0.3 (v51): frame-wide grass allocation, distance-LOD falloff, and texture batch grouping
// (src/Game/Pipes/PC_GrassRenderer.cpp, PLATFORM_LINUX).
//
// Why v1.0.3 (v50) still had bald foreground patches on GTA Extreme Indonesia v7.1:
//   1. CPlantMgr::Render() flushed CPPTriPlantBuffer every 32 triangles in linked-list insertion order,
//      so sorting only inside each 32-triangle batch still let an early mid/far batch exhaust grassDraws.
//   2. GTA EI's modded plants.dat raises density to 0.5-1.0/m^2, so 3 big triangles alone asked for 480+ blades
//      and starved every other triangle in view.
//
// Now PC_GrassRenderer collects all visible PPTriPlant triangles for the whole frame (up to kMaxFrameTris),
// computes distance-tapered blade counts capped per triangle and proportionally scaled to the frame budget
// (nearest first so zero visible foreground/midground triangles are dropped to 0), and groups surviving
// triangles by texture pointer so RwIm3D renders all grass in ~4-10 batched GL draw calls instead of hundreds
// of individual RpAtomicRender calls.
//
// Standard C++98 with no game headers, for host unit tests.
#ifndef PORT_GRASS_ORDER_H
#define PORT_GRASS_ORDER_H

namespace port_grass_order {

static const int kMaxBatch = 32;       // PPTRIPLANT_BUFFER_SIZE
static const int kMaxFrameTris = 512;  // frame-wide collection buffer
static const int kBuckets = 3;
static const float kNearMetres = 25.0f, kMidMetres = 50.0f;

/** The bucket of a triangle whose centre is dist metres from the camera. */
inline int BucketOf(float dist)
{
    if (!(dist >= 0.0f))
        return kBuckets - 1;  // NaN: last
    return dist < kNearMetres ? 0 : dist < kMidMetres ? 1 : 2;
}

/** How much of the frame's budget a bucket may have used up when its plant is drawn (legacy per-batch helper). */
inline int BucketCap(int bucket, int budget)
{
    if (budget <= 0)
        return 0;
    switch (bucket) {
    case 0:
        return budget;
    case 1:
        return budget - budget / 4;
    default:
        return budget / 2;
    }
}

/**
 * The batch's visible triangles, nearest bucket first and in their own order inside a bucket.
 */
inline int Order(const float *dist, const bool *visible, int count, int *order, int *buckets)
{
    if (count > kMaxBatch)
        count = kMaxBatch;
    int n = 0;
    for (int b = 0; b < kBuckets; b++) {
        for (int i = 0; i < count; i++) {
            if (!visible[i] || BucketOf(dist[i]) != b)
                continue;
            order[n] = i;
            buckets[n] = b;
            n++;
        }
    }
    return n;
}

/**
 * Smooth distance-LOD density multiplier: full density within 20 m, smoothly tapering to 0.45 at 45 m
 * and 0.20 past 75 m so distant hills stay evenly covered without starving close ground.
 */
inline float DistanceFalloff(float dist)
{
    if (!(dist >= 0.0f))
        return 0.25f;
    if (dist <= 20.0f)
        return 1.0f;
    if (dist <= 45.0f)
        return 1.0f - 0.55f * ((dist - 20.0f) / 25.0f);
    if (dist <= 75.0f)
        return 0.45f - 0.25f * ((dist - 45.0f) / 30.0f);
    return 0.20f;
}

/**
 * Allocates per-triangle grass blade counts across all visible triangles in a frame without starving any
 * visible near/mid triangle. Writes outCounts[0..count-1] and returns total allocated blades (<= budget).
 */
inline int AllocateCounts(const float *dist, const int *rawNumPlants, const bool *visible, int count,
                          float density, int budget, int *outCounts)
{
    if (count > kMaxFrameTris)
        count = kMaxFrameTris;
    for (int i = 0; i < count; i++)
        outCounts[i] = 0;
    if (budget <= 0 || !(density > 0.0f) || count <= 0)
        return 0;

    int perTriCap = budget / 8;
    if (perTriCap < 12)
        perTriCap = 12;

    int want[kMaxFrameTris];
    int totalWant = 0;
    for (int i = 0; i < count; i++) {
        if (!visible[i] || rawNumPlants[i] <= 0) {
            want[i] = 0;
            continue;
        }
        float f = (float)rawNumPlants[i] * density * DistanceFalloff(dist[i]);
        int w = (int)(f + 0.5f);
        if (w < 1)
            w = 1;
        if (w > perTriCap)
            w = perTriCap;
        want[i] = w;
        totalWant += w;
    }

    if (totalWant <= 0)
        return 0;

    if (totalWant <= budget) {
        for (int i = 0; i < count; i++)
            outCounts[i] = want[i];
        return totalWant;
    }

    // Order visible triangles nearest bucket first so tight budgets always cover close ground first
    int order[kMaxFrameTris];
    int nVis = 0;
    for (int b = 0; b < kBuckets; b++) {
        for (int i = 0; i < count; i++) {
            if (want[i] > 0 && BucketOf(dist[i]) == b)
                order[nVis++] = i;
        }
    }

    float scale = (float)budget / (float)totalWant;
    int used = 0;
    for (int k = 0; k < nVis && used < budget; k++) {
        int idx = order[k];
        int c = (int)((float)want[idx] * scale + 0.5f);
        if (c < 1)
            c = 1;
        if (c > want[idx])
            c = want[idx];
        if (used + c > budget)
            c = budget - used;
        outCounts[idx] = c;
        used += c;
    }

    // Distribute any rounding remainder to nearest triangles that are still below their wanted count
    for (int k = 0; k < nVis && used < budget; k++) {
        int idx = order[k];
        if (outCounts[idx] < want[idx]) {
            outCounts[idx]++;
            used++;
        }
    }
    return used;
}

/**
 * Orders indices of triangles with counts[i] > 0 so all entries sharing the same texture pointer are
 * emitted contiguously (minimising RwIm3D texture state switches / GL draw calls). Returns output count.
 */
inline int GroupByTexture(const void *const *texPtrs, const int *counts, int count, int *order)
{
    if (count > kMaxFrameTris)
        count = kMaxFrameTris;
    bool placed[kMaxFrameTris];
    for (int i = 0; i < count; i++)
        placed[i] = false;
    int n = 0;
    for (int i = 0; i < count; i++) {
        if (placed[i] || counts[i] <= 0)
            continue;
        const void *tex = texPtrs[i];
        for (int j = i; j < count; j++) {
            if (!placed[j] && counts[j] > 0 && texPtrs[j] == tex) {
                placed[j] = true;
                order[n++] = j;
            }
        }
    }
    return n;
}

/**
 * A triangle's bounding sphere for the camera's frustum test: its centre given, the radius the farthest corner
 * (plus a plant's height, so a blade standing up at the edge is not culled).
 */
inline float SphereRadius(float cx, float cy, float cz, const float *v1, const float *v2, const float *v3,
                          float plantHeight)
{
    const float *v[3] = {v1, v2, v3};
    float r2 = 0.0f;
    for (int i = 0; i < 3; i++) {
        float dx = v[i][0] - cx, dy = v[i][1] - cy, dz = v[i][2] - cz;
        float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 > r2)
            r2 = d2;
    }
    // the square root by Newton's steps: the header needs no maths library
    float r = r2 > 0.0f ? r2 : 0.0f;
    if (r > 0.0f) {
        float x = r > 1.0f ? r : 1.0f;
        for (int i = 0; i < 24; i++)
            x = 0.5f * (x + r / x);
        r = x;
    }
    return r + plantHeight;
}

} // namespace port_grass_order

#endif
