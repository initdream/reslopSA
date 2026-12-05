#include "Pipes/MBR/CustomBuildingPipeline.h"
#include "Pipes/MBR/CustomBuildingDNPipeline.h"
#include "Pipes/MBR/CustomCarEnvMapPipeline.h"
#include "Renderer/clouds.h"

RxPipeline *CCustomBuildingPipeline::ObjPipeline;
RxPipeline *CCustomBuildingDNPipeline::ObjPipeline;
RxPipeline *CCustomCarEnvMapPipeline::ObjPipeline;
float CCustomBuildingDNPipeline::m_fDNBalanceParam;
uint32 CCustomBuildingDNPipeline::m_AtmDNWorkingIndex;
RwBool CCustomBuildingDNPipeline::m_bCameraChange;
RwBool CCustomBuildingDNPipeline::m_bDeviceSupportsVS11;
int32 CCustomBuildingDNPipeline::ms_extraVertColourPluginOffset;
float CCustomCarEnvMapPipeline::m_EnvMapLightingMult;

RwBool CCustomBuildingPipeline::CreatePipe() { return true; }
void CCustomBuildingPipeline::DestroyPipe() {}
RpAtomic *CCustomBuildingPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic) { return pAtomic; }

RwBool CCustomBuildingDNPipeline::CreatePipe() { return true; }
void CCustomBuildingDNPipeline::DestroyPipe() {}
RpAtomic *CCustomBuildingDNPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic) { return pAtomic; }
RwBool CCustomBuildingDNPipeline::ExtraVertColourPluginAttach() { return true; }
uint8 *CCustomBuildingDNPipeline::GetExtraVertColourPtr(RpGeometry *pGeom) { (void)pGeom; return NULL; }

RwBool CCustomCarEnvMapPipeline::CreatePipe() { return true; }
void CCustomCarEnvMapPipeline::DestroyPipe() {}
RpAtomic *CCustomCarEnvMapPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic) { return pAtomic; }
RwBool CCustomCarEnvMapPipeline::RegisterPlugin() { return true; }

void UpdateDNWorkingIndex(uint32) {}
void nvc(RpAtomic *, RwBool) {}
void nvcClump(RpClump *, RwBool) {}
void CClouds::RenderHorizon() {}
