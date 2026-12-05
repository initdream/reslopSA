#pragma once
#include "rwplcore.h"

typedef rw::AnimInterpolatorInfo RtAnimInterpolatorInfo;
typedef rw::Animation RtAnimAnimation;
typedef rw::AnimInterpolator RtAnimInterpolator;

typedef rw::AnimInterpolatorInfo::ApplyCB RtAnimKeyFrameApplyCallBack;
typedef rw::AnimInterpolatorInfo::BlendCB RtAnimKeyFrameBlendCallBack;
typedef rw::AnimInterpolatorInfo::InterpCB RtAnimKeyFrameInterpolateCallBack;
typedef rw::AnimInterpolatorInfo::AddCB RtAnimKeyFrameAddCallBack;
typedef rw::AnimInterpolatorInfo::MulRecipCB RtAnimKeyFrameMulRecipCallBack;
typedef RwStream *(*RtAnimKeyFrameStreamReadCallBack)(RwStream *stream, void *frame);
typedef RwStream *(*RtAnimKeyFrameStreamWriteCallBack)(void *frame, RwStream *stream);
typedef RwInt32 (*RtAnimKeyFrameStreamGetSizeCallBack)(void *frame);

#define rtANIMGETINTERPFRAME(interpolator, index) ((interpolator)->getInterpFrame(index))

RwBool RtAnimInitialize(void);
void RtAnimRegisterInterpolationScheme(RtAnimInterpolatorInfo *info);
RtAnimAnimation *RtAnimAnimationCreate(RwInt32 typeID, RwInt32 numFrames, RwInt32 flags, RwReal duration);
RwBool RtAnimAnimationDestroy(RtAnimAnimation *animation);
void RtAnimInterpolatorSetCurrentAnim(RtAnimInterpolator *interpolator, RtAnimAnimation *animation);
