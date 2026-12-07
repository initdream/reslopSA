#pragma once
#include <rwcore.h>

bool PipeEnvUseShader(bool fullLight, bool alphaTest);
void PipeEnvSetEnvMap(RwTexture *texture, bool fromTexCoords1, const float *u, const float *v, const float *w,
                      float coefficient, float diffuseWeight, float blend);
