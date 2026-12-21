#include "PC_GrassRenderer.h"

#include "../Core/General.h"
#include "../Effects/fx.h"
#include "../Maths/Maths.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (850800-8508a0, #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

// The file's .bss, from c02db8: the plain globals defined last to first, then the header constants, then
// m_vecCameraPos and PPTriPlantBuffer, dynamically initialised, in the order they're met
CVector CGrassRenderer::m_vecCameraPos;
static RwTexture *_pPlantTexture;
float CGrassRenderer::m_closeDist;
float CGrassRenderer::m_windBending;
float CGrassRenderer::m_farDist = GRASS_DEFAULT_FAR_ALPHA_DIST;
// libGTASA's DWARF has it as this file's static (PC_GrassRenderer.cpp:87, no location: mobile never reads it); the
// exe's .data has it right after m_farDist (8d1330) with 0xFFFF, so it's defined here
static uint16 m_currScanCode = 0xFFFF;

static CPPTriPlantBuffer PPTriPlantBuffer;

CGrassRenderer::CGrassRenderer()
{
}

CGrassRenderer::~CGrassRenderer()
{
}

void CGrassRenderer::Shutdown()
{
}

void CGrassRenderer::SetCurrentScanCode(uint16 currScanCode)
{
    m_currScanCode = currScanCode;
}

#if defined(PLATFORM_LINUX)
#include "../../../port/linux/platform/grass_order.h"  // v1.0.3 (v51): frame-wide allocation + RwIm3D batching
#include "../../../port/linux/platform/material_tex_recovery.h"
extern "C" void PortPerfGrassBudget(float *, float *, int *);
void PortFinishGrassFrame();

struct PortFrameTriPlant
{
    PPTriPlant plant;
    RpAtomic **modelsTab;
};

static PortFrameTriPlant gPortFrameTris[port_grass_order::kMaxFrameTris];
static int gPortFrameTriCount = 0;

static const int kPortGrassBatchMaxVerts = 9216;  // 3072 triangles per RwIm3D draw call (~221 KB)
static RwIm3DVertex gPortGrassBatch[kPortGrassBatchMaxVerts];
static int gPortGrassBatchVerts = 0;
static RwTexture *gPortGrassBatchTex = NULL;

static void PortFlushGrassIm3D()
{
    if (gPortGrassBatchVerts <= 0)
        return;
    if (!PortGrassShouldRender(gPortGrassBatchTex != NULL,
                               gPortGrassBatchTex != NULL && RwTextureGetRaster(gPortGrassBatchTex) != NULL))
    {
        PortMaterialTexNoteGrassMissing(gPortGrassBatchTex ? RwTextureGetName(gPortGrassBatchTex) : "-",
                                        "grass_raster_missing");
        gPortGrassBatchVerts = 0;
        gPortGrassBatchTex = NULL;
        return;
    }
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gPortGrassBatchTex));
    if (RwIm3DTransform(gPortGrassBatch, (RwUInt32)gPortGrassBatchVerts, NULL,
                        rwIM3D_VERTEXUV | rwIM3D_VERTEXRGBA))
    {
        RwIm3DRenderPrimitive(rwPRIMTYPETRILIST);
        RwIm3DEnd();
    }
    gPortGrassBatchVerts = 0;
}
#endif
void CGrassRenderer::AddTriPlant(PPTriPlant *pSrcPlant, uint32 ePlantModelSet)
{
#if defined(PLATFORM_LINUX)
    if (gPortFrameTriCount >= port_grass_order::kMaxFrameTris)
        PortFinishGrassFrame();
    RpAtomic **modelsTab = PPTriPlantBuffer.GetPlantModelsTab(ePlantModelSet);
    if (modelsTab)
    {
        gPortFrameTris[gPortFrameTriCount].plant = *pSrcPlant;
        gPortFrameTris[gPortFrameTriCount].modelsTab = modelsTab;
        gPortFrameTriCount++;
    }
#else
    PPTriPlantBuffer.ChangeCurrentPlantModelsSet(ePlantModelSet);

    PPTriPlant *pDstPlant = PPTriPlantBuffer.GetPPTriPlantPtr(1);

    *pDstPlant = *pSrcPlant;

    PPTriPlantBuffer.IncreaseBufferIndex(ePlantModelSet, 1);
#endif
}

void CGrassRenderer::FlushTriPlantBuffer()
{
#if defined(PLATFORM_LINUX)
    // Frame-wide flush runs once in PortFinishGrassFrame() after all 4 plant slots are collected
#else
    PPTriPlantBuffer.Flush();
#endif
}

bool8 CGrassRenderer::SetPlantModelsTab(uint32 index, RpAtomic **plantModels)
{
    return PPTriPlantBuffer.SetPlantModelsTab(index, plantModels);
}

RpAtomic **CGrassRenderer::GetPlantModelsTab(uint32 index)
{
    return PPTriPlantBuffer.GetPlantModelsTab(index);
}

void CGrassRenderer::SetGlobalCameraPos(const CVector &camPos)
{
    m_vecCameraPos = camPos;
}

void CGrassRenderer::SetCloseFarAlphaDist(float closeDist, float farDist)
{
    m_closeDist = closeDist;
    m_farDist = farDist;
}

void CGrassRenderer::SetGlobalWindBending(float bending)
{
    m_windBending = bending;
}

static RpMaterial *setMatColourAndTextureCB(RpMaterial *pMat, void *pData)
{
    RwRGBA *pCol = (RwRGBA *)pData;

    pMat->color = *pCol;

    RwTexture *pOldTexture = pMat->texture;
    if (pOldTexture != _pPlantTexture)
    {
        RpMaterialSetTexture(pMat, _pPlantTexture);
    }

    return pMat;
}

static void SetMaterialColourAndTexture(RpAtomic *pAtomic, RwRGBA color, RwTexture *pTexture)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);

    _pPlantTexture = pTexture;

    RpGeometryForAllMaterials(pGeom, setMatColourAndTextureCB, &color);
}

// Android's body. The alpha is an if/else, as libGTASA's rows have it (the test at 291, the fade at 297; Android stores
// srcAlpha first and then overwrites it, reported as gtasa-android-matching#2423). The history is in the journals,
// 2026-11-07 to 2026-11-18, and the symptoms they cite.
#if defined(PLATFORM_LINUX)
static int grassDraws;
void PortResetGrassCount()
{
    grassDraws = 0;
    gPortFrameTriCount = 0;
    gPortGrassBatchVerts = 0;
    gPortGrassBatchTex = NULL;
}

void PortFinishGrassFrame()
{
    if (gPortFrameTriCount <= 0)
        return;

    const int nTris = gPortFrameTriCount;
    gPortFrameTriCount = 0;

    float distanceScale, density;
    int budget;
    PortPerfGrassBudget(&distanceScale, &density, &budget);
    if (budget <= 0 || !(density > 0.0f))
        return;

    const uint32 savedSeed = CGeneral::GetRandomNumber();
    const CVector forward = TheCamera.m_cameraMatrix.GetForward();
    const CVector camPos = CGrassRenderer::m_vecCameraPos;

    float baseFarDist = (g_fx.GetFxQuality() >= FX_QUALITY_HIGH) ? CGrassRenderer::m_farDist
                                                                 : (CGrassRenderer::m_farDist * 0.5f);
    const float farDist = baseFarDist * distanceScale;
    const float farFadeLimit = farDist + GRASS_FAR_FADE_DIST;
    const float nearFadeLimit = CGrassRenderer::m_closeDist - 2.0f;
    const float windBending = CGrassRenderer::m_windBending;

    static float triDist[port_grass_order::kMaxFrameTris];
    static int triRawPlants[port_grass_order::kMaxFrameTris];
    static bool triVisible[port_grass_order::kMaxFrameTris];
    static int triCounts[port_grass_order::kMaxFrameTris];
    static const void *triTexPtrs[port_grass_order::kMaxFrameTris];
    static int triOrder[port_grass_order::kMaxFrameTris];

    for (int i = 0; i < nTris; i++)
    {
        const PPTriPlant &tri = gPortFrameTris[i].plant;
        const float d = (tri.center - camPos).Magnitude();
        triDist[i] = d;
        triRawPlants[i] = (int)tri.num_plants;
        triTexPtrs[i] = (const void *)tri.texture_ptr;

        if (d > farFadeLimit)
        {
            triVisible[i] = false;
            continue;
        }
        if (DotProduct(tri.V1 - camPos, forward) < 0.0f &&
            DotProduct(tri.V2 - camPos, forward) < 0.0f &&
            DotProduct(tri.V3 - camPos, forward) < 0.0f)
        {
            triVisible[i] = false;
            continue;
        }
        const float radius = port_grass_order::SphereRadius(tri.center.x, tri.center.y, tri.center.z,
                                                            &tri.V1.x, &tri.V2.x, &tri.V3.x, 2.0f);
        triVisible[i] = TheCamera.IsSphereVisible(tri.center, radius);
    }

    int remaining = budget - grassDraws;
    if (remaining <= 0)
    {
        CGeneral::SetRandomSeed(savedSeed);
        return;
    }

    int allocated = port_grass_order::AllocateCounts(triDist, triRawPlants, triVisible, nTris, density, remaining,
                                                     triCounts);
    if (allocated <= 0)
    {
        CGeneral::SetRandomSeed(savedSeed);
        return;
    }

    int grouped = port_grass_order::GroupByTexture(triTexPtrs, triCounts, nTris, triOrder);
    gPortGrassBatchVerts = 0;
    gPortGrassBatchTex = NULL;

    for (int k = 0; k < grouped; k++)
    {
        const int idx = triOrder[k];
        const int count = triCounts[idx];
        if (count <= 0)
            continue;

        PPTriPlant *pCurrTriPlant = &gPortFrameTris[idx].plant;
        RpAtomic **plantModelsTab = gPortFrameTris[idx].modelsTab;
        if (!plantModelsTab || pCurrTriPlant->model_id >= 4)
            continue;
        RpAtomic *pAtomic = plantModelsTab[pCurrTriPlant->model_id];
        if (!pAtomic)
            continue;

        const CVector *v1 = &pCurrTriPlant->V1;
        const CVector *v2 = &pCurrTriPlant->V2;
        const CVector *v3 = &pCurrTriPlant->V3;
        const float dist = triDist[idx];

        CGeneral::SetRandomSeed(pCurrTriPlant->seed);

        RwRGBA PCcolour;
        const uint8 srcAlpha = pCurrTriPlant->color.alpha;
        if (dist < farDist)
            PCcolour.alpha = srcAlpha;
        else
        {
            int32 alpha = CMaths::Floor((farFadeLimit - dist) / GRASS_FAR_FADE_DIST * srcAlpha);
            alpha = CMaths::Min(alpha, 255.0f);
            alpha = CMaths::Max(alpha, 0.0f);
            PCcolour.alpha = (uint8)alpha;
        }
        if (PCcolour.alpha == 0)
            continue;
        if (!PortGrassShouldRender(
                pCurrTriPlant->texture_ptr != NULL,
                pCurrTriPlant->texture_ptr != NULL && RwTextureGetRaster(pCurrTriPlant->texture_ptr) != NULL))
        {
            PortMaterialTexNoteGrassMissing(
                pCurrTriPlant->texture_ptr ? RwTextureGetName(pCurrTriPlant->texture_ptr) : "-",
                "grass_triplant_null_raster");
            continue;
        }

        uint16 intensity = pCurrTriPlant->intensity;
        intensity = CMaths::Min(intensity, 255.0f);
        PCcolour.red = (uint8)((pCurrTriPlant->color.red * intensity) >> 8);
        PCcolour.green = (uint8)((pCurrTriPlant->color.green * intensity) >> 8);
        PCcolour.blue = (uint8)((pCurrTriPlant->color.blue * intensity) >> 8);

        RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
        bool canBatch = false;
        const RwV3d *localVerts = NULL;
        const RwTexCoords *localUvs = NULL;
        const RpTriangle *localTris = NULL;
        int numLocalVerts = 0;
        int numLocalTris = 0;
        if (pGeom && pGeom->numTriangles > 0 && pGeom->numTriangles <= 96 && pGeom->numVertices > 0 &&
            pGeom->morphTarget && pGeom->morphTarget->verts && pGeom->texCoords[0] && pGeom->triangles)
        {
            localVerts = pGeom->morphTarget->verts;
            localUvs = pGeom->texCoords[0];
            localTris = pGeom->triangles;
            numLocalVerts = pGeom->numVertices;
            numLocalTris = pGeom->numTriangles;
            canBatch = true;
        }

        if (canBatch)
        {
            if (gPortGrassBatchVerts > 0 && gPortGrassBatchTex != pCurrTriPlant->texture_ptr)
                PortFlushGrassIm3D();
            gPortGrassBatchTex = pCurrTriPlant->texture_ptr;

            const int vertsPerBlade = numLocalTris * 3;
            const float variationXY = pCurrTriPlant->scale_var_xy;
            const float variationZ = pCurrTriPlant->scale_var_z;
            const float variationBend = pCurrTriPlant->wind_bend_var;
            const float baseScaleXY = pCurrTriPlant->scale.x;
            const float baseScaleZ = pCurrTriPlant->scale.y;
            const float baseBend = windBending * pCurrTriPlant->wind_bend_scale;

            for (int32 i = 0; i < count; i++)
            {
                const float s = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                const float t = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                CVector posPlant;
                CGrassRenderer::GenPointInTriangle(&posPlant, v1, v2, v3, s, t);

                const float bladeDist = (posPlant - camPos).Magnitude();
                if (bladeDist < nearFadeLimit)
                {
                    CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    continue;
                }

                const float scaleXY = baseScaleXY + variationXY * CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                const float scaleZ = baseScaleZ + variationZ * CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                const float bending =
                    (1.0f + (variationBend * CGeneral::GetRandomNumberInRange(0.0f, 1.0f))) * baseBend;

                if (gPortGrassBatchVerts + vertsPerBlade > kPortGrassBatchMaxVerts)
                    PortFlushGrassIm3D();

                RwIm3DVertex *dst = &gPortGrassBatch[gPortGrassBatchVerts];
                for (int ti = 0; ti < numLocalTris; ti++)
                {
                    const RpTriangle &tri = localTris[ti];
                    for (int vi = 0; vi < 3; vi++)
                    {
                        const int vIdx = (int)tri.vertIndex[vi];
                        const RwV3d &lv = localVerts[vIdx < numLocalVerts ? vIdx : 0];
                        const RwTexCoords &uv = localUvs[vIdx < numLocalVerts ? vIdx : 0];
                        const float wx = lv.x * scaleXY + lv.z * bending + posPlant.x;
                        const float wy = lv.y * scaleXY + lv.z * bending + posPlant.y;
                        const float wz = lv.z * scaleZ + posPlant.z;
                        RwIm3DVertexSetPos(dst, wx, wy, wz);
                        RwIm3DVertexSetU(dst, uv.u);
                        RwIm3DVertexSetV(dst, uv.v);
                        RwIm3DVertexSetRGBA(dst, PCcolour.red, PCcolour.green, PCcolour.blue, PCcolour.alpha);
                        dst++;
                    }
                }
                gPortGrassBatchVerts += vertsPerBlade;
                grassDraws++;
            }
        }
        else
        {
            PortFlushGrassIm3D();
            RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
            RwMatrix *pRwMatrix = RwFrameGetMatrix(pFrame);
            SetMaterialColourAndTexture(pAtomic, PCcolour, pCurrTriPlant->texture_ptr);
            for (int32 i = 0; i < count; i++)
            {
                const float s = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                const float t = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                CVector posPlant;
                CGrassRenderer::GenPointInTriangle(&posPlant, v1, v2, v3, s, t);

                const float bladeDist = (posPlant - camPos).Magnitude();
                if (bladeDist < nearFadeLimit)
                {
                    CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    continue;
                }

                RwFrameTranslate(pFrame, &posPlant, rwCOMBINEREPLACE);
                const float scaleXY =
                    pCurrTriPlant->scale.x + pCurrTriPlant->scale_var_xy * CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                pRwMatrix->right.x *= scaleXY;
                pRwMatrix->up.y *= scaleXY;
                const float scaleZ =
                    pCurrTriPlant->scale.y + pCurrTriPlant->scale_var_z * CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                pRwMatrix->at.z *= scaleZ;
                const float bending =
                    (1.0f + (pCurrTriPlant->wind_bend_var * CGeneral::GetRandomNumberInRange(0.0f, 1.0f))) *
                    (windBending * pCurrTriPlant->wind_bend_scale);
                pRwMatrix->at.x = bending;
                pRwMatrix->at.y = bending;
                RwMatrixUpdate(pRwMatrix);
                grassDraws++;
                RpAtomicRender(pAtomic);
            }
        }
    }

    PortFlushGrassIm3D();
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    CGeneral::SetRandomSeed(savedSeed);
}
#endif
RwBool CGrassRenderer::DrawTriPlants(PPTriPlant *triPlants, RwInt32 numTriPlants, RpAtomic **plantModelsTab,
                                     RwMatrix *pLTM)
{
    int32 TriIdx;

    // TriIdx is stepped in two places, the far test's arm and the end of the body, not in Android's `for` header:
    // libGTASA has the loop's one step (2cd6b2) on the loop's line at the keyword's column (242:3). In r15c splices of
    // Android's file the header's `TriIdx++` keeps its `++` column and a single step at the end of the body its own
    // line; only two steps, merged into one, take the keyword's column (a step-less `for` gives the same rows). On PC
    // the two steps keep the three induction pointers apart, as the original's; Android's `for` merges them
#if defined(PLATFORM_LINUX)
    float distanceScale, density;
    int budget;
    PortPerfGrassBudget(&distanceScale, &density, &budget);
    const CVector forward = TheCamera.m_cameraMatrix.GetForward();
    // v1.0.3: the batch's triangles the camera's frustum sees (a sphere round each, a plant's height added), nearest
    // bucket first (port_grass_order); each may spend only its bucket's share of the frame's count
    float triDist[port_grass_order::kMaxBatch];
    bool triVisible[port_grass_order::kMaxBatch];
    int triOrder[port_grass_order::kMaxBatch], triBucket[port_grass_order::kMaxBatch];
    const int batch = numTriPlants < port_grass_order::kMaxBatch ? numTriPlants : port_grass_order::kMaxBatch;
    for (int i = 0; i < batch; i++)
    {
        const PPTriPlant &tri = triPlants[i];
        triDist[i] = (tri.center - m_vecCameraPos).Magnitude();
        const float radius = port_grass_order::SphereRadius(tri.center.x, tri.center.y, tri.center.z, &tri.V1.x,
                                                            &tri.V2.x, &tri.V3.x, 2.0f);
        triVisible[i] = TheCamera.IsSphereVisible(tri.center, radius);
    }
    const int ordered = port_grass_order::Order(triDist, triVisible, batch, triOrder, triBucket);
    int orderPos = 0, bucketCap = budget;
#endif
    TriIdx = 0;
    while (TriIdx < numTriPlants)
    {
        PPTriPlant *pCurrTriPlant = &triPlants[TriIdx];
#if defined(PLATFORM_LINUX)
        // v1.0.3: the next one in the order instead (each pass steps TriIdx once, so the loop ends with the order)
        if (orderPos >= ordered)
            break;
        pCurrTriPlant = &triPlants[triOrder[orderPos]];
        bucketCap = port_grass_order::BucketCap(triBucket[orderPos], budget);
        orderPos++;
#endif

        const CVector *v1 = &pCurrTriPlant->V1;
        const CVector *v2 = &pCurrTriPlant->V2;
        const CVector *v3 = &pCurrTriPlant->V3;

#if defined(PLATFORM_LINUX)
        // v1.0.3: the bucket's share; the rest of the order is as far or farther, with a share no bigger
        if (grassDraws >= bucketCap) break;
        // A triangle crosses the camera plane if even one vertex is in front.
        if (DotProduct(*v1 - m_vecCameraPos, forward) < 0 &&
            DotProduct(*v2 - m_vecCameraPos, forward) < 0 &&
            DotProduct(*v3 - m_vecCameraPos, forward) < 0)
        {
            TriIdx++;
            continue;
        }
#endif
        CVector diff = pCurrTriPlant->center - m_vecCameraPos;
        const float dist = diff.Magnitude();

        float farDist = 0.0f;
        if (g_fx.GetFxQuality() >= FX_QUALITY_HIGH)
        {
            farDist = m_farDist;
        }
        else
        {
            farDist = m_farDist * 0.5f;
        }

#if defined(PLATFORM_LINUX)
        farDist *= distanceScale;
#endif
        const float farFadeLimit = farDist + GRASS_FAR_FADE_DIST;

        if (dist > farFadeLimit)
        {
            TriIdx++;
            continue;
        }

        RpAtomic *pAtomic = plantModelsTab[pCurrTriPlant->model_id];

        RwFrame *pFrame = RpAtomicGetFrame(pAtomic);

        RwMatrix *pRwMatrix = RwFrameGetMatrix(pFrame);

        CGeneral::SetRandomSeed(pCurrTriPlant->seed);

        RwRGBA PCcolour;
        const uint8 srcAlpha = pCurrTriPlant->color.alpha;
        if (dist < farDist)
            PCcolour.alpha = srcAlpha;
        else
        {
            int32 alpha = CMaths::Floor((farFadeLimit - dist) / GRASS_FAR_FADE_DIST * srcAlpha);
            alpha = CMaths::Min(alpha, 255.0f);
            alpha = CMaths::Max(alpha, 0.0f);
            PCcolour.alpha = alpha;
        }

        const int16 intensityVar = pCurrTriPlant->intensity_var;
        uint16 intensity = pCurrTriPlant->intensity;
        intensity = CMaths::Min(intensity, 255.0f);

        PCcolour.red = (pCurrTriPlant->color.red * intensity) >> 8;
        PCcolour.green = (pCurrTriPlant->color.green * intensity) >> 8;
        PCcolour.blue = (pCurrTriPlant->color.blue * intensity) >> 8;

        SetMaterialColourAndTexture(pAtomic, PCcolour, pCurrTriPlant->texture_ptr);

#if defined(PLATFORM_LINUX)
        const int32 count = (int32)(pCurrTriPlant->num_plants * density + 0.5f);
        for (int32 i = 0; i < count && grassDraws < bucketCap; i++)
#else
        const int32 count = pCurrTriPlant->num_plants;
        for (int32 i = 0; i < count; i++)
#endif
        {
            const float s = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            const float t = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            CVector posPlant;
            GenPointInTriangle(&posPlant, v1, v2, v3, s, t);

            CVector diff = posPlant - m_vecCameraPos;
            const float dist = diff.Magnitude();

            const float nearFadeLimit = m_closeDist - 2.0f;
            if (dist < nearFadeLimit)
            {
                CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                continue;
            }

            RwFrameTranslate(pFrame, &posPlant, rwCOMBINEREPLACE);

            const float variationXY = pCurrTriPlant->scale_var_xy;
            const float scaleXY = pCurrTriPlant->scale.x + variationXY * CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            pRwMatrix->right.x *= scaleXY;
            pRwMatrix->up.y *= scaleXY;

            const float variationZ = pCurrTriPlant->scale_var_z;
            const float scaleZ = pCurrTriPlant->scale.y + variationZ * CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            pRwMatrix->at.z *= scaleZ;

            const float variationBend = pCurrTriPlant->wind_bend_var;
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3136).
            // the bracket round the product makes the left factor the bigger operand, so it's computed
            // first as the original's; with Android's text both are the same size and the hashes put the right first
            const float bending = (1.0f + (variationBend * CGeneral::GetRandomNumberInRange(0.0f, 1.0f))) *
                                  (m_windBending * pCurrTriPlant->wind_bend_scale);
            pRwMatrix->at.x = bending;
            pRwMatrix->at.y = bending;

            RwMatrixUpdate(pRwMatrix);

#if defined(PLATFORM_LINUX)
            grassDraws++;
#endif
            RpAtomicRender(pAtomic);
        }
        TriIdx++;
    }

    return TRUE;
}

CPPTriPlantBuffer::CPPTriPlantBuffer()
{
    m_currentIndex = 0;
    SetPlantModelsSet(PPPLANTBUF_MODEL_SET0);
    for (int32 i = 0; i < 4; i++)
        m_pPlantModelsTab[i] = NULL;
}

CPPTriPlantBuffer::~CPPTriPlantBuffer()
{
}

void CPPTriPlantBuffer::Flush()
{
    if (m_currentIndex > 0)
    {
        RpAtomic **plantModels;

        switch (m_plantModelsSet)
        {
        case PPPLANTBUF_MODEL_SET0:
            plantModels = m_pPlantModelsTab[PPPLANTBUF_MODEL_SET0];
            break;
        case PPPLANTBUF_MODEL_SET1:
            plantModels = m_pPlantModelsTab[PPPLANTBUF_MODEL_SET1];
            break;
        case PPPLANTBUF_MODEL_SET2:
            plantModels = m_pPlantModelsTab[PPPLANTBUF_MODEL_SET2];
            break;
        case PPPLANTBUF_MODEL_SET3:
            plantModels = m_pPlantModelsTab[PPPLANTBUF_MODEL_SET3];
            break;
        default:
            plantModels = NULL;
            break;
        }

        const uint32 nextSeed = CGeneral::GetRandomNumber();

        CGrassRenderer::DrawTriPlants(m_Buffer, m_currentIndex, plantModels, NULL);
        m_currentIndex = 0;

        CGeneral::SetRandomSeed(nextSeed);
    }
}

PPTriPlant *CPPTriPlantBuffer::GetPPTriPlantPtr(int32 amountToAdd)
{
    if (m_currentIndex + amountToAdd > PPTRIPLANT_BUFFER_SIZE)
        Flush();

    return &m_Buffer[m_currentIndex];
}

void CPPTriPlantBuffer::ChangeCurrentPlantModelsSet(int32 newSet)
{
    if (GetPlantModelsSet() != newSet)
    {
        Flush();
        SetPlantModelsSet(newSet);
    }
}

void CPPTriPlantBuffer::IncreaseBufferIndex(int32 pipeMode, int32 amount)
{
    if (GetPlantModelsSet() != pipeMode)
        return;

    m_currentIndex += amount;
    if (m_currentIndex >= PPTRIPLANT_BUFFER_SIZE)
        Flush();
}

bool8 CPPTriPlantBuffer::SetPlantModelsTab(uint32 index, RpAtomic **pPlantModels)
{
    if (index >= NUM_PPPLANTBUF_MODEL_SETS)
        return false;

    m_pPlantModelsTab[index] = pPlantModels;
    return true;
}

RpAtomic **CPPTriPlantBuffer::GetPlantModelsTab(uint32 index)
{
    if (index >= NUM_PPPLANTBUF_MODEL_SETS)
        return NULL;

    RpAtomic **plantModels = m_pPlantModelsTab[index];
    return plantModels;
}
