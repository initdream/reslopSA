#include "Pipes/MBR/CustomCarEnvMapPipeline.h"
#include "Renderer/clouds.h"

RxPipeline *CCustomCarEnvMapPipeline::ObjPipeline;

RpAtomic *CCustomCarEnvMapPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic) { return pAtomic; }

void CClouds::RenderHorizon() {}
