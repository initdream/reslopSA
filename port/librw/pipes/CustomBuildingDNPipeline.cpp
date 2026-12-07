#include "Pipes/MBR/CustomBuildingDNPipeline.h"
#include "Pipes/MBR/CustomCarEnvMapPipeline.h"
#include "Pipes/MBR/CustomPipelinesCommon.h"
#include "RwStuff/PipelinePlugin.h"
#include "RwStuff/MemoryMgr.h"
#include "EnvMapShader.h"
#include <rpmatfx.h>
#include <math.h>
#include <string.h>

#define DNGEOMEXTENSION(_geometry) \
    ((CDNGeomExtension *)((uint8 *)(_geometry) + CCustomBuildingDNPipeline::ms_extraVertColourPluginOffset))
#define DNGEOMNIGHTCOLTABLE(_geometry) (DNGEOMEXTENSION(_geometry)->m_pNightColTable)
#define DNGEOMDAYCOLTABLE(_geometry) (DNGEOMEXTENSION(_geometry)->m_pDayColTable)

int32 CCustomBuildingDNPipeline::ms_extraVertColourPluginOffset = -1;
float CCustomBuildingDNPipeline::m_fDNBalanceParam = 1.0f;
RwBool CCustomBuildingDNPipeline::m_bDeviceSupportsVS11;
RxPipeline *CCustomBuildingDNPipeline::ObjPipeline;
uint32 CCustomBuildingDNPipeline::m_AtmDNWorkingIndex;
RwBool CCustomBuildingDNPipeline::m_bCameraChange;

CCustomBuildingDNPipeline::CCustomBuildingDNPipeline()
{
}

CCustomBuildingDNPipeline::~CCustomBuildingDNPipeline()
{
}

void CCustomBuildingDNPipeline::DestroyPipe()
{
    if (ObjPipeline)
    {
        ObjPipeline->destroy();
        ObjPipeline = NULL;
    }
}

RwBool CCustomBuildingDNPipeline::UsesThisPipeline(RpAtomic *pAtomic)
{
    RxPipeline *pPipeline;

    pPipeline = pAtomic->pipeline;
    if (ObjPipeline == pPipeline)
        return TRUE;

    return FALSE;
}

static void DNRenderCB(rw::Atomic *atomic, rw::gl3::InstanceDataHeader *header)
{
    uint32 flags = atomic->geometry->flags;
    rw::gl3::setWorldMatrix(atomic->getFrame()->getLTM());
    int32 vsBits = rw::gl3::lightingCB(atomic);

    rw::gl3::setupVertexInput(header);

    rw::gl3::InstanceData *inst = header->inst;
    int32 n = header->numMeshes;
    while (n--)
    {
        rw::Material *m = inst->material;
        CustomEnvMapPipeMaterialData *pEnvData = ENVMAPPIPEDATAPTR(m);
        const uint32 matPassMask = CBMATFX_GET_PASS_CFG(m);
        const bool envMap = (matPassMask & CBMATFX_ENVMAP_PASS_BIT) && pEnvData && pEnvData->pEnvTexture;

        rw::gl3::setMaterial(flags, m->color, m->surfaceProps);
        rw::gl3::setTexture(0, m->texture);

        rw::SetRenderState(rw::VERTEXALPHA, inst->vertexAlpha || m->color.alpha != 0xFF);

        bool useEnv = envMap && PipeEnvUseShader((vsBits & rw::gl3::VSLIGHT_MASK) != 0, rw::gl3::getAlphaTest());
        if (useEnv)
        {
            static const float u[4] = {1.0f, 0.0f, 0.0f, 0.0f};
            static const float v[4] = {0.0f, 1.0f, 0.0f, 0.0f};
            static const float w[4] = {0.0f, 0.0f, 0.0f, 1.0f};

            PipeEnvSetEnvMap(pEnvData->pEnvTexture, false, u, v, w, 0.0f, 1.0f, 0.0f);
        }
        else if ((vsBits & rw::gl3::VSLIGHT_MASK) == 0)
        {
            if (rw::gl3::getAlphaTest())
                rw::gl3::defaultShader->use();
            else
                rw::gl3::defaultShader_noAT->use();
        }
        else
        {
            if (rw::gl3::getAlphaTest())
                rw::gl3::defaultShader_fullLight->use();
            else
                rw::gl3::defaultShader_fullLight_noAT->use();
        }

        rw::gl3::drawInst(header, inst);
        inst++;
    }
    rw::gl3::teardownVertexInput(header);
}

RxPipeline *CCustomBuildingDNPipeline::CreateCustomObjPipe()
{
    rw::gl3::ObjPipeline *pipe = rw::gl3::ObjPipeline::create();
    pipe->pluginID = CUSTOM_BUILDING_DN_PIPE_ID;
    pipe->instanceCB = rw::gl3::defaultInstanceCB;
    pipe->uninstanceCB = rw::gl3::defaultUninstanceCB;
    pipe->renderCB = DNRenderCB;
    return pipe;
}

void UpdateDNWorkingIndex(uint32 index)
{
    CCustomBuildingDNPipeline::m_bCameraChange = (CCustomBuildingDNPipeline::m_bCameraChange + 1) & 0xF;
    CCustomBuildingDNPipeline::m_AtmDNWorkingIndex = index;
}

void UpdateAtomicPrelitColours(RpAtomic *pAtomic, float fBalance)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    DNGEOMEXTENSION(pGeom)->m_fCurrentDNValue = fBalance;

    RwRGBA *pPrelit = pGeom->preLitLum;
    RwRGBA *pNightTable = DNGEOMEXTENSION(pGeom)->m_pNightColTable;
    RwRGBA *pDayTable = DNGEOMEXTENSION(pGeom)->m_pDayColTable;
    int32 numVertices = pGeom->numVertices;
    RpGeometry *pLocked = RpGeometryLock(pGeom, rpGEOMETRYLOCKPRELIGHT);

    if (fBalance < 0.0f)
        fBalance = 0.0f;
    else if (fBalance > 1.0f)
        fBalance = 1.0f;

    float fInverse = 1.0f - fBalance;

    for (int32 i = 0; i < numVertices; i++)
    {
        pPrelit[i].red = (pDayTable[i].red * fInverse) + (pNightTable[i].red * fBalance);
        pPrelit[i].blue = (pDayTable[i].blue * fInverse) + (pNightTable[i].blue * fBalance);
        pPrelit[i].green = (pDayTable[i].green * fInverse) + (pNightTable[i].green * fBalance);
        pPrelit[i].alpha = (pDayTable[i].alpha * fInverse) + (pNightTable[i].alpha * fBalance);
    }

    RpGeometryUnlock(pLocked);
}

void *CCustomBuildingDNPipeline::pluginExtraVertColourConstructorCB(void *object, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)object;

    if (ms_extraVertColourPluginOffset > 0)
    {
        memset((uint8 *)pGeom + ms_extraVertColourPluginOffset, 0, sizeof(CDNGeomExtension));
    }

    return object;
}

void *CCustomBuildingDNPipeline::pluginExtraVertColourDestructorCB(void *object, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)object;

    RwRGBA *pTable = DNGEOMNIGHTCOLTABLE(pGeom);
    if (pTable)
    {
        CMemoryMgr::Free(pTable);
        DNGEOMNIGHTCOLTABLE(pGeom) = NULL;
    }

    pTable = DNGEOMDAYCOLTABLE(pGeom);
    if (pTable)
    {
        CMemoryMgr::Free(pTable);
        DNGEOMDAYCOLTABLE(pGeom) = NULL;
    }

    return object;
}

RwStream *CCustomBuildingDNPipeline::pluginExtraVertColourStreamWriteCB(RwStream *pStream, RwInt32 len,
                                                                        const void *pData, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)pData;
    uint8 **pInfo = (uint8 **)DNGEOMNIGHTCOLTABLE(pGeom);

    RwStreamWrite(pStream, pInfo, sizeof(uint32));

    if (!*pInfo)
        return pStream;

    RwStreamWrite(pStream, *pInfo, pGeom->numVertices * sizeof(RwRGBA));

    return pStream;
}

RwInt32 CCustomBuildingDNPipeline::pluginExtraVertColourStreamGetSizeCB(const void *pData, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)pData;

    if (pGeom == NULL)
        return 0;

    const uint32 uiSize = sizeof(uint32) + pGeom->numVertices * 2 * sizeof(RwRGBA);
    return uiSize;
}

RwStream *CCustomBuildingDNPipeline::pluginExtraVertColourStreamReadCB(RwStream *pStream, RwInt32 len, void *pData,
                                                                       RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)pData;
    CDNGeomExtension *pGeomExtension = DNGEOMEXTENSION(pGeom);

    uint32 trash;
    RwStreamRead(pStream, &trash, sizeof(uint32));

    if (trash)
    {
        pGeomExtension->m_pNightColTable = (RwRGBA *)CMemoryMgr::Malloc(pGeom->numVertices * sizeof(RwRGBA), 0);
        pGeomExtension->m_pDayColTable = (RwRGBA *)CMemoryMgr::Malloc(pGeom->numVertices * sizeof(RwRGBA), 0);
        pGeomExtension->m_fCurrentDNValue = 1.0f;

        RwStreamRead(pStream, pGeomExtension->m_pNightColTable, pGeom->numVertices * sizeof(RwRGBA));

        const int32 tableSize = pGeom->numVertices;
        RwRGBA *pColourTable = pGeom->preLitLum;

        if (pColourTable)
        {
            RwRGBA *pDayTable = DNGEOMEXTENSION(pGeom)->m_pDayColTable;
            RwRGBA *pNightTable = pColourTable;

            for (int32 i = 0; i < tableSize; i++)
            {
                pDayTable[i].red = pNightTable[i].red;
                pDayTable[i].blue = pNightTable[i].blue;
                pDayTable[i].green = pNightTable[i].green;
                pDayTable[i].alpha = pNightTable[i].alpha;
            }
        }
    }

    return pStream;
}

uint8 *CCustomBuildingDNPipeline::GetExtraVertColourPtr(RpGeometry *pGeom)
{
    return (uint8 *)DNGEOMNIGHTCOLTABLE(pGeom);
}

RwRGBA *GetExtraColorPtr(RpGeometry *pGeom)
{
    return (RwRGBA *)&DNGEOMEXTENSION(pGeom)->m_fCurrentDNValue;
}

static RwTexture *GetFXMatEnvTexture(RpMaterial *pMaterial)
{
    if (!pMaterial)
        return NULL;

    return RpMatFXMaterialGetEnvMapTexture(pMaterial);
}

void CCustomBuildingDNPipeline::SetFxEnvTexture(RpMaterial *pMaterial, RwTexture *fxTexture)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    if (fxTexture)
        pData->pEnvTexture = fxTexture;
    else
        pData->pEnvTexture = GetFXMatEnvTexture(pMaterial);

    RwTexture *pTexture = pData->pEnvTexture;
    if (pTexture)
    {
        RwTextureSetAddressing(pTexture, rwTEXTUREADDRESSWRAP);
        RwTextureSetFilterMode(pTexture, rwFILTERLINEAR);
    }
}

RwTexture *CCustomBuildingDNPipeline::GetFxEnvTexture(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return NULL;

    return pData->pEnvTexture;
}

void CCustomBuildingDNPipeline::SetFxEnvScale(RpMaterial *pMaterial, float envScaleX, float envScaleY)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvScaleX(envScaleX);
    pData->SetfEnvScaleY(envScaleY);
}

float CCustomBuildingDNPipeline::GetFxEnvScaleX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleX();
}

float CCustomBuildingDNPipeline::GetFxEnvScaleY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleY();
}

void CCustomBuildingDNPipeline::SetFxEnvTransScl(RpMaterial *pMaterial, float envTransX, float envTransY)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvTransSclX(envTransX);
    pData->SetfEnvTransSclY(envTransY);
}

float CCustomBuildingDNPipeline::GetFxEnvTransSclX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclX();
}

float CCustomBuildingDNPipeline::GetFxEnvTransSclY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclY();
}

void CCustomBuildingDNPipeline::SetFxEnvShininess(RpMaterial *pMaterial, float envShininess)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (pData)
        pData->SetfShininess(envShininess);
}

float CCustomBuildingDNPipeline::GetFxEnvShininess(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfShininess();
}

RwBool CCustomBuildingDNPipeline::CreatePipe()
{
    ObjPipeline = CreateCustomObjPipe();
    if (!ObjPipeline)
        return FALSE;

    return TRUE;
}

RpMaterial *CCustomBuildingDNPipeline::CustomPipeMaterialSetup(RpMaterial *pMaterial, void *__unused__)
{
    CBMATFX_SET_PASS_CFG(pMaterial, 0);

    const RpMatFXMaterialFlags effects = RpMatFXMaterialGetEffects(pMaterial);
    if (effects == rpMATFXEFFECTENVMAP)
        SetFxEnvTexture(pMaterial, NULL);

    uint32 passMask = 0;

    if (GetFxEnvShininess(pMaterial) != 0.0f && GetFxEnvTexture(pMaterial))
        passMask |= CBMATFX_ENVMAP_PASS_BIT;

    uint32 matPassMask = CBMATFX_GET_PASS_CFG(pMaterial);
    matPassMask &= ~CBMATFX_PASS_BITS;
    matPassMask |= passMask;
    CBMATFX_SET_PASS_CFG(pMaterial, matPassMask);

    return pMaterial;
}

RpAtomic *CCustomBuildingDNPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpGeometryForAllMaterials(pGeometry, CustomPipeMaterialSetup, NULL);
    pAtomic->pipeline = ObjPipeline;
    SetPipelineID(pAtomic, CUSTOM_BUILDING_DN_PIPE_ID);

    return pAtomic;
}

void nvc(RpAtomic *pAtomic, RwBool bForce)
{
    if (pAtomic == NULL || CCustomBuildingDNPipeline::ObjPipeline != pAtomic->pipeline)
        return;

    float fCurrent = DNGEOMEXTENSION(RpAtomicGetGeometry(pAtomic))->m_fCurrentDNValue;
    float fDifference = fabs(fCurrent - CCustomBuildingDNPipeline::m_fDNBalanceParam);

    if (fDifference > 0.01f || bForce)
    {
        if ((((uint32)(uintptr_t)pAtomic / sizeof(RpAtomic)) & 0xF) == CCustomBuildingDNPipeline::m_bCameraChange ||
            CCustomBuildingDNPipeline::m_AtmDNWorkingIndex || bForce || fDifference > 0.3f)
            UpdateAtomicPrelitColours(pAtomic, CCustomBuildingDNPipeline::m_fDNBalanceParam);
    }
}

static RpAtomic *nvcCB(RpAtomic *pAtomic, void *pData)
{
    nvc(pAtomic, *(RwBool *)pData);
    return pAtomic;
}

void nvcClump(RpClump *pClump, RwBool bForce)
{
    RpClumpForAllAtomics(pClump, nvcCB, &bForce);
}

RwBool CCustomBuildingDNPipeline::ExtraVertColourPluginAttach()
{
    ms_extraVertColourPluginOffset = -1;

    ms_extraVertColourPluginOffset =
        RpGeometryRegisterPlugin(sizeof(CDNGeomExtension), rwID_EXTRAVERTCOLOURPLUGIN,
                                 pluginExtraVertColourConstructorCB, pluginExtraVertColourDestructorCB, NULL);
    if (ms_extraVertColourPluginOffset != -1)
    {
        if (RpGeometryRegisterPluginStream(rwID_EXTRAVERTCOLOURPLUGIN, pluginExtraVertColourStreamReadCB,
                                           pluginExtraVertColourStreamWriteCB, pluginExtraVertColourStreamGetSizeCB) < 0)
            ms_extraVertColourPluginOffset = -1;
    }

    return ms_extraVertColourPluginOffset != -1;
}
