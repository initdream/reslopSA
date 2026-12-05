#pragma once
#include "rwlib.h"

// Same layout as rw::Quat but with ugly imag,real separation which i don't want in librw
struct RtQuat
{
	rw::V3d imag;
	rw::float32 real;
};

RwBool RtQuatConvertFromMatrix(RtQuat * const qpQuat, const RwMatrix * const mpMatrix);
RtQuat *RtQuatRotate(RtQuat * quat, const RwV3d * axis, RwReal angle, RwOpCombineType combineOp);
const RtQuat *RtQuatQueryRotate(const RtQuat *quat, RwV3d * unitAxis, RwReal * angle);
RwV3d *RtQuatTransformVectors(RwV3d * vectorsOut, const RwV3d * vectorsIn, const RwInt32 numPoints, const RtQuat *quat);

typedef struct RtQuatSlerpCache
{
	RtQuat start;
	RtQuat end;
	RwReal omega;
	RwInt32 reciprocal;
} RtQuatSlerpCache;

void RtQuatInit(RtQuat *quat, RwReal x, RwReal y, RwReal z, RwReal w);
void RtQuatReciprocal(RtQuat *out, const RtQuat *in);
void RtQuatSetupSlerpCache(const RtQuat *from, const RtQuat *to, RtQuatSlerpCache *cache);
void RtQuatSlerp(RtQuat *out, const RtQuat *in1, const RtQuat *in2, RwReal t, const RtQuatSlerpCache *cache);
void RtQuatUnitConvertToMatrix(const RtQuat *quat, RwMatrix *matrix);
void RtQuatConvertToMatrix(const RtQuat * const qpQuat, RwMatrix * const mpMatrix);

#define RtQuatConvertToMatrixMacro(quat, matrix) RtQuatConvertToMatrix(quat, matrix)
