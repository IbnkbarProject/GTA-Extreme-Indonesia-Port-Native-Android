#include "HandObject.h"
#include <rphanim.h>
#include "../Animation/AnimManagerData.h"
#include "../Animation/RpAnimBlend.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84fb60-84fc00, #383)
#include "../Vehicles/handlingMgr.h"
#if defined(PLATFORM_LINUX)
#include "../../../port/linux/platform/hand_rig_safety.h"
#endif

CHandObject::CHandObject(int32 modelId, CPed *pPed, bool bLeft)
{
#if defined(PLATFORM_LINUX)
    m_pOwner = pPed;
    m_boneIndex = -1;
    m_pTexture = NULL;
    m_firstFrame = true;

    RpClump *pClump = pPed ? (RpClump *)pPed->GetRwObject() : NULL;
    RpHAnimHierarchy *pHierarchy = pClump ? GetAnimHierarchyFromSkinClump(pClump) : NULL;

    if (pPed)
        pPed->UpdateRpHAnim();

    if (pHierarchy && pHierarchy->pNodeInfo && pHierarchy->numNodes > 0)
    {
        int32 idx = bLeft ? RpHAnimIDGetIndex(pHierarchy, BONETAG_L_FOREARM)
                          : RpHAnimIDGetIndex(pHierarchy, BONETAG_R_FOREARM);
        if (gtaind_rig::ValidateForearmBoneIndex((int)idx, (int)pHierarchy->numNodes))
            m_boneIndex = idx;
    }

    SetModelIndex(modelId);

    if (m_pRwObject)
        RpAnimBlendClumpInit((RpClump *)m_pRwObject);

    CBaseModelInfo *pPedInfo = pPed ? CModelInfo::GetModelInfo(pPed->GetModelIndex()) : NULL;
    RwTexDictionary *pTxd = pPedInfo ? CTxdStore::GetTxd(pPedInfo->GetTexDictionary()) : NULL;
    if (pTxd && pPedInfo)
    {
        m_pTexture = RwTexDictionaryFindHashNamedTexture(pTxd, pPedInfo->GetHashKey());
        if (m_pTexture == NULL)
            m_pTexture = GetFirstTexture(pTxd);
    }

    if (m_pRwObject && m_pTexture)
    {
        RpAtomic *pAtomic = GetFirstAtomic((RpClump *)m_pRwObject);
        RpGeometry *pGeometry = pAtomic ? RpAtomicGetGeometry(pAtomic) : NULL;
        if (pGeometry && RpGeometryGetNumMaterials(pGeometry) > 0)
        {
            RpMaterial *pMaterial = RpGeometryGetMaterial(pGeometry, 0);
            if (pMaterial)
                RpMaterialSetTexture(pMaterial, m_pTexture);
        }
    }

    SetStatus(STATUS_SIMPLE);
    SetUsesCollision(false);
    m_nFlags.bStreamingDontDelete = true;
    m_nFlags.bLightObject = true;
    ObjectCreatedBy = GAME_OBJECT;
    SetIsStatic(false);

    if (CBaseModelInfo *pHandInfo = CModelInfo::GetModelInfo(modelId))
        pHandInfo->SetAlpha(255);
#else
    RpClump *pClump = (RpClump *)pPed->GetRwObject();

    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump(pClump);

    m_pOwner = pPed;
    pPed->UpdateRpHAnim();

    // two calls, which cl merges after the push: Android's ternary argument is a branchless sbb here
    if (bLeft)
        m_boneIndex = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_FOREARM);
    else
        m_boneIndex = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_FOREARM);

    SetModelIndex(modelId);

    RpAnimBlendClumpInit((RpClump *)m_pRwObject);

    // PC takes the ped's texture by its model's hash, where Android reads it by name
    RwTexDictionary *pTxd = CTxdStore::GetTxd(CModelInfo::GetModelInfo(pPed->GetModelIndex())->GetTexDictionary());
    m_pTexture =
        RwTexDictionaryFindHashNamedTexture(pTxd, CModelInfo::GetModelInfo(pPed->GetModelIndex())->GetHashKey());
    if (m_pTexture == NULL)
        m_pTexture = GetFirstTexture(pTxd);

    SetStatus(STATUS_SIMPLE);
    SetUsesCollision(false);
    m_nFlags.bStreamingDontDelete = true;
    m_nFlags.bLightObject = true;
    ObjectCreatedBy = GAME_OBJECT;
    SetIsStatic(false);

    CModelInfo::GetModelInfo(modelId)->SetAlpha(255);

    m_firstFrame = true;
#endif
}

void CHandObject::ProcessControl()
{
#if defined(PLATFORM_LINUX)
    if (!m_pOwner || !m_pOwner->GetRwObject())
        return;
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pOwner->GetRwObject());
    RwMatrix *pMatrices = pHierarchy ? RpHAnimHierarchyGetMatrixArray(pHierarchy) : NULL;
    if (!gtaind_rig::IsValidHierarchyBasic(true, pHierarchy != NULL, pHierarchy && pHierarchy->pNodeInfo != NULL,
                                           pMatrices != NULL, pHierarchy ? (int)pHierarchy->numNodes : 0) ||
        !gtaind_rig::ValidateForearmBoneIndex((int)m_boneIndex, (int)pHierarchy->numNodes))
        return;

    RwMatrix *pMatrix = &pMatrices[m_boneIndex];
    GetMatrix() = pMatrix;

    SetIsInSafePosition(true);
    RemoveAndAdd();
#else
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pOwner->GetRwObject());

    RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[m_boneIndex];
    // Android's `GetMatrix() = CMatrix(pMatrix, false);` as an implicit conversion (matrix.h's default argument): cl
    // pushes its temporary with `lea`, as the original does, where `CMatrix(...)` passes the constructor's eax.
    // GetMatrix() as libGTASA inlines it here (fm5)
    GetMatrix() = pMatrix;

    SetIsInSafePosition(true);
    RemoveAndAdd();
#endif
}

void CHandObject::PreRender()
{
#if defined(PLATFORM_LINUX)
    if (!m_pOwner || !m_pOwner->GetRwObject() || !m_pRwObject)
        return;
    RpClump *pClump = (RpClump *)m_pOwner->GetRwObject();
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump(pClump);
    RwMatrix *pMatrices = pHierarchy ? RpHAnimHierarchyGetMatrixArray(pHierarchy) : NULL;
    if (!gtaind_rig::IsValidHierarchyBasic(pClump != NULL, pHierarchy != NULL,
                                           pHierarchy && pHierarchy->pNodeInfo != NULL, pMatrices != NULL,
                                           pHierarchy ? (int)pHierarchy->numNodes : 0) ||
        !gtaind_rig::ValidateForearmBoneIndex((int)m_boneIndex, (int)pHierarchy->numNodes))
        return;

    m_pOwner->UpdateRpHAnim();
    m_pOwner->m_nFlags.bDontUpdateHierarchy = true;

    RwMatrix *pMatrix = &pMatrices[m_boneIndex];
    GetMatrix() = pMatrix;

    if (m_firstFrame)
    {
        m_firstFrame = false;
    }
    else
    {
        unsigned int flagsBuf[gtaind_rig::kMaxSafeNodes];
        const int numNodes = (int)pHierarchy->numNodes;
        for (int i = 0; i < numNodes; ++i)
            flagsBuf[i] = (unsigned int)pHierarchy->pNodeInfo[i].flags;

        int startIdx = 0, endIdx = 0;
        gtaind_rig::ComputeSubtreeZeroRange(flagsBuf, numNodes, (int)m_boneIndex,
                                            (unsigned int)rpHANIMPUSHPARENTMATRIX,
                                            (unsigned int)rpHANIMPOPPARENTMATRIX, &startIdx, &endIdx);
        RwV3d zeroScale = {0.0f, 0.0f, 0.0f};
        for (int i = startIdx; i < endIdx; ++i)
        {
            pMatrices[i].at = zeroScale;
            pMatrices[i].up = zeroScale;
            pMatrices[i].right = zeroScale;
        }
    }

    m_lightingFromCollision = m_pOwner->m_lightingFromCollision;

    UpdateRwMatrix();
    UpdateRwFrame();
    UpdateRpHAnim();
#else
    RpClump *pClump = (RpClump *)m_pOwner->GetRwObject();
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump(pClump);

    m_pOwner->UpdateRpHAnim();
    m_pOwner->m_nFlags.bDontUpdateHierarchy = true;

    RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[m_boneIndex];
    // Android's `GetMatrix() = CMatrix(pMatrix, false);` as an implicit conversion (matrix.h's default argument): cl
    // pushes its temporary with `lea`, as the original does, where `CMatrix(...)` passes the constructor's eax.
    // GetMatrix() as libGTASA inlines it here (fm5)
    GetMatrix() = pMatrix;

    // the original steps to the next bone before the test and at the end of the loop, not at its start as in Android's
    int32 index = m_boneIndex + 1;
    pMatrix++;

    if (m_firstFrame)
    {
        m_firstFrame = false;
    }
    else
    {
        int32 stackDepth = 0;
        do
        {
            RwV3d zeroScale = {0.0f, 0.0f, 0.0f};
            pMatrix->at = zeroScale;
            pMatrix->up = zeroScale;
            pMatrix->right = zeroScale;

            if (pHierarchy->pNodeInfo[index].flags & rpHANIMPUSHPARENTMATRIX)
                stackDepth++;
            else if (pHierarchy->pNodeInfo[index].flags & rpHANIMPOPPARENTMATRIX)
                stackDepth--;

            index++;
            pMatrix++;
        } while (stackDepth >= 0);
    }

    m_lightingFromCollision = m_pOwner->m_lightingFromCollision;

    UpdateRwMatrix();
    UpdateRwFrame();
    UpdateRpHAnim();
#endif
}

void CHandObject::Render()
{
#if defined(PLATFORM_LINUX)
    if (!m_pRwObject)
        return;
    RpAtomic *pAtomic = GetFirstAtomic((RpClump *)m_pRwObject);
    RpGeometry *pGeometry = pAtomic ? RpAtomicGetGeometry(pAtomic) : NULL;
    if (!pGeometry || RpGeometryGetNumMaterials(pGeometry) <= 0)
        return;
    RpMaterial *pMaterial = RpGeometryGetMaterial(pGeometry, 0);
    if (!pMaterial)
        return;

    if (m_pTexture && pMaterial->texture != m_pTexture)
        RpMaterialSetTexture(pMaterial, m_pTexture);

    CObject::Render();
#else
    RpAtomic *pAtomic = GetFirstAtomic((RpClump *)m_pRwObject);
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);
    RpMaterial *pMaterial = RpGeometryGetMaterial(pGeometry, 0);

    RpMaterialSetTexture(pMaterial, m_pTexture);

    CObject::Render();
#endif
}
