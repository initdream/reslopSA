#pragma once
#include "rwlib.h"

#include <rphanim.h>

//struct RpSkin;
typedef rw::Skin RpSkin;

struct RwMatrixWeights
{
	RwReal w0;
	RwReal w1;
	RwReal w2;
	RwReal w3;
};

enum RpSkinType
{
	rpSKINTYPEGENERIC = 1,
	rpSKINTYPEMATFX,
	rpSKINTYPETOON
};

RwBool RpSkinPluginAttach(void);

RpSkin *RpSkinCreate(RwUInt32 numVertices, RwUInt32 numBones, RwMatrixWeights *weights, RwUInt32 *indices,
                     RwMatrix *inverseMatrices);
RpGeometry *RpSkinGeometrySetSkin(RpGeometry *geometry, RpSkin *skin);
RpAtomic *RpSkinAtomicSetType(RpAtomic *atomic, RpSkinType type);

RwUInt32 RpSkinGetNumBones( RpSkin *skin );
const RwMatrixWeights *RpSkinGetVertexBoneWeights( RpSkin *skin );
const RwUInt32 *RpSkinGetVertexBoneIndices( RpSkin *skin );
const RwMatrix *RpSkinGetSkinToBoneMatrices( RpSkin *skin );

RpSkin *RpSkinGeometryGetSkin( RpGeometry *geometry );

RpAtomic *RpSkinAtomicSetHAnimHierarchy( RpAtomic *atomic, RpHAnimHierarchy *hierarchy );
RpHAnimHierarchy *RpSkinAtomicGetHAnimHierarchy( const RpAtomic *atomic );
