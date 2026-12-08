#include <rwcore.h>
#include <rpworld.h>
#include <rpskin.h>
#include <rphanim.h>
#include <rtquat.h>
#include <rtanim.h>
#include <rpuvanim.h>
#include <rtdict.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace rw;

RwBool RtAnimInitialize(void)
{
	return true;
}

void RtAnimRegisterInterpolationScheme(RtAnimInterpolatorInfo *info)
{
	AnimInterpolatorInfo *copy = rwNewT(AnimInterpolatorInfo, 1, MEMDUR_GLOBAL);
	*copy = *info;
	AnimInterpolatorInfo::registerInterp(copy);
	if (AnimInterpolatorInfo::find(copy->id) == nil) {
		fprintf(stderr, "fakerw: interpolator scheme 0x%x was not registered\n", copy->id);
		abort();
	}
}

RtAnimAnimation *RtAnimAnimationCreate(RwInt32 typeID, RwInt32 numFrames, RwInt32 flags, RwReal duration)
{
	AnimInterpolatorInfo *info = AnimInterpolatorInfo::find(typeID);
	if (info == nil) {
		fprintf(stderr, "fakerw: no interpolator scheme 0x%x\n", typeID);
		return nil;
	}
	int32 capacity = numFrames > 0 ? numFrames : 1024;
	int32 size = sizeof(Animation) + capacity * info->animKeyFrameSize + info->customDataSize;
	Animation *animation = (Animation *)rwMalloc(size, MEMDUR_EVENT | ID_ANIMANIMATION);
	if (animation == nil)
		return nil;
	animation->interpInfo = info;
	animation->numFrames = numFrames;
	animation->flags = flags;
	animation->duration = duration;
	animation->keyframes = (uint8 *)animation + sizeof(Animation);
	animation->customData = (uint8 *)animation->keyframes + capacity * info->animKeyFrameSize;
	memset(animation->keyframes, 0, capacity * info->animKeyFrameSize + info->customDataSize);
	return animation;
}

RwBool RtAnimAnimationDestroy(RtAnimAnimation *animation)
{
	animation->destroy();
	return true;
}

void RtAnimInterpolatorSetCurrentAnim(RtAnimInterpolator *interpolator, RtAnimAnimation *animation)
{
	if (interpolator && animation)
		interpolator->setCurrentAnim(animation);
}

void RtQuatInit(RtQuat *quat, RwReal x, RwReal y, RwReal z, RwReal w)
{
	quat->imag.x = x;
	quat->imag.y = y;
	quat->imag.z = z;
	quat->real = w;
}

static Quat quatReciprocal(const Quat &q)
{
	return scale(conj(q), 1.0f / dot(q, q));
}

void RtQuatReciprocal(RtQuat *out, const RtQuat *in)
{
	*(Quat *)out = quatReciprocal(*(const Quat *)in);
}

void RtQuatSetupSlerpCache(const RtQuat *from, const RtQuat *to, RtQuatSlerpCache *cache)
{
	cache->start = *from;
	cache->end = *to;
	cache->reciprocal = 1;
}

void RtQuatSlerp(RtQuat *out, const RtQuat *in1, const RtQuat *in2, RwReal t, const RtQuatSlerpCache *cache)
{
	(void)cache;
	*(Quat *)out = slerp(*(const Quat *)in1, *(const Quat *)in2, t);
}

void RtQuatUnitConvertToMatrix(const RtQuat *quat, RwMatrix *matrix)
{
	matrix->rotate(*(const Quat *)quat, COMBINEREPLACE);
}

static RwInt32 SkinFindMaxWeights(const RwMatrixWeights *weights, RwUInt32 numVertices)
{
	RwInt32 maxWeights = 1;
	for (RwUInt32 i = 0; i < numVertices; i++) {
		for (RwInt32 j = maxWeights; j < 4; j++) {
			if (((const RwUInt32 *)&weights[i])[j] == 0)
				break;
			maxWeights++;
			if (maxWeights == 4)
				return maxWeights;
		}
	}
	return maxWeights;
}

static RwInt32 SkinFindNumUsedBones(const RwUInt32 *indices, const RwMatrixWeights *weights, RwUInt32 numVertices,
                             RwInt32 maxWeights, RwUInt8 *usedBones)
{
	RwInt32 numUsedBones = 0;
	for (RwUInt32 i = 0; i < numVertices; i++) {
		for (RwInt32 j = 0; j < maxWeights; j++) {
			if (((const RwUInt32 *)&weights[i])[j] == 0)
				continue;
			RwUInt32 index = (indices[i] >> (j * 8)) & 0xFF;
			RwBool found = FALSE;
			for (RwInt32 k = 0; k < numUsedBones; k++) {
				if (usedBones[k] == index) {
					found = TRUE;
					break;
				}
			}
			if (!found)
				usedBones[numUsedBones++] = (RwUInt8)index;
		}
	}
	return numUsedBones;
}

RpSkin *RpSkinCreate(RwUInt32 numVertices, RwUInt32 numBones, RwMatrixWeights *weights, RwUInt32 *indices,
                     RwMatrix *inverseMatrices)
{
	RwInt32 numWeights = 1;
	RwUInt8 usedBones[256];
	RwInt32 numUsedBones = 0;

	if (weights)
		numWeights = SkinFindMaxWeights(weights, numVertices);
	if (weights && indices)
		numUsedBones = SkinFindNumUsedBones(indices, weights, numVertices, numWeights, usedBones);

	Skin *skin = (Skin *)rwNew(sizeof(Skin), MEMDUR_EVENT | ID_SKIN);
	memset(skin, 0, sizeof(Skin));
	skin->init(numBones, numUsedBones, numVertices);
	uint32 size = numUsedBones + numBones * 64 + numVertices * (16 + 4) + 0xF;
	memset(skin->data, 0, size);
	skin->numWeights = numWeights;

	if (numUsedBones)
		memcpy(skin->usedBones, usedBones, numUsedBones);
	if (inverseMatrices && numBones)
		memcpy(skin->inverseMatrices, inverseMatrices, numBones * 64);
	if (indices && numVertices)
		memcpy(skin->indices, indices, numVertices * 4);
	if (weights && numVertices)
		memcpy(skin->weights, weights, numVertices * 16);
	if (getenv("RESLOPSA_TRACE_ATOMIC"))
		fprintf(stderr, "fakerw: skin create verts %u bones %u used %d weights %d\n", numVertices, numBones,
		        numUsedBones, numWeights);
	return skin;
}

RpGeometry *RpSkinGeometrySetSkin(RpGeometry *geometry, RpSkin *skin)
{
	Skin::set(geometry, skin);
	return geometry;
}

RpAtomic *RpSkinAtomicSetType(RpAtomic *atomic, RpSkinType type)
{
	Skin::setPipeline(atomic, type);
	return atomic;
}

RpHAnimHierarchy *RpHAnimHierarchyCreateFromHierarchy(const RpHAnimHierarchy *hierarchy, RpHAnimHierarchyFlag flags,
                                                      RwInt32 maxKeyFrameSize)
{
	int32 numNodes = hierarchy->numNodes;
	int32 *nodeFlags = rwNewT(int32, numNodes, MEMDUR_EVENT);
	int32 *nodeIDs = rwNewT(int32, numNodes, MEMDUR_EVENT);
	for (int32 i = 0; i < numNodes; i++)
	{
		nodeFlags[i] = hierarchy->nodeInfo[i].flags;
		nodeIDs[i] = hierarchy->nodeInfo[i].nodeID;
	}
	HAnimHierarchy *created = HAnimHierarchy::create(numNodes, nodeFlags, nodeIDs, flags, maxKeyFrameSize);
	rwFree(nodeFlags);
	rwFree(nodeIDs);
	return created;
}

RwBool RpUVAnimPluginAttach(void)
{
	registerUVAnimPlugin();
	return true;
}

RwBool RpMaterialUVAnimExists(const RpMaterial *material)
{
	(void)material;
	return false;
}

void RpMaterialUVAnimAddAnimTime(RpMaterial *material, RwReal time)
{
	(void)material;
	(void)time;
}

void RpMaterialUVAnimApplyUpdate(RpMaterial *material)
{
	(void)material;
}

void RpHAnimKeyFrameBlend(void *out, void *in1, void *in2, RwReal alpha)
{
	HAnimKeyFrame *o = (HAnimKeyFrame *)out;
	HAnimKeyFrame *a = (HAnimKeyFrame *)in1;
	HAnimKeyFrame *b = (HAnimKeyFrame *)in2;
	o->q = slerp(a->q, b->q, alpha);
	o->t = lerp(a->t, b->t, alpha);
}

void RpHAnimKeyFrameAdd(void *out, void *in1, void *in2)
{
	HAnimKeyFrame *o = (HAnimKeyFrame *)out;
	HAnimKeyFrame *a = (HAnimKeyFrame *)in1;
	HAnimKeyFrame *b = (HAnimKeyFrame *)in2;
	o->q = mult(a->q, b->q);
	o->t = add(a->t, b->t);
}

void RpHAnimKeyFrameMulRecip(void *out, void *in)
{
	HAnimKeyFrame *o = (HAnimKeyFrame *)out;
	HAnimKeyFrame *a = (HAnimKeyFrame *)in;
	o->q = mult(o->q, quatReciprocal(a->q));
	o->t = sub(o->t, a->t);
}

RwStream *RpHAnimKeyFrameStreamRead(RwStream *stream, void *frame)
{
	HAnimKeyFrame *f = (HAnimKeyFrame *)frame;
	Stream *s = (Stream *)stream;
	f->time = s->readF32();
	s->read32(&f->q, sizeof(Quat));
	s->read32(&f->t, sizeof(V3d));
	return stream;
}

RwStream *RpHAnimKeyFrameStreamWrite(void *frame, RwStream *stream)
{
	HAnimKeyFrame *f = (HAnimKeyFrame *)frame;
	Stream *s = (Stream *)stream;
	s->writeF32(f->time);
	s->write32(&f->q, sizeof(Quat));
	s->write32(&f->t, sizeof(V3d));
	return stream;
}

RwInt32 RpHAnimKeyFrameStreamGetSize(void *frame)
{
	(void)frame;
	return sizeof(float32) + sizeof(Quat) + sizeof(V3d);
}

RtDictSchema _rpUVAnimDictSchema;

RtDict *RtDictSchemaStreamReadDict(RtDictSchema *schema, RwStream *stream)
{
	(void)schema;
	return UVAnimDictionary::streamRead((Stream *)stream);
}

void RtDictSchemaSetCurrentDict(RtDictSchema *schema, RtDict *dict)
{
	schema->currentDict = dict;
	currentUVAnimDictionary = dict;
}

RtDict *RtDictDestroy(RtDict *dict)
{
	if (dict)
		dict->destroy();
	return nil;
}

RwBool RtQuatConvertFromMatrix(RtQuat *const qpQuat, const RwMatrix *const mpMatrix)
{
	Matrix m = *mpMatrix;
	float32 trace = m.right.x + m.up.y + m.at.z;
	Quat q;
	if (trace > 0.0f) {
		float32 s = sqrtf(trace + 1.0f) * 2.0f;
		q.w = 0.25f * s;
		q.x = (m.up.z - m.at.y) / s;
		q.y = (m.at.x - m.right.z) / s;
		q.z = (m.right.y - m.up.x) / s;
	} else if (m.right.x > m.up.y && m.right.x > m.at.z) {
		float32 s = sqrtf(1.0f + m.right.x - m.up.y - m.at.z) * 2.0f;
		q.w = (m.up.z - m.at.y) / s;
		q.x = 0.25f * s;
		q.y = (m.up.x + m.right.y) / s;
		q.z = (m.at.x + m.right.z) / s;
	} else if (m.up.y > m.at.z) {
		float32 s = sqrtf(1.0f + m.up.y - m.right.x - m.at.z) * 2.0f;
		q.w = (m.at.x - m.right.z) / s;
		q.x = (m.up.x + m.right.y) / s;
		q.y = 0.25f * s;
		q.z = (m.at.y + m.up.z) / s;
	} else {
		float32 s = sqrtf(1.0f + m.at.z - m.right.x - m.up.y) * 2.0f;
		q.w = (m.right.y - m.up.x) / s;
		q.x = (m.at.x + m.right.z) / s;
		q.y = (m.at.y + m.up.z) / s;
		q.z = 0.25f * s;
	}
	*(Quat *)qpQuat = normalize(q);
	return true;
}

RwV3d *RtQuatTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, const RwInt32 numPoints, const RtQuat *quat)
{
	const Quat q = *(const Quat *)quat;
	for (RwInt32 i = 0; i < numPoints; i++)
		*(V3d *)&vectorsOut[i] = rotate(*(const V3d *)&vectorsIn[i], q);
	return vectorsOut;
}
