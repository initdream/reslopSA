#pragma once
#include "rpworld.h"

RwBool RpUVAnimPluginAttach(void);
RwBool RpMaterialUVAnimExists(const RpMaterial *material);
void RpMaterialUVAnimAddAnimTime(RpMaterial *material, RwReal time);
void RpMaterialUVAnimApplyUpdate(RpMaterial *material);
