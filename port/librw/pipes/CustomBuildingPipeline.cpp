#include "Pipes/MBR/CustomBuildingPipeline.h"
#include "Pipes/MBR/CustomCarEnvMapPipeline.h"
#include "Pipes/MBR/CustomPipelinesCommon.h"
#include "RwStuff/PipelinePlugin.h"
#include "EnvMapShader.h"
#include <rpmatfx.h>

RxPipeline *CCustomBuildingPipeline::ObjPipeline;

CCustomBuildingPipeline::CCustomBuildingPipeline()
{
}

CCustomBuildingPipeline::~CCustomBuildingPipeline()
{
}

RwBool CCustomBuildingPipeline::CreatePipe()
{
    ObjPipeline = CreateCustomObjPipe();
    if (!ObjPipeline)
        return FALSE;

    return TRUE;
}

void CCustomBuildingPipeline::DestroyPipe()
{
    if (ObjPipeline)
    {
        ObjPipeline->destroy();
        ObjPipeline = NULL;
    }
}

RpMaterial *CCustomBuildingPipeline::CustomPipeMaterialSetup(RpMaterial *pMaterial, void *__unused__)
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

RpAtomic *CCustomBuildingPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpGeometryForAllMaterials(pGeometry, CustomPipeMaterialSetup, NULL);
    pAtomic->pipeline = ObjPipeline;
    SetPipelineID(pAtomic, CUSTOM_BUILDING_PIPE_ID);

    return pAtomic;
}

static void BuildingRenderCB(rw::Atomic *atomic, rw::gl3::InstanceDataHeader *header)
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
        CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(m);
        const uint32 matPassMask = CBMATFX_GET_PASS_CFG(m);
        const bool envMap = (matPassMask & CBMATFX_ENVMAP_PASS_BIT) && pData && pData->pEnvTexture;

        rw::gl3::setMaterial(flags, m->color, m->surfaceProps);
        rw::gl3::setTexture(0, m->texture);

        rw::SetRenderState(rw::VERTEXALPHA, inst->vertexAlpha || m->color.alpha != 0xFF);

        bool useEnv = envMap && PipeEnvUseShader((vsBits & rw::gl3::VSLIGHT_MASK) != 0, rw::gl3::getAlphaTest());
        if (useEnv)
        {
            static const float u[4] = {1.0f, 0.0f, 0.0f, 0.0f};
            static const float v[4] = {0.0f, 1.0f, 0.0f, 0.0f};
            static const float w[4] = {0.0f, 0.0f, 0.0f, 1.0f};

            int32 shininess = pData->GetfShininess() * ENVMAP_SHININESS_SCALE;
            if (shininess > 255)
                shininess = 255;

            PipeEnvSetEnvMap(pData->pEnvTexture, false, u, v, w, (RwUInt8)shininess / 255.0f, 0.0f, 0.0f);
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

RxPipeline *CCustomBuildingPipeline::CreateCustomObjPipe()
{
    rw::gl3::ObjPipeline *pipe = rw::gl3::ObjPipeline::create();
    pipe->pluginID = CUSTOM_BUILDING_PIPE_ID;
    pipe->instanceCB = rw::gl3::defaultInstanceCB;
    pipe->uninstanceCB = rw::gl3::defaultUninstanceCB;
    pipe->renderCB = BuildingRenderCB;
    return pipe;
}

static RwTexture *GetFXMatEnvTexture(RpMaterial *pMaterial)
{
    if (!pMaterial)
        return NULL;

    return RpMatFXMaterialGetEnvMapTexture(pMaterial);
}

void CCustomBuildingPipeline::SetFxEnvTexture(RpMaterial *pMaterial, RwTexture *fxTexture)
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

RwTexture *CCustomBuildingPipeline::GetFxEnvTexture(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return NULL;

    return pData->pEnvTexture;
}

void CCustomBuildingPipeline::SetFxEnvScale(RpMaterial *pMaterial, float envScaleX, float envScaleY)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvScaleX(envScaleX);
    pData->SetfEnvScaleY(envScaleY);
}

float CCustomBuildingPipeline::GetFxEnvScaleX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleX();
}

float CCustomBuildingPipeline::GetFxEnvScaleY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleY();
}

void CCustomBuildingPipeline::SetFxEnvTransScl(RpMaterial *pMaterial, float envScaleX, float envScaleY)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvTransSclX(envScaleX);
    pData->SetfEnvTransSclY(envScaleY);
}

float CCustomBuildingPipeline::GetFxEnvTransSclX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclX();
}

float CCustomBuildingPipeline::GetFxEnvTransSclY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclY();
}

void CCustomBuildingPipeline::SetFxEnvShininess(RpMaterial *pMaterial, float envShininess)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (pData)
        pData->SetfShininess(envShininess);
}

float CCustomBuildingPipeline::GetFxEnvShininess(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfShininess();
}
