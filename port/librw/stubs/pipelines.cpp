#include "Pipes/MBR/CustomBuildingPipeline.h"
#include "Pipes/MBR/CustomCarEnvMapPipeline.h"
#include "Renderer/clouds.h"

RxPipeline *CCustomBuildingPipeline::ObjPipeline;
RxPipeline *CCustomCarEnvMapPipeline::ObjPipeline;
float CCustomCarEnvMapPipeline::m_EnvMapLightingMult;

RwBool CCustomBuildingPipeline::CreatePipe() { return true; }
void CCustomBuildingPipeline::DestroyPipe() {}
RpAtomic *CCustomBuildingPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic) { return pAtomic; }

RwBool CCustomCarEnvMapPipeline::CreatePipe() { return true; }
void CCustomCarEnvMapPipeline::DestroyPipe() {}
RpAtomic *CCustomCarEnvMapPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic) { return pAtomic; }
RwBool CCustomCarEnvMapPipeline::RegisterPlugin() { return true; }

void CClouds::RenderHorizon() {}
