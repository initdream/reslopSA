#define _CRT_SECURE_NO_WARNINGS
#include <rwcore.h>
#include <rpworld.h>
#include <rpmatfx.h>
#include <rphanim.h>
#include <rpskin.h>
#include <assert.h>
#include <stdarg.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include <map>
#include <set>
#include <string>

#ifdef PLATFORM_LINUX
#include "platform.h"
std::string ResolvePath(const char *path);
void PortWindowSwap(bool vsync);
#endif

using namespace rw;

static RwGlobals gGlobals;
RwGlobals *RwEngineInstance = &gGlobals;

static std::set<RwStream *> openStreams;
static std::set<RpAtomic *> tracedAtomics;
static RwRaster *checkerRaster;
struct RasterLockState
{
	uint8 *staging;
	int32 level;
	int32 lockMode;
	int32 stride;
	int32 width;
	int32 height;
	int32 bpp;
	int32 format;
};
static std::map<RwRaster *, RasterLockState> rasterLocks;



static void addOpenStream(RwStream *stream) { openStreams.insert(stream); }
static bool removeOpenStream(RwStream *stream) { return openStreams.erase(stream) != 0; }

RwImage *RtBMPImageWrite(RwImage *image, const RwChar *imageName);

static RwRaster *GetCheckerRaster()
{
	if (checkerRaster)
		return checkerRaster;
	RwImage *image = RwImageCreate(64, 64, 32);
	if (!image)
		return nil;
	RwImageAllocatePixels(image);
	for (int y = 0; y < 64; y++) {
		for (int x = 0; x < 64; x++) {
			const bool on = ((x / 8) + (y / 8)) & 1;
			RwUInt8 *p = image->pixels + y * image->stride + x * 4;
			const bool left = x < 32, top = y < 32;
			if (top && left) { p[0] = on ? 255 : 64; p[1] = 32; p[2] = 32; }
			else if (top) { p[0] = 32; p[1] = on ? 255 : 64; p[2] = 32; }
			else if (left) { p[0] = 32; p[1] = 32; p[2] = on ? 255 : 64; }
			else { p[0] = p[1] = p[2] = on ? 255 : 64; }
			p[3] = 255;
		}
	}
	checkerRaster = RwRasterCreate(64, 64, 32, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
	if (checkerRaster)
		RwRasterSetFromImage(checkerRaster, image);
	RwImageDestroy(image);
	return checkerRaster;
}

static RwChar *rwVecSprintf(RwChar *buffer, const RwChar *format, ...) {
	va_list args;
	va_start(args, format);
	vsprintf(buffer, format, args);
	va_end(args);
	return buffer;
}


RwFrame* rwObjectGetParent(const RwObject *obj) { return (RwFrame*)obj->parent; }


void *RwMalloc(size_t size) { return engine->memfuncs.rwmalloc(size, 0); }
void *RwCalloc(size_t numObj, size_t sizeObj) {
	void *mem = RwMalloc(numObj*sizeObj);
	if(mem)
		memset(mem, 0, numObj*sizeObj);
	return mem;
}
void  RwFree(void *mem) { engine->memfuncs.rwfree(mem); }


//RwReal RwV3dNormalize(RwV3d * out, const RwV3d * in);
RwReal RwV3dLength(const RwV3d * in) { return length(*in); }
//RwReal RwV2dLength(const RwV2d * in);
//RwReal RwV2dNormalize(RwV2d * out, const RwV2d * in);
//void RwV2dAssign(RwV2d * out, const RwV2d * ina);
//void RwV2dAdd(RwV2d * out, const RwV2d * ina, const RwV2d * inb);
//void RwV2dLineNormal(RwV2d * out, const RwV2d * ina, const RwV2d * inb);
//void RwV2dSub(RwV2d * out, const RwV2d * ina, const RwV2d * inb);
//void RwV2dPerp(RwV2d * out, const RwV2d * in);
//void RwV2dScale(RwV2d * out, const RwV2d * in, RwReal scalar);
//RwReal RwV2dDotProduct(const RwV2d * ina, const RwV2d * inb);
//void RwV3dAssign(RwV3d * out, const RwV3d * ina);
void RwV3dAdd(RwV3d * out, const RwV3d * ina, const RwV3d * inb) { *out = add(*ina, *inb); }
void RwV3dSub(RwV3d * out, const RwV3d * ina, const RwV3d * inb) { *out = sub(*ina, *inb); }
void RwV3dScale(RwV3d * out, const RwV3d * in, RwReal scalar) { *out = scale(*in, scalar); }
void RwV3dIncrementScaled(RwV3d * out,  const RwV3d * in, RwReal scalar) { *out = add(*out, scale(*in, scalar)); }
void RwV3dNegate(RwV3d * out, const RwV3d * in) { *out = neg(*in); }
RwReal RwV3dDotProduct(const RwV3d * ina, const RwV3d * inb) { return dot(*ina, *inb); }
//void RwV3dCrossProduct(RwV3d * out, const RwV3d * ina, const RwV3d * inb);
RwV3d *RwV3dTransformPoints(RwV3d * pointsOut, const RwV3d * pointsIn, RwInt32 numPoints, const RwMatrix * matrix)
	{ V3d::transformPoints(pointsOut, pointsIn, numPoints, matrix); return pointsOut; }
//RwV3d *RwV3dTransformVectors(RwV3d * vectorsOut, const RwV3d * vectorsIn, RwInt32 numPoints, const RwMatrix * matrix);



RwBool RwMatrixDestroy(RwMatrix *mpMat) { mpMat->destroy(); return true; }
RwMatrix *RwMatrixCreate(void) { return Matrix::create(); }
void RwMatrixCopy(RwMatrix * dstMatrix, const RwMatrix * srcMatrix) { *dstMatrix = *srcMatrix; }
void RwMatrixSetIdentity(RwMatrix * matrix) { matrix->setIdentity(); }
RwMatrix *RwMatrixMultiply(RwMatrix * matrixOut, const RwMatrix * MatrixIn1, const RwMatrix * matrixIn2);
RwMatrix *RwMatrixTransform(RwMatrix * matrix, const RwMatrix * transform, RwOpCombineType combineOp)
	{ matrix->transform(transform, (rw::CombineOp)combineOp); return matrix; }
//RwMatrix *RwMatrixOrthoNormalize(RwMatrix * matrixOut, const RwMatrix * matrixIn);
RwMatrix *RwMatrixInvert(RwMatrix * matrixOut, const RwMatrix * matrixIn) { Matrix::invert(matrixOut, matrixIn); return matrixOut; }
RwMatrix *RwMatrixScale(RwMatrix * matrix, const RwV3d * scale, RwOpCombineType combineOp)
	{ matrix->scale(scale, (rw::CombineOp)combineOp); return matrix; }
RwMatrix *RwMatrixTranslate(RwMatrix * matrix, const RwV3d * translation, RwOpCombineType combineOp)
	{ matrix->translate(translation, (rw::CombineOp)combineOp); return matrix; }
RwMatrix *RwMatrixRotate(RwMatrix * matrix, const RwV3d * axis, RwReal angle, RwOpCombineType combineOp)
	{ matrix->rotate(axis, angle, (rw::CombineOp)combineOp); return matrix; }
//RwMatrix *RwMatrixRotateOneMinusCosineSine(RwMatrix * matrix, const RwV3d * unitAxis, RwReal oneMinusCosine, RwReal sine, RwOpCombineType combineOp);
//const RwMatrix *RwMatrixQueryRotate(const RwMatrix * matrix, RwV3d * unitAxis, RwReal * angle, RwV3d * center);
RwV3d *RwMatrixGetRight(RwMatrix * matrix) { return &matrix->right; }
RwV3d *RwMatrixGetUp(RwMatrix * matrix) { return &matrix->up; }
RwV3d *RwMatrixGetAt(RwMatrix * matrix) { return &matrix->at; }
RwV3d *RwMatrixGetPos(RwMatrix * matrix) { return &matrix->pos; }
RwMatrix *RwMatrixUpdate(RwMatrix * matrix) { matrix->update(); return matrix; }
//RwMatrix *RwMatrixOptimize(RwMatrix * matrix, const RwMatrixTolerance *tolerance);




RwFrame *RwFrameForAllObjects(RwFrame * frame, RwObjectCallBack callBack, void *data) {
	FORLIST(lnk, frame->objectList)
		if(callBack(&ObjectWithFrame::fromFrame(lnk)->object, data) == nil)
			break;
	return frame;
}
RwFrame *RwFrameTranslate(RwFrame * frame, const RwV3d * v, RwOpCombineType combine) { frame->translate(v, (CombineOp)combine); return frame; }
RwFrame *RwFrameRotate(RwFrame * frame, const RwV3d * axis, RwReal angle, RwOpCombineType combine) { frame->rotate(axis, angle, (CombineOp)combine); return frame; }
RwFrame *RwFrameScale(RwFrame * frame, const RwV3d * v, RwOpCombineType combine) { frame->scale(v, (CombineOp)combine); return frame; }
RwFrame *RwFrameTransform(RwFrame * frame, const RwMatrix * m, RwOpCombineType combine) { frame->transform(m, (CombineOp)combine); return frame; }
//TODO: actually implement this!
RwFrame *RwFrameOrthoNormalize(RwFrame * frame) { return frame; }
RwFrame *RwFrameSetIdentity(RwFrame * frame) { frame->matrix.setIdentity(); frame->updateObjects(); return frame; }
//RwFrame *RwFrameCloneHierarchy(RwFrame * root);
//RwBool RwFrameDestroyHierarchy(RwFrame * frame);
RwFrame *RwFrameForAllChildren(RwFrame * frame, RwFrameCallBack callBack, void *data)
	{ return frame->forAllChildren(callBack, data); }
RwFrame *RwFrameRemoveChild(RwFrame * child) { child->removeChild(); return child; }
RwFrame *RwFrameAddChild(RwFrame * parent, RwFrame * child) { parent->addChild(child); return parent; }
//RwFrame *RwFrameGetRoot(const RwFrame * frame);
RwMatrix *RwFrameGetLTM(RwFrame * frame) { return frame->getLTM(); }
RwMatrix *RwFrameGetMatrix(RwFrame * frame) { return &frame->matrix; }
RwFrame *RwFrameUpdateObjects(RwFrame * frame) { frame->updateObjects(); return frame; }
RwFrame *RwFrameCreate(void) { return rw::Frame::create(); }
//RwBool RwFrameInit(RwFrame *frame);
//RwBool RwFrameDeInit(RwFrame *frame);
RwBool RwFrameDestroy(RwFrame * frame) { frame->destroy(); return true; }
//void _rwFrameInit(RwFrame *frame);
//void _rwFrameDeInit(RwFrame *frame);
//RwBool RwFrameDirty(const RwFrame * frame);
//RwInt32 RwFrameCount(RwFrame * frame);
//RwBool RwFrameSetStaticPluginsSize(RwInt32 size);
RwInt32 RwFrameRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
	{ return Frame::registerPlugin(size, pluginID, constructCB, destructCB, (CopyConstructor)copyCB); }
//RwInt32 RwFrameGetPluginOffset(RwUInt32 pluginID);
//RwBool RwFrameValidatePlugins(const RwFrame * frame);
//RwFrame *_rwFrameCloneAndLinkClones(RwFrame * root);
//RwFrame *_rwFramePurgeClone(RwFrame *root);

RwInt32 RwFrameRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
	{ return Frame::registerPluginStream(pluginID, readCB, (StreamWrite)writeCB, (StreamGetSize)getSizeCB); }


rwFrameList *rwFrameListDeinitialize(rwFrameList *frameList) {
	rwFree(frameList->frames);
	frameList->frames = nil;
	return frameList;
}
rwFrameList *rwFrameListStreamRead(RwStream *stream, rwFrameList *fl) { return fl->streamRead(stream); }




RwCamera    *RwCameraBeginUpdate(RwCamera * camera)
{
	if (!camera->frameBuffer || !camera->getFrame())
		return NULL;
	camera->beginUpdate();
	if (!GetRenderState(STENCILENABLE) && glIsEnabled(GL_STENCIL_TEST))
		glDisable(GL_STENCIL_TEST);
	else if (GetRenderState(STENCILENABLE) && !glIsEnabled(GL_STENCIL_TEST))
		glEnable(GL_STENCIL_TEST);
	if (getenv("RESLOPSA_TRACE_STENCIL"))
	{
		GLint func = GL_NEVER, ref = 0;
		glGetIntegerv(GL_STENCIL_FUNC, &func);
		glGetIntegerv(GL_STENCIL_REF, &ref);
		fprintf(stderr, "camBegin fb=%dx%d type=%d glStencil=%d cache=%u func=0x%x ref=%d glBlend=%d blendCache=%d\n",
		        camera->frameBuffer->width, camera->frameBuffer->height, (int)camera->frameBuffer->type,
		        (int)glIsEnabled(GL_STENCIL_TEST), (uint32)GetRenderState(STENCILENABLE), func, ref,
		        (int)glIsEnabled(GL_BLEND), (int)gl3::getAlphaBlend());
	}
	return camera;
}
RwCamera    *RwCameraEndUpdate(RwCamera * camera)
{
	char path[1024];
	GLint boundFb = 0;
	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &boundFb);
	if (boundFb == 0 && PortTakeScreenshotRequest(path, sizeof(path)))
	{
		int32 width = RwRasterGetWidth(camera->frameBuffer);
		int32 height = RwRasterGetHeight(camera->frameBuffer);
		unsigned char *pixels = (unsigned char *)malloc((size_t)width * height * 4);
		if (pixels)
		{
			glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
			FILE *file = fopen(path, "wb");
			if (file)
			{
				fprintf(file, "P6\n%d %d\n255\n", width, height);
				for (int32 y = height - 1; y >= 0; y--)
					for (int32 x = 0; x < width; x++)
						fwrite(pixels + ((size_t)y * width + x) * 4, 1, 3, file);
				fclose(file);
			}
			free(pixels);
		}
	}
	camera->endUpdate();
	return camera;
}
RwCamera    *RwCameraClear(RwCamera * camera, RwRGBA * colour, RwInt32 clearMode)
{
	if (!camera->frameBuffer)
		return camera;
	camera->clear(colour, clearMode);
	return camera;
}
// WARNING: ignored argument
RwCamera    *RwCameraShowRaster(RwCamera * camera, void *pDev, RwUInt32 flags)
{
	if (const char *fps = getenv("RESLOPSA_FPS")) {
		static Uint32 lastFrame, startTime;
		int limit = atoi(fps);
		if (limit > 0) {
			Uint32 now = SDL_GetTicks();
			if (!startTime)
				startTime = now;
			Uint32 budget = 1000 / limit;
			if (now - startTime > 45000 && lastFrame && now - lastFrame < budget)
				SDL_Delay(budget - (now - lastFrame));
			lastFrame = SDL_GetTicks();
		}
	}
	camera->showRaster(flags);
#ifdef PLATFORM_LINUX
	PortWindowSwap((flags & rwRASTERFLIPWAITVSYNC) != 0);
#endif
	gGlobals.renderFrame++;
	return camera;
}
RwBool       RwCameraDestroy(RwCamera * camera) { camera->destroy(); return true; }
RwCamera    *RwCameraCreate(void) { return rw::Camera::create(); }
RwCamera    *RwCameraClone(RwCamera * camera) { return camera->clone(); }
RwCamera    *RwCameraSetViewOffset(RwCamera *camera, const RwV2d *offset) { camera->setViewOffset(offset); return camera; }
RwCamera    *RwCameraSetViewWindow(RwCamera *camera, const RwV2d *viewWindow) { camera->setViewWindow(viewWindow); return camera; }
RwCamera    *RwCameraSetProjection(RwCamera *camera, RwCameraProjection projection) { camera->projection = projection; return camera; }
RwCamera    *RwCameraSetNearClipPlane(RwCamera *camera, RwReal nearClip) { camera->setNearPlane(nearClip); return camera; }
RwCamera    *RwCameraSetFarClipPlane(RwCamera *camera, RwReal farClip) { camera->setFarPlane(farClip); return camera; }
RwInt32      RwCameraRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwInt32      RwCameraGetPluginOffset(RwUInt32 pluginID);
RwBool       RwCameraValidatePlugins(const RwCamera * camera);
RwFrustumTestResult RwCameraFrustumTestSphere(const RwCamera * camera, const RwSphere * sphere) { return (RwFrustumTestResult)camera->frustumTestSphere(sphere); }
const RwV2d *RwCameraGetViewOffset(const RwCamera *camera) { return &camera->viewOffset; }
RwCamera    *RwCameraSetRaster(RwCamera *camera, RwRaster *raster) { camera->frameBuffer = raster; return camera; }
RwRaster    *RwCameraGetRaster(const RwCamera *camera) { return camera->frameBuffer; }
RwCamera    *RwCameraSetZRaster(RwCamera *camera, RwRaster *zRaster) { camera->zBuffer = zRaster; return camera; }
RwRaster    *RwCameraGetZRaster(const RwCamera *camera) { return camera->zBuffer; }
RwReal       RwCameraGetNearClipPlane(const RwCamera *camera) { return camera->nearPlane; }
RwReal       RwCameraGetFarClipPlane(const RwCamera *camera) { return camera->farPlane; }
RwCamera    *RwCameraSetFogDistance(RwCamera *camera, RwReal fogDistance) { camera->fogPlane = fogDistance; return camera; }
RwReal       RwCameraGetFogDistance(const RwCamera *camera) { return camera->fogPlane; }
RwCamera    *RwCameraGetCurrentCamera(void) { return rw::engine->currentCamera; }
RwCameraProjection RwCameraGetProjection(const RwCamera *camera);
const RwV2d *RwCameraGetViewWindow(const RwCamera *camera) { return &camera->viewWindow; }
RwMatrix    *RwCameraGetViewMatrix(RwCamera *camera) { return &camera->viewMatrix; }
RwCamera    *RwCameraSetFrame(RwCamera *camera, RwFrame *frame) { camera->setFrame(frame); return camera; }
RwFrame     *RwCameraGetFrame(const RwCamera *camera) { return camera->getFrame(); }





RwImage     *RwImageCreate(RwInt32 width, RwInt32 height, RwInt32 depth) { return Image::create(width, height, depth); }
RwBool       RwImageDestroy(RwImage * image) { image->destroy(); return true; }
RwImage     *RwImageAllocatePixels(RwImage * image) { image->allocate(); return image; }
RwImage     *RwImageFreePixels(RwImage * image) { image->free(); return image; }
RwImage     *RwImageCopy(RwImage * destImage, const RwImage * sourceImage);
RwImage     *RwImageResize(RwImage * image, RwInt32 width, RwInt32 height);
RwImage     *RwImageApplyMask(RwImage * image, const RwImage * mask);
RwImage     *RwImageMakeMask(RwImage * image);
RwImage     *RwImageReadMaskedImage(const RwChar * imageName, const RwChar * maskname);
RwImage     *RwImageRead(const RwChar * imageName);
RwImage     *RwImageWrite(RwImage * image, const RwChar * imageName);
RwChar      *RwImageGetPath(void);
const RwChar *RwImageSetPath(const RwChar * path) { Image::setSearchPath(path); return path; }
RwImage     *RwImageSetStride(RwImage * image, RwInt32 stride) { image->stride = stride; return image; }
RwImage     *RwImageSetPixels(RwImage * image, RwUInt8 * pixels) { image->pixels = pixels; return image; }
RwImage     *RwImageSetPalette(RwImage * image, RwRGBA * palette) { image->palette = (uint8*)palette; return image; }
RwInt32      RwImageGetWidth(const RwImage * image) { return image->width; }
RwInt32      RwImageGetHeight(const RwImage * image) { return image->height; }
RwInt32      RwImageGetDepth(const RwImage * image) { return image->depth; }
RwInt32      RwImageGetStride(const RwImage * image) { return image->stride; }
RwUInt8     *RwImageGetPixels(const RwImage * image) { return image->pixels; }
RwRGBA      *RwImageGetPalette(const RwImage * image) { return (RwRGBA*)image->palette; }
RwUInt32     RwRGBAToPixel(RwRGBA * rgbIn, RwInt32 rasterFormat);
RwRGBA      *RwRGBASetFromPixel(RwRGBA * rgbOut, RwUInt32 pixelValue, RwInt32 rasterFormat);
RwBool       RwImageSetGamma(RwReal gammaValue);
RwReal       RwImageGetGamma(void);
RwImage     *RwImageGammaCorrect(RwImage * image);
RwRGBA      *RwRGBAGammaCorrect(RwRGBA * rgb);
RwInt32      RwImageRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwInt32      RwImageGetPluginOffset(RwUInt32 pluginID);
RwBool       RwImageValidatePlugins(const RwImage * image);
//RwBool       RwImageRegisterImageFormat(const RwChar * extension, RwImageCallBackRead imageRead, RwImageCallBackWrite imageWrite);
const RwChar *RwImageFindFileType(const RwChar * imageName);
RwInt32      RwImageStreamGetSize(const RwImage * image);
RwImage     *RwImageStreamRead(RwStream * stream);
const RwImage *RwImageStreamWrite(const RwImage * image, RwStream * stream);

RwImage *RwImageFindRasterFormat(RwImage *ipImage,RwInt32 nRasterType, RwInt32 *npWidth,RwInt32 *npHeight, RwInt32 *npDepth,RwInt32 *npFormat)
{
	return Raster::imageFindRasterFormat(ipImage, nRasterType, npWidth, npHeight, npDepth, npFormat) ? ipImage : nil;
}




RwRaster    *RwRasterCreate(RwInt32 width, RwInt32 height, RwInt32 depth, RwInt32 flags)
{
	if (getenv("RESLOPSA_TRACE_RASTERS"))
		fprintf(stderr, "raster create: %dx%d depth %d flags 0x%x\n", width, height, depth, flags);
	if (depth == 32 && (flags & rwRASTERFORMATMASK) == rwRASTERFORMAT888)
		flags = (flags & ~rwRASTERFORMATMASK) | rwRASTERFORMAT8888;
	if (depth == 0 && (flags & rwRASTERTYPEMASK) == rwRASTERTYPECAMERA)
		depth = 32;
	return Raster::create(width, height, depth, flags);
}
RwBool       RwRasterDestroy(RwRaster * raster) { rasterLocks.erase(raster); raster->destroy(); return true; }
RwInt32      RwRasterGetWidth(const RwRaster *raster) { return raster->width; }
RwInt32      RwRasterGetHeight(const RwRaster *raster) { return raster->height; }
RwInt32      RwRasterGetStride(const RwRaster *raster);
RwInt32      RwRasterGetDepth(const RwRaster *raster) { return raster->depth; }
RwInt32      RwRasterGetFormat(const RwRaster *raster);
RwInt32      RwRasterGetType(const RwRaster *raster);
RwRaster    *RwRasterGetParent(const RwRaster *raster) { return raster->parent; }
RwRaster    *RwRasterGetOffset(RwRaster *raster,  RwInt16 *xOffset, RwInt16 *yOffset);
RwInt32      RwRasterGetNumLevels(RwRaster * raster);
RwRaster    *RwRasterSubRaster(RwRaster * subRaster, RwRaster * raster, RwRect * rect);
RwRaster    *RwRasterRenderFast(RwRaster * raster, RwInt32 x, RwInt32 y) { return raster->renderFast(x, y) ? raster : nil; }
RwRaster    *RwRasterRender(RwRaster * raster, RwInt32 x, RwInt32 y);
RwRaster    *RwRasterRenderScaled(RwRaster * raster, RwRect * rect);
RwRaster    *RwRasterPushContext(RwRaster * raster) { return Raster::pushContext(raster); }
RwRaster    *RwRasterPopContext(void) { return Raster::popContext(); }
RwRaster    *RwRasterGetCurrentContext(void) { return Raster::getCurrentContext(); }
RwBool       RwRasterClear(RwInt32 pixelValue);
RwBool       RwRasterClearRect(RwRect * rpRect, RwInt32 pixelValue);
RwRaster    *RwRasterShowRaster(RwRaster * raster, void *dev, RwUInt32 flags);
RwUInt8     *RwRasterLock(RwRaster * raster, RwUInt8 level, RwInt32 lockMode);
RwRaster    *RwRasterUnlock(RwRaster * raster);
RwUInt8     *RwRasterLockPalette(RwRaster * raster, RwInt32 lockMode);
RwRaster    *RwRasterUnlockPalette(RwRaster * raster);
RwInt32      RwRasterRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwInt32      RwRasterGetPluginOffset(RwUInt32 pluginID);
RwBool       RwRasterValidatePlugins(const RwRaster * raster);

RwRaster *RwRasterSetFromImage(RwRaster *raster, RwImage *image) { return raster->setFromImage(image); }




RwTexture *RwTextureCreate(RwRaster * raster) { return Texture::create(raster); }
RwBool RwTextureDestroy(RwTexture * texture) { texture->destroy(); return true; }
RwTexture *RwTextureAddRef(RwTexture *texture) { texture->addRef(); return texture; }
// TODO
RwBool RwTextureSetMipmapping(RwBool enable) { return true; }
RwBool RwTextureGetMipmapping(void);
// TODO
RwBool RwTextureSetAutoMipmapping(RwBool enable) { return true; }
RwBool RwTextureGetAutoMipmapping(void);
RwBool RwTextureSetMipmapGenerationCallBack(RwTextureCallBackMipmapGeneration callback);
RwTextureCallBackMipmapGeneration RwTextureGetMipmapGenerationCallBack(void);
RwBool RwTextureSetMipmapNameCallBack(RwTextureCallBackMipmapName callback);
RwTextureCallBackMipmapName RwTextureGetMipmapNameCallBack(void);
RwBool RwTextureGenerateMipmapName(RwChar * name, RwChar * maskName, RwUInt8 mipLevel, RwInt32 format);
RwBool RwTextureRasterGenerateMipmaps(RwRaster * raster, RwImage * image);
static RwTextureCallBackRead g_textureReadCallBack;
static RwTextureCallBackFind g_textureFindCallBack;
RwTextureCallBackRead RwTextureGetReadCallBack(void) { return g_textureReadCallBack; }
RwTextureCallBackFind RwTextureGetFindCallBack(void) { return g_textureFindCallBack; }
RwBool RwTextureSetReadCallBack(RwTextureCallBackRead fpCallBack) {
	g_textureReadCallBack = fpCallBack;
	Texture::readCB = (Texture *(*)(const char*, const char*))fpCallBack;
	return true;
}
RwBool RwTextureSetFindCallBack(RwTextureCallBackFind fpCallBack) {
	g_textureFindCallBack = fpCallBack;
	Texture::findCB = (Texture *(*)(const char*))fpCallBack;
	return true;
}
RwTexture *RwTextureSetName(RwTexture * texture, const RwChar * name) { strncpy(texture->name, name, 32); return texture; }
RwTexture *RwTextureSetMaskName(RwTexture * texture, const RwChar * maskName);
RwChar *RwTextureGetName(RwTexture *texture) { return texture->name; }
RwChar *RwTextureGetMaskName(RwTexture *texture);
RwTexture *RwTextureSetRaster(RwTexture * texture, RwRaster * raster) { texture->raster = raster; return texture; }
RwTexture   *RwTextureRead(const RwChar * name, const RwChar * maskName) { return Texture::read(name, maskName); }
RwRaster *RwTextureGetRaster(const RwTexture *texture) { return texture->raster; }
RwInt32 RwTextureRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwInt32 RwTextureGetPluginOffset(RwUInt32 pluginID);
RwBool RwTextureValidatePlugins(const RwTexture * texture);

RwTexDictionary *RwTextureGetDictionary(RwTexture *texture);
RwTexture *RwTextureSetFilterMode(RwTexture *texture, RwTextureFilterMode filtering) { texture->setFilter((Texture::FilterMode)filtering); return texture; }
RwTextureFilterMode RwTextureGetFilterMode(const RwTexture *texture);
RwTexture *RwTextureSetAddressing(RwTexture *texture, RwTextureAddressMode addressing) {
	texture->setAddressU((Texture::Addressing)addressing);
	texture->setAddressV((Texture::Addressing)addressing);
	return texture;
}
RwTexture *RwTextureSetAddressingU(RwTexture *texture, RwTextureAddressMode addressing) {
	texture->setAddressU((Texture::Addressing)addressing);
	return texture;
}
RwTexture *RwTextureSetAddressingV(RwTexture *texture, RwTextureAddressMode addressing) {
	texture->setAddressV((Texture::Addressing)addressing);
	return texture;
}
RwTextureAddressMode RwTextureGetAddressing(const RwTexture *texture);
RwTextureAddressMode RwTextureGetAddressingU(const RwTexture *texture);
RwTextureAddressMode RwTextureGetAddressingV(const RwTexture *texture);

// TODO
void _rwD3D8TexDictionaryEnableRasterFormatConversion(bool enable) { }


// hack for reading native textures
static Raster *expandTo32Bit(Raster *raster)
{
	if ((raster->format & 0xF00) != Raster::C888 || raster->depth != 24)
		return raster;
	Raster *out = Raster::create(raster->width, raster->height, 32, (raster->format & ~0xF00) | Raster::C8888 |
	                                                                  Raster::TEXTURE);
	if (out == nil)
		return raster;
	int levels = raster->getNumLevels();
	for (int level = 0; level < levels; level++) {
		int width = raster->width >> level;
		int height = raster->height >> level;
		if (width < 1)
			width = 1;
		if (height < 1)
			height = 1;
		uint8 *src = raster->lock(level, Raster::LOCKREAD);
		uint8 *dst = out->lock(level, Raster::LOCKWRITE | Raster::LOCKNOFETCH);
		if (src && dst)
			for (int y = 0; y < height; y++) {
				uint8 *srow = src + y * width * 3;
				uint8 *drow = dst + (height - 1 - y) * width * 4;
				for (int x = 0; x < width; x++) {
					drow[x * 4 + 0] = srow[x * 3 + 0];
					drow[x * 4 + 1] = srow[x * 3 + 1];
					drow[x * 4 + 2] = srow[x * 3 + 2];
					drow[x * 4 + 3] = 255;
				}
			}
		raster->unlock(level);
		out->unlock(level);
	}
	raster->destroy();
	return out;
}

static Raster *convertToCurrentPlatform(Raster *raster)
{
	bool x8 = (raster->platform == PLATFORM_D3D9 || raster->platform == PLATFORM_D3D8) &&
	          (raster->format & 0xF00) == Raster::C888 && raster->depth == 32;
	Raster *converted = Raster::convertTexToCurrentPlatform(raster);
	if (converted->platform == rw::platform) {
		if (x8 && getenv("RESLOPSA_TRACE_CONVERT"))
			fprintf(stderr, "convert: 0x%x depth %d -> 32 bit\n", converted->format, converted->depth);
		return x8 ? expandTo32Bit(converted) : converted;
	}
	int format = converted->format;
	bool promote = (format & 0xF00) == Raster::C888;
	if (promote)
		format = (format & ~0xF00) | Raster::C8888;
	Raster *out = Raster::create(converted->width, converted->height, promote ? 32 : converted->depth,
	                             format | Raster::TEXTURE);
	if (out == nil)
		return converted;
	int levels = converted->getNumLevels();
	for (int level = 0; level < levels; level++) {
		int width = converted->width >> level;
		int height = converted->height >> level;
		int srcBpp = converted->depth / 8;
		int dstBpp = promote ? 4 : srcBpp;
		if (width < 1)
			width = 1;
		if (height < 1)
			height = 1;
		uint8 *src = converted->lock(level, Raster::LOCKREAD);
		uint8 *dst = out->lock(level, Raster::LOCKWRITE | Raster::LOCKNOFETCH);
		if (src && dst)
			for (int y = 0; y < height; y++) {
				uint8 *srow = src + y * width * srcBpp;
				uint8 *drow = dst + (height - 1 - y) * width * dstBpp;
				if (promote)
					for (int x = 0; x < width; x++) {
						drow[x * 4 + 0] = srow[x * srcBpp + 0];
						drow[x * 4 + 1] = srow[x * srcBpp + 1];
						drow[x * 4 + 2] = srow[x * srcBpp + 2];
						drow[x * 4 + 3] = 255;
					}
				else
					memcpy(drow, srow, width * srcBpp);
			}
		converted->unlock(level);
		out->unlock(level);
	}
	converted->destroy();
	return out;
}

static void DumpTexture(RwTexture *tex, const char *dir, const char *prefix)
{
	static int count;
	static std::set<RwTexture *> dumped;
	Raster *raster = tex->raster;
	if (!raster || !dumped.insert(tex).second)
		return;
	char name[96];
	int j = 0;
	for (const char *p = tex->name; *p && j < (int)sizeof(name) - 1; p++)
		name[j++] = (*p == '/' || *p == '\\' || *p == ':' || *p == '*' || *p == '?' || *p == '"' ||
		             *p == '<' || *p == '>' || *p == '|') ? '_' : *p;
	name[j] = 0;
	char path[512];
	snprintf(path, sizeof(path), "%s/%s%04d_%s.bmp", dir, prefix, count++, name[0] ? name : "unnamed");
	RwImage *image = RwImageCreate(raster->width, raster->height, raster->depth);
	if (!image)
		return;
	RwImageAllocatePixels(image);
	if (RwImageSetFromRaster(image, raster))
		RtBMPImageWrite(image, path);
	RwImageDestroy(image);
}


static uint16 Expand565(uint16 v)
{
	uint16 r = (v >> 11) & 0x1F, g = (v >> 5) & 0x3F, b = v & 0x1F;
	uint16 r8 = (r << 3) | (r >> 2);
	uint16 g8 = (g << 2) | (g >> 4);
	uint16 b8 = (b << 3) | (b >> 2);
	return (r8 << 16) | (g8 << 8) | b8 | 0xFF000000;
}

static uint16 Expand5551(uint16 v)
{
	uint16 r = (v >> 10) & 0x1F, g = (v >> 5) & 0x1F, b = v & 0x1F, a = (v >> 15) & 1;
	uint16 r8 = (r << 3) | (r >> 2), g8 = (g << 3) | (g >> 2), b8 = (b << 3) | (b >> 2);
	return (r8 << 16) | (g8 << 8) | b8 | (a ? 0xFF000000 : 0);
}

static uint16 Expand4444(uint16 v)
{
	uint16 r = (v >> 8) & 0xF, g = (v >> 4) & 0xF, b = v & 0xF, a = (v >> 12) & 0xF;
	return (((r << 4) | r) << 16) | (((g << 4) | g) << 8) | ((b << 4) | b) | (((a << 4) | a) << 24);
}

static Raster *convertUncompressedD3D9(Raster *src, uint32 d3dformat)
{
	using namespace rw::d3d;
	if (src->platform != rw::PLATFORM_D3D9 || GETD3DRASTEREXT(src)->customFormat)
		return nil;
	if (src->format & (Raster::PAL4 | Raster::PAL8))
		return nil;
	int32 sfmt = src->format & 0xF00;
	int32 sdepth = src->depth;
	int32 dfmt, ddepth, sbpp, dbpp;
	if (sdepth == 32) { dfmt = Raster::C8888; ddepth = 32; sbpp = 4; dbpp = 4; }
	else if (sdepth == 24) { dfmt = Raster::C888; ddepth = 24; sbpp = 3; dbpp = 3; }
	else if (sdepth == 16 && sfmt == Raster::C1555) { dfmt = Raster::C1555; ddepth = 16; sbpp = 2; dbpp = 2; }
	else if (sdepth == 16 && sfmt == Raster::C565) { dfmt = Raster::C8888; ddepth = 32; sbpp = 2; dbpp = 4; }
	else if (sdepth == 16 && sfmt == Raster::C4444) { dfmt = Raster::C8888; ddepth = 32; sbpp = 2; dbpp = 4; }
	else return nil;

	Raster *dst = Raster::create(src->width, src->height, ddepth,
	                             dfmt | (src->format & (Raster::MIPMAP | Raster::AUTOMIPMAP)) | Raster::TEXTURE);
	if (!dst)
		return nil;
	bool noflip = getenv("RESLOPSA_NATIVE32_NOFLIP") != nil;
	int32 levels = src->getNumLevels();
	for (int32 level = 0; level < levels; level++) {
		int32 w = src->width >> level, h = src->height >> level;
		if (w < 1) w = 1;
		if (h < 1) h = 1;
		uint8 *sp = src->lock(level, Raster::LOCKREAD);
		uint8 *dp = dst->lock(level, Raster::LOCKWRITE | Raster::LOCKNOFETCH);
		if (sp && dp) {
			int32 sstride = src->stride, dstride = dst->stride;
			for (int32 y = 0; y < h; y++) {
				const uint8 *srow = sp + y * sstride;
				uint8 *drow = dp + (noflip ? y : (h - 1 - y)) * dstride;
				for (int32 x = 0; x < w; x++) {
					const uint8 *s = srow + x * sbpp;
					uint8 *d = drow + x * dbpp;
					if (sbpp == 4) {
						d[0] = s[2]; d[1] = s[1]; d[2] = s[0];
						d[3] = d3dformat == 22 ? 255 : s[3];
					} else if (sbpp == 3) {
						d[0] = s[2]; d[1] = s[1]; d[2] = s[0];
					} else if (dfmt == Raster::C1555) {
						uint16 v;
						memcpy(&v, s, 2);
						v = (uint16)((v & 0x8000) | ((v & 0x001F) << 10) | (v & 0x03E0) | ((v >> 10) & 0x001F));
						memcpy(d, &v, 2);
					} else {
						uint16 v;
						memcpy(&v, s, 2);
						uint32 c = sfmt == Raster::C565 ? Expand565(v) : Expand4444(v);
						d[0] = (c >> 16) & 0xFF;
						d[1] = (c >> 8) & 0xFF;
						d[2] = c & 0xFF;
						d[3] = (c >> 24) & 0xFF;
					}
				}
			}
		}
		if (sp)
			src->unlock(level);
		if (dp)
			dst->unlock(level);
	}
	src->destroy();
	return dst;
}

RwBool rwNativeTextureHackRead(RwStream *stream, RwTexture **tex, RwInt32 size)
{
	uint32 d3dformat = 0;
	{
		Stream *s = (Stream *)stream;
		int32 pos = s->tell();
		ChunkHeaderInfo header;
		if (readChunkHeaderInfo(s, &header) && header.type == ID_STRUCT) {
			uint8 buf[80];
			if (s->read8(buf, sizeof(buf)) == sizeof(buf))
				memcpy(&d3dformat, buf + 76, 4);
		}
		s->seek(pos, 0);
	}
	*tex = Texture::streamReadNative(stream);
	if (getenv("RESLOPSA_TRACE_CONVERT") && *tex && (*tex)->raster)
		fprintf(stderr, "before convert: %s platform %d format 0x%x depth %d\n", (*tex)->name,
		        (*tex)->raster->platform, (*tex)->raster->format, (*tex)->raster->depth);
	if (*tex && (*tex)->raster) {
		Raster *converted = convertUncompressedD3D9((*tex)->raster, d3dformat);
		if (converted)
			(*tex)->raster = converted;
		else
			(*tex)->raster = convertToCurrentPlatform((*tex)->raster);
	}
	if (getenv("RESLOPSA_TRACE_TEXTURES") && *tex && (*tex)->raster)
		fprintf(stderr, "texture: %s platform %d format %d depth %d levels %d\n", (*tex)->name,
		        (*tex)->raster->platform, (*tex)->raster->format, (*tex)->raster->depth,
		        (*tex)->raster->getNumLevels());
	return *tex != nil;
}





RwTexDictionary *RwTexDictionaryCreate(void) { return TexDictionary::create(); }
RwBool RwTexDictionaryDestroy(RwTexDictionary * dict) { dict->destroy(); return true; }
RwTexture *RwTexDictionaryAddTexture(RwTexDictionary * dict, RwTexture * texture) { dict->addFront(texture); return texture; }
//RwTexture *RwTexDictionaryRemoveTexture(RwTexture * texture);
RwTexture *RwTexDictionaryFindNamedTexture(RwTexDictionary * dict, const RwChar * name) { return dict->find(name); }
RwTexDictionary *RwTexDictionaryGetCurrent(void) { return TexDictionary::getCurrent(); }
RwTexDictionary *RwTexDictionarySetCurrent(RwTexDictionary * dict) { TexDictionary::setCurrent(dict); return dict; }
const RwTexDictionary *RwTexDictionaryForAllTextures(const RwTexDictionary * dict, RwTextureCallBack fpCallBack, void *pData) {
	FORLIST(lnk, ((RwTexDictionary*)dict)->textures)
		if(fpCallBack(Texture::fromDict(lnk), pData) == nil)
			break;
	return dict;
}
RwBool RwTexDictionaryForAllTexDictionaries(RwTexDictionaryCallBack fpCallBack, void *pData);
RwInt32 RwTexDictionaryRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwInt32 RwTexDictionaryGetPluginOffset(RwUInt32 pluginID);
RwBool RwTexDictionaryValidatePlugins(const RwTexDictionary * dict);
RwUInt32 RwTexDictionaryStreamGetSize(const RwTexDictionary *texDict);
RwTexDictionary *RwTexDictionaryStreamRead(RwStream *stream);
const RwTexDictionary *RwTexDictionaryStreamWrite(const RwTexDictionary *texDict, RwStream *stream) {
	((RwTexDictionary*)texDict)->streamWrite(stream);
	return texDict;
}





RwStream *RwStreamOpen(RwStreamType type, RwStreamAccessType accessType, const void *pData) {
	StreamFile *file;
	StreamMemory *mem;
	RwMemory *memargs;
	const char *mode;

	switch(accessType){
	case rwSTREAMREAD: mode = "rb"; break;
	case rwSTREAMWRITE: mode = "wb"; break;
	case rwSTREAMAPPEND: mode = "ab"; break;
	default: return nil;
	}

	// oh god this is horrible. librw streams really need fixing
	switch(type){
	case rwSTREAMFILENAME:{
		StreamFile fakefile;
		if (getenv("RESLOPSA_TRACE_STREAMS"))
			fprintf(stderr, "librw stream: %s\n", (const char *)pData);
		file = rwNewT(StreamFile, 1, 0);
		memcpy(file, &fakefile, sizeof(StreamFile));
#ifdef PLATFORM_LINUX
		std::string resolved = ResolvePath((const char *)pData);
		if (file->open(resolved.c_str(), mode)) {
			addOpenStream(file);
			return file;
		}
#else
		if (file->open((char*)pData, mode)) {
			addOpenStream(file);
			return file;
		}
#endif
		rwFree(file);
		return nil;
	}
	case rwSTREAMMEMORY:{
		StreamMemory fakemem;
		memargs = (RwMemory*)pData;
		mem = rwNewT(StreamMemory, 1, 0);
		memcpy(mem, &fakemem, sizeof(StreamMemory));
		if(mem->open(memargs->start, memargs->length)) {
			addOpenStream(mem);
			return mem;
		}
		rwFree(mem);
		return nil;
	}
	default:
		assert(0 && "unknown type");
		return nil;
	}
}
RwBool RwStreamClose(RwStream * stream, void *pData)
{
	if (!stream)
		return false;
	if (!removeOpenStream(stream))
		return true;
	stream->close();
	rwFree(stream);
	return true;
}
RwUInt32 RwStreamRead(RwStream * stream, void *buffer, RwUInt32 length) { return stream->read8(buffer, length); }
RwStream *RwStreamWrite(RwStream * stream, const void *buffer, RwUInt32 length) { stream->write8(buffer, length); return stream; }
RwStream *RwStreamSkip(RwStream * stream, RwUInt32 offset) { stream->seek(offset); return stream; }

RwBool RwStreamFindChunk(RwStream *stream, RwUInt32 type, RwUInt32 *lengthOut, RwUInt32 *versionOut)
	{ return findChunk(stream, type, lengthOut, versionOut); }



void RwIm2DVertexSetCameraX(RwIm2DVertex *vert, RwReal camx) { }
void RwIm2DVertexSetCameraY(RwIm2DVertex *vert, RwReal camy) { }
void RwIm2DVertexSetCameraZ(RwIm2DVertex *vert, RwReal camz) { vert->setCameraZ(camz); }
void RwIm2DVertexSetRecipCameraZ(RwIm2DVertex *vert, RwReal recipz) { vert->setRecipCameraZ(recipz); }
void RwIm2DVertexSetScreenX(RwIm2DVertex *vert, RwReal scrnx) { vert->setScreenX(scrnx); }
void RwIm2DVertexSetScreenY(RwIm2DVertex *vert, RwReal scrny) { vert->setScreenY(scrny); }
void RwIm2DVertexSetScreenZ(RwIm2DVertex *vert, RwReal scrnz) { vert->setScreenZ(scrnz); }
float RwIm2DVertexGetScreenX(RwIm2DVertex *vert) { return vert->getScreenX(); }
float RwIm2DVertexGetScreenY(RwIm2DVertex *vert) { return vert->getScreenY(); }
float RwIm2DVertexGetScreenZ(RwIm2DVertex *vert) { return vert->getScreenZ(); }
void RwIm2DVertexSetU(RwIm2DVertex *vert, RwReal texU, RwReal recipz) { vert->setU(texU, recipz); }
void RwIm2DVertexSetV(RwIm2DVertex *vert, RwReal texV, RwReal recipz) { vert->setV(texV, recipz); }
void RwIm2DVertexSetIntRGBA(RwIm2DVertex *vert, RwUInt8 red, RwUInt8 green, RwUInt8 blue, RwUInt8 alpha) { vert->setColor(red, green, blue, alpha); }

RwReal RwIm2DGetNearScreenZ(void) { return im2d::GetNearZ(); }
RwReal RwIm2DGetFarScreenZ(void) { return im2d::GetFarZ(); }
RwBool RwIm2DRenderLine(RwIm2DVertex *vertices, RwInt32 numVertices, RwInt32 vert1, RwInt32 vert2)
	{ im2d::RenderLine(vertices, numVertices, vert1, vert2); return true; }
RwBool RwIm2DRenderTriangle(RwIm2DVertex *vertices, RwInt32 numVertices, RwInt32 vert1, RwInt32 vert2, RwInt32 vert3 )
	{ im2d::RenderTriangle(vertices, numVertices, vert1, vert2, vert3); return true; }
RwBool RwIm2DRenderPrimitive(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices)
	{ im2d::RenderPrimitive((PrimitiveType)primType, vertices, numVertices); return true; }
RwBool RwIm2DRenderIndexedPrimitive(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices, RwImVertexIndex *indices, RwInt32 numIndices)
{
	if (getenv("RESLOPSA_TRACE_IM2D"))
		fprintf(stderr, "im2d: %d verts, %d indices, prim %d\n", numVertices, numIndices, (int)primType);
	im2d::RenderIndexedPrimitive((PrimitiveType)primType, vertices, numVertices, indices, numIndices);
	return true;
}


void RwIm3DVertexSetPos(RwIm3DVertex *vert, RwReal x, RwReal y, RwReal z) { vert->setX(x); vert->setY(y); vert->setZ(z); }
void RwIm3DVertexSetU(RwIm3DVertex *vert, RwReal u) { vert->setU(u); }
void RwIm3DVertexSetV(RwIm3DVertex *vert, RwReal v) { vert->setV(v); }
void RwIm3DVertexSetRGBA(RwIm3DVertex *vert, RwUInt8 r, RwUInt8 g, RwUInt8 b, RwUInt8 a) { vert->setColor(r, g, b, a); }

void  *RwIm3DTransform(RwIm3DVertex *pVerts, RwUInt32 numVerts, RwMatrix *ltm, RwUInt32 flags) { im3d::Transform(pVerts, numVerts, ltm, flags); return pVerts; }
RwBool RwIm3DEnd(void) { im3d::End(); return true; }
RwBool RwIm3DRenderLine(RwInt32 vert1, RwInt32 vert2) {
	RwImVertexIndex indices[2];
	indices[0] = vert1;
	indices[1] = vert2;
	im3d::RenderIndexedPrimitive((PrimitiveType)PRIMTYPELINELIST, indices, 2);
	return true;
}

RwStream *RwStreamWriteChunkHeader(RwStream *stream, RwUInt32 type, RwUInt32 size)
{
	writeChunkHeader((Stream *)stream, type, size);
	return stream;
}

RwBool RwStreamReadChunkHeaderInfo(RwStream *stream, RwChunkHeaderInfo *header)
{
	ChunkHeaderInfo info;
	if (!readChunkHeaderInfo((Stream *)stream, &info))
		return false;
	header->type = info.type;
	header->length = info.length;
	header->version = info.version;
	return true;
}
RwBool RwIm3DRenderTriangle(RwInt32 vert1, RwInt32 vert2, RwInt32 vert3);
RwBool RwIm3DRenderIndexedPrimitive(RwPrimitiveType primType, RwImVertexIndex *indices, RwInt32 numIndices) { im3d::RenderIndexedPrimitive((PrimitiveType)primType, indices, numIndices); return true; }
RwBool RwIm3DRenderPrimitive(RwPrimitiveType primType);





RwBool RwRenderStateGet(RwRenderState state, void *value)
{
	uint32 *uival = (uint32*)value;
	uint32 fog;
	switch(state){
	case rwRENDERSTATETEXTURERASTER: *(void**)value = GetRenderStatePtr(TEXTURERASTER); return true;
	case rwRENDERSTATETEXTUREADDRESS: *uival = GetRenderState(TEXTUREADDRESS); return true;
	case rwRENDERSTATETEXTUREADDRESSU: *uival = GetRenderState(TEXTUREADDRESSU); return true;
	case rwRENDERSTATETEXTUREADDRESSV: *uival = GetRenderState(TEXTUREADDRESSV); return true;
	case rwRENDERSTATETEXTUREPERSPECTIVE: *uival = 1; return true;
	case rwRENDERSTATEZTESTENABLE: *uival = GetRenderState(ZTESTENABLE); return true;
	case rwRENDERSTATESHADEMODE: *uival = rwSHADEMODEGOURAUD; return true;
	case rwRENDERSTATEZWRITEENABLE: *uival = GetRenderState(ZWRITEENABLE); return true;
	case rwRENDERSTATETEXTUREFILTER: *uival = GetRenderState(TEXTUREFILTER); return true;
	case rwRENDERSTATESRCBLEND: *uival = GetRenderState(SRCBLEND); return true;
	case rwRENDERSTATEDESTBLEND: *uival = GetRenderState(DESTBLEND); return true;
	case rwRENDERSTATEVERTEXALPHAENABLE: *uival = GetRenderState(VERTEXALPHA); return true;
	case rwRENDERSTATEBORDERCOLOR: *uival = 0; return true;
	case rwRENDERSTATEFOGENABLE: *uival = GetRenderState(FOGENABLE); return true;
	case rwRENDERSTATEFOGCOLOR:
		// have to swap R and B here
		fog = GetRenderState(FOGCOLOR);
		*uival = (fog>>16)&0xFF;
		*uival |= (fog&0xFF)<<16;
		*uival |= fog&0xFF00;
		*uival |= fog&0xFF000000;
		return true;
	case rwRENDERSTATEFOGTYPE: *uival = rwFOGTYPELINEAR; return true;
	case rwRENDERSTATEFOGDENSITY: *(float*)value = 1.0f; return true;
	case rwRENDERSTATECULLMODE: *uival = GetRenderState(CULLMODE); return true;
	case rwRENDERSTATEALPHATESTFUNCTION:
		switch((uint32)GetRenderState(ALPHATESTFUNC)){
		case ALPHAALWAYS: *uival = rwALPHATESTFUNCTIONALWAYS; break;
		case ALPHAGREATEREQUAL: *uival = rwALPHATESTFUNCTIONGREATEREQUAL; break;
		default: *uival = rwALPHATESTFUNCTIONLESS; break;
		}
		return true;
	case rwRENDERSTATEALPHATESTFUNCTIONREF: *uival = GetRenderState(ALPHATESTREF); return true;
	case rwRENDERSTATESTENCILENABLE: *uival = GetRenderState(STENCILENABLE); return true;
	case rwRENDERSTATESTENCILFAIL: *uival = GetRenderState(STENCILFAIL); return true;
	case rwRENDERSTATESTENCILZFAIL: *uival = GetRenderState(STENCILZFAIL); return true;
	case rwRENDERSTATESTENCILPASS: *uival = GetRenderState(STENCILPASS); return true;
	case rwRENDERSTATESTENCILFUNCTION: *uival = GetRenderState(STENCILFUNCTION); return true;
	case rwRENDERSTATESTENCILFUNCTIONREF: *uival = GetRenderState(STENCILFUNCTIONREF); return true;
	case rwRENDERSTATESTENCILFUNCTIONMASK: *uival = GetRenderState(STENCILFUNCTIONMASK); return true;
	case rwRENDERSTATESTENCILFUNCTIONWRITEMASK: *uival = GetRenderState(STENCILFUNCTIONWRITEMASK); return true;

	case rwRENDERSTATEFOGTABLE:
	case rwRENDERSTATEALPHAPRIMITIVEBUFFER:
	default:
		return false;
	}
}
RwBool RwRenderStateSet(RwRenderState state, void *value)
{
	uint32 uival = (uintptr)value;
	uint32 fog;
	if (getenv("RESLOPSA_TRACE_STENCIL") && state >= rwRENDERSTATESTENCILENABLE && state <= rwRENDERSTATESTENCILFUNCTIONWRITEMASK)
		fprintf(stderr, "stencil set state=%d value=%u\n", (int)state, uival);
	switch(state){
	case rwRENDERSTATETEXTURERASTER:
		if (value && getenv("RESLOPSA_UVCHECK"))
			value = GetCheckerRaster();
		SetRenderStatePtr(TEXTURERASTER, value);
		return true;
	case rwRENDERSTATETEXTUREADDRESS: SetRenderState(TEXTUREADDRESS, uival); return true;
	case rwRENDERSTATETEXTUREADDRESSU: SetRenderState(TEXTUREADDRESSU, uival); return true;
	case rwRENDERSTATETEXTUREADDRESSV: SetRenderState(TEXTUREADDRESSV, uival); return true;
	case rwRENDERSTATETEXTUREPERSPECTIVE: return true;
	case rwRENDERSTATEZTESTENABLE: SetRenderState(ZTESTENABLE, uival); return true;
	case rwRENDERSTATESHADEMODE: return true;
	case rwRENDERSTATEZWRITEENABLE: SetRenderState(ZWRITEENABLE, uival); return true;
	case rwRENDERSTATETEXTUREFILTER: SetRenderState(TEXTUREFILTER, uival); return true;
	case rwRENDERSTATESRCBLEND: SetRenderState(SRCBLEND, uival); return true;
	case rwRENDERSTATEDESTBLEND: SetRenderState(DESTBLEND, uival); return true;
	case rwRENDERSTATEVERTEXALPHAENABLE: SetRenderState(VERTEXALPHA, uival); return true;
	case rwRENDERSTATEBORDERCOLOR: return true;
	case rwRENDERSTATEFOGENABLE: SetRenderState(FOGENABLE, uival); return true;
	case rwRENDERSTATEFOGCOLOR:
		// have to swap R and B here
		fog = (uival>>16)&0xFF;
		fog |= (uival&0xFF)<<16;
		fog |= uival&0xFF00;
		fog |= uival&0xFF000000;
		SetRenderState(FOGCOLOR, fog);
		return true;
	case rwRENDERSTATEFOGTYPE: return true;
	case rwRENDERSTATEFOGDENSITY: return true;
	case rwRENDERSTATEFOGTABLE: return true;
	case rwRENDERSTATEALPHAPRIMITIVEBUFFER: return true;
	case rwRENDERSTATECULLMODE: SetRenderState(CULLMODE, uival); return true;
	case rwRENDERSTATEALPHATESTFUNCTION: {
		uint32 func;
		switch(uival){
		case rwALPHATESTFUNCTIONALWAYS: func = ALPHAALWAYS; break;
		case rwALPHATESTFUNCTIONGREATER:
		case rwALPHATESTFUNCTIONGREATEREQUAL:
		case rwALPHATESTFUNCTIONEQUAL:
		case rwALPHATESTFUNCTIONNOTEQUAL: func = ALPHAGREATEREQUAL; break;
		case rwALPHATESTFUNCTIONLESS:
		case rwALPHATESTFUNCTIONLESSEQUAL: func = ALPHALESS; break;
		case rwALPHATESTFUNCTIONNEVER:
			SetRenderState(ALPHATESTREF, 0);
			func = ALPHALESS;
			break;
		default: func = ALPHAALWAYS; break;
		}
		SetRenderState(ALPHATESTFUNC, func);
		return true;
	}
	case rwRENDERSTATEALPHATESTFUNCTIONREF: SetRenderState(ALPHATESTREF, uival); return true;
	case rwRENDERSTATESTENCILENABLE: SetRenderState(STENCILENABLE, uival); return true;
	case rwRENDERSTATESTENCILFAIL: SetRenderState(STENCILFAIL, uival); return true;
	case rwRENDERSTATESTENCILZFAIL: SetRenderState(STENCILZFAIL, uival); return true;
	case rwRENDERSTATESTENCILPASS: SetRenderState(STENCILPASS, uival); return true;
	case rwRENDERSTATESTENCILFUNCTION: SetRenderState(STENCILFUNCTION, uival); return true;
	case rwRENDERSTATESTENCILFUNCTIONREF: SetRenderState(STENCILFUNCTIONREF, uival); return true;
	case rwRENDERSTATESTENCILFUNCTIONMASK: SetRenderState(STENCILFUNCTIONMASK, uival); return true;
	case rwRENDERSTATESTENCILFUNCTIONWRITEMASK: SetRenderState(STENCILFUNCTIONWRITEMASK, uival); return true;

	default:
		return true;
	}
}

static rw::MemoryFunctions gMemfuncs;
static void *(*real_malloc)(size_t size, uint32 hint);
static void *(*real_realloc)(void *mem, size_t newSize, uint32 hint);
static void *mallocWrap(size_t sz, uint32 hint) { if(sz == 0) return nil; return real_malloc(sz, hint); }
static void *reallocWrap(void *p, size_t sz, uint32 hint) { return real_realloc(p, sz, hint); }


// WARNING: unused parameters
RwBool RwEngineInit(RwMemoryFunctions *memFuncs, RwUInt32 initFlags, RwUInt32 resArenaSize) {
	if(memFuncs){
		real_malloc = memFuncs->rwmalloc;
		real_realloc = memFuncs->rwrealloc;
		gMemfuncs.rwmalloc = mallocWrap;
		gMemfuncs.rwrealloc = reallocWrap;
		gMemfuncs.rwfree = memFuncs->rwfree;
		Engine::init(&gMemfuncs);
	}else{
		Engine::init(nil);
	}
	gGlobals.stdFunc[rwSTANDARDNATIVETEXTUREREAD] =
		(RwBool (*)(RwStream *, RwTexture **, RwInt32))rwNativeTextureHackRead;
	gGlobals.stringFuncs.vecSprintf = rwVecSprintf;
	return true;
}
static RwVideoMode shimModes[64];
static RwInt32 shimNumModes;
static RwInt32 shimLibrwModes;
static RwInt32 shimCurrentMode;
static SDL_Window *shimWindow;
static bool shimStarted;

static bool ShimWindowed()
{
	const char *windowed = getenv("RESLOPSA_WINDOWED");
	if (windowed && *windowed && strcmp(windowed, "0") != 0)
		return true;
	return getenv("GTASA_PORT_WINDOWED") != nil;
}

static void ApplyShimVideoMode()
{
#ifdef PLATFORM_LINUX
	if (!shimStarted || !shimWindow || shimCurrentMode < 0 || shimCurrentMode >= shimNumModes)
		return;
	PortVideoMode mode;
	mode.width = shimModes[shimCurrentMode].width;
	mode.height = shimModes[shimCurrentMode].height;
	mode.depth = shimModes[shimCurrentMode].depth;
	mode.fullScreen = !ShimWindowed();
	mode.refreshRate = 0;
	PortWindowSetVideoMode(mode);
	if (getenv("RESLOPSA_TRACE_WINDOW"))
		fprintf(stderr, "shim mode: %dx%d index %d %s\n", mode.width, mode.height, shimCurrentMode,
		        mode.fullScreen ? "full screen" : "windowed");
#endif
}

RwBool RwEngineOpen(RwEngineOpenParams *initParams) {
	static EngineOpenParams openParams;
	static SDL_Window *window;
	window = (SDL_Window *)initParams->displayID;
	shimWindow = window;
	if (getenv("RESLOPSA_TRACE_WINDOW"))
		fprintf(stderr, "engine open: window %p flags 0x%x\n", (void *)window,
		        window ? SDL_GetWindowFlags(window) : 0);
	openParams.window = &window;
	openParams.width = 800;
	openParams.height = 600;
	RwInt32 requestedWidth = 0, requestedHeight = 0;
	if (window) {
		SDL_GetWindowSize(window, &openParams.width, &openParams.height);
	}
	const char *requested = getenv("RESLOPSA_MODE");
	if (!requested || !*requested) {
		SDL_DisplayMode desktop;
		if (SDL_GetDesktopDisplayMode(0, &desktop) == 0 && desktop.w > 0 && desktop.h > 0) {
			char native[32];
			snprintf(native, sizeof(native), "%dx%d", desktop.w, desktop.h);
			setenv("RESLOPSA_MODE", native, 0);
			requested = getenv("RESLOPSA_MODE");
		}
	}
	if (requested && sscanf(requested, "%dx%d", &requestedWidth, &requestedHeight) == 2) {
		openParams.width = requestedWidth;
		openParams.height = requestedHeight;
	}
	openParams.windowtitle = "GTA San Andreas";
	if (!Engine::open(&openParams))
		return false;

	shimLibrwModes = Engine::getNumVideoModes();
	shimNumModes = 0;
	for (RwInt32 i = 0; i < shimLibrwModes && shimNumModes < 64; i++) {
		RwVideoMode mode;
		if (Engine::getVideoModeInfo(&mode, i)) {
			shimModes[shimNumModes] = mode;
			shimModes[shimNumModes].flags |= rwVIDEOMODEEXCLUSIVE;
			shimNumModes++;
		}
	}
	RwBool has800 = false;
	for (RwInt32 i = 0; i < shimNumModes; i++)
		if (shimModes[i].width == 800 && shimModes[i].height == 600 && shimModes[i].depth == 32)
			has800 = true;
	if (!has800 && shimNumModes < 64) {
		RwVideoMode mode = { 800, 600, 32, rwVIDEOMODEEXCLUSIVE };
		shimModes[shimNumModes++] = mode;
	}
	if (requestedWidth > 0 && requestedHeight > 0 && shimNumModes < 64) {
		RwBool hasRequested = false;
		for (RwInt32 i = 0; i < shimNumModes; i++)
			if (shimModes[i].width == requestedWidth && shimModes[i].height == requestedHeight)
				hasRequested = true;
		if (!hasRequested) {
			RwVideoMode mode = { requestedWidth, requestedHeight, 32, rwVIDEOMODEEXCLUSIVE };
			shimModes[shimNumModes++] = mode;
		}
	}
	shimCurrentMode = 0;
	RwBool hasRequestedMode = false;
	if (requestedWidth > 0 && requestedHeight > 0)
		for (RwInt32 i = 0; i < shimNumModes; i++)
			if (shimModes[i].width == requestedWidth && shimModes[i].height == requestedHeight) {
				shimCurrentMode = i;
				hasRequestedMode = true;
				break;
			}
	if (!hasRequestedMode)
		for (RwInt32 i = 0; i < shimNumModes; i++)
			if (shimModes[i].width == 800 && shimModes[i].height == 600 && shimModes[i].depth == 32)
				shimCurrentMode = i;
	return true;
}
RwBool RwEngineStart(void) {
	rw::d3d::isP8supported = false;
	RwBool ok = Engine::start();
	if (ok) {
		shimStarted = true;
		ApplyShimVideoMode();
	}
	if (getenv("RESLOPSA_TRACE_WINDOW")) {
		int depth = -1, stencil = -1;
		SDL_GL_GetAttribute(SDL_GL_DEPTH_SIZE, &depth);
		SDL_GL_GetAttribute(SDL_GL_STENCIL_SIZE, &stencil);
		fprintf(stderr, "GL window depth %d stencil %d version %s\n", depth, stencil,
		        glGetString ? (const char *)glGetString(GL_VERSION) : "?");
	}
	return ok;
}
RwBool RwEngineStop(void) { shimStarted = false; Engine::stop(); return true; }
RwBool RwEngineClose(void) { shimStarted = false; Engine::close(); return true; }
RwBool RwEngineTerm(void) { Engine::term(); return true; }
RwInt32 RwEngineRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor initCB, RwPluginObjectDestructor termCB);
RwInt32 RwEngineGetPluginOffset(RwUInt32 pluginID);
RwInt32 RwEngineGetNumSubSystems(void) { return Engine::getNumSubSystems(); }
RwSubSystemInfo *RwEngineGetSubSystemInfo(RwSubSystemInfo *subSystemInfo, RwInt32 subSystemIndex)
	{ return Engine::getSubSystemInfo(subSystemInfo, subSystemIndex); }
RwInt32 RwEngineGetCurrentSubSystem(void) { return Engine::getCurrentSubSystem(); }
RwBool RwEngineSetSubSystem(RwInt32 subSystemIndex) { return Engine::setSubSystem(subSystemIndex); }
RwInt32 RwEngineGetNumVideoModes(void) { return shimNumModes; }
RwVideoMode *RwEngineGetVideoModeInfo(RwVideoMode *modeinfo, RwInt32 modeIndex)
{
	if (modeIndex < 0 || modeIndex >= shimNumModes)
		return nil;
	*modeinfo = shimModes[modeIndex];
	return modeinfo;
}
RwInt32 RwEngineGetCurrentVideoMode(void) { return shimCurrentMode; }
RwBool RwEngineSetVideoMode(RwInt32 modeIndex)
{
	if (modeIndex < 0 || modeIndex >= shimNumModes)
		return false;
	const char *requested = getenv("RESLOPSA_MODE");
	int wantWidth = 0, wantHeight = 0;
	if (requested && sscanf(requested, "%dx%d", &wantWidth, &wantHeight) == 2) {
		for (RwInt32 i = 0; i < shimNumModes; i++)
			if (shimModes[i].width == wantWidth && shimModes[i].height == wantHeight) {
				modeIndex = i;
				break;
			}
	}
	shimCurrentMode = modeIndex;
	if (getenv("RESLOPSA_TRACE_WINDOW"))
		fprintf(stderr, "shim set mode: index %d requested %s\n", modeIndex, requested ? requested : "(unset)");
	ApplyShimVideoMode();
	return true;
}
RwInt32 RwEngineGetTextureMemorySize(void);
RwInt32 RwEngineGetMaxTextureSize(void);



// TODO
void RwD3D8EngineSetRefreshRate(RwUInt32 refreshRate) {}
RwBool RwD3D8DeviceSupportsDXTTexture(void) { return true; }


void RwD3D8EngineSetMultiSamplingLevels(RwUInt32 level) { Engine::setMultiSamplingLevels(level); }
RwUInt32 RwD3D8EngineGetMaxMultiSamplingLevels(void) { return Engine::getMaxMultiSamplingLevels(); }


RpMaterial *RpMaterialCreate(void) { return Material::create(); }
RwBool RpMaterialDestroy(RpMaterial *material) { material->destroy(); return true; }
//RpMaterial *RpMaterialClone(RpMaterial *material);
RpMaterial *RpMaterialSetTexture(RpMaterial *material, RwTexture *texture)
{
	material->setTexture(texture);
	if (getenv("RESLOPSA_TRACE_TEXTURES") && texture)
		fprintf(stderr, "fakerw: material %p gets texture %s\n", (void *)material, texture->name);
	return material;
}
//RpMaterial *RpMaterialAddRef(RpMaterial *material);
RwTexture *RpMaterialGetTexture(const RpMaterial *material) { return material->texture; }
RpMaterial *RpMaterialSetColor(RpMaterial *material, const RwRGBA *color) { material->color = *color; return material; }
RwRGBA *RpMaterialGetColor(const RpMaterial *material) { return (RwRGBA *)&material->color; }
RpMaterial *RpMaterialSetSurfaceProperties(RpMaterial *material, const RwSurfaceProperties *surfaceProperties);
const RwSurfaceProperties *RpMaterialGetSurfaceProperties(const RpMaterial *material) { return &material->surfaceProps; }
//RwInt32 RpMaterialRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
//RwInt32 RpMaterialRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);
//RwInt32 RpMaterialSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
//RwInt32 RpMaterialGetPluginOffset(RwUInt32 pluginID);
//RwBool RpMaterialValidatePlugins(const RpMaterial *material);
//RwUInt32 RpMaterialStreamGetSize(const RpMaterial *material);
//RpMaterial *RpMaterialStreamRead(RwStream *stream);
//const RpMaterial *RpMaterialStreamWrite(const RpMaterial *material, RwStream *stream);
//RpMaterialChunkInfo *_rpMaterialChunkInfoRead(RwStream *stream,  RpMaterialChunkInfo *materialChunkInfo, RwInt32 *bytesRead);





RwReal RpLightGetRadius(const RpLight *light) { return light->radius; }
//const RwRGBAReal *RpLightGetColor(const RpLight *light);
RpLight *RpLightSetFrame(RpLight *light, RwFrame *frame) { light->setFrame(frame); return light; }
RwFrame *RpLightGetFrame(const RpLight *light) { return light->getFrame(); }
//RpLightType RpLightGetType(const RpLight *light);
RpLight *RpLightSetFlags(RpLight *light, RwUInt32 flags) { light->setFlags(flags); return light; }
RwUInt32 RpLightGetFlags(const RpLight *light) { return ((RpLight *)light)->getFlags(); }
RpLight *RpLightCreate(RwInt32 type) { return rw::Light::create(type); }
RwBool RpLightDestroy(RpLight *light) { light->destroy(); return true; }
RpLight *RpLightSetRadius(RpLight *light, RwReal radius) { light->radius = radius; return light; }
RpLight *RpLightSetColor(RpLight *light, const RwRGBAReal *color) { light->setColor(color->red, color->green, color->blue); return light; }
//RwReal RpLightGetConeAngle(const RpLight *light);
//RpLight *RpLightSetConeAngle(RpLight * ight, RwReal angle);
//RwUInt32 RpLightStreamGetSize(const RpLight *light);
//RpLight *RpLightStreamRead(RwStream *stream);
//const RpLight *RpLightStreamWrite(const RpLight *light, RwStream *stream);
//RpLightChunkInfo *_rpLightChunkInfoRead(RwStream *stream, RpLightChunkInfo *lightChunkInfo, RwInt32 *bytesRead);
//RwInt32 RpLightRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
//RwInt32 RpLightRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);
//RwInt32 RpLightSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
//RwInt32 RpLightGetPluginOffset(RwUInt32 pluginID);
//RwBool RpLightValidatePlugins(const RpLight * light);





RpGeometry  *RpGeometryCreate(RwInt32 numVert, RwInt32 numTriangles, RwUInt32 format) { return Geometry::create(numVert, numTriangles, format); }
RwBool RpGeometryDestroy(RpGeometry *geometry) { geometry->destroy(); return true; }
RpGeometry *_rpGeometryAddRef(RpGeometry *geometry);
RpGeometry  *RpGeometryLock(RpGeometry *geometry, RwInt32 lockMode) { geometry->lock(lockMode); return geometry; }
RpGeometry  *RpGeometryUnlock(RpGeometry *geometry) { geometry->unlock(); return geometry; }
RpGeometry  *RpGeometryTransform(RpGeometry *geometry, const RwMatrix *matrix);
RpGeometry  *RpGeometryCreateSpace(RwReal radius);
RpMorphTarget  *RpMorphTargetSetBoundingSphere(RpMorphTarget *morphTarget, const RwSphere *boundingSphere) { morphTarget->boundingSphere = *boundingSphere; return morphTarget; }
RwSphere  *RpMorphTargetGetBoundingSphere(RpMorphTarget *morphTarget) { return &morphTarget->boundingSphere; }
const RpMorphTarget  *RpMorphTargetCalcBoundingSphere(const RpMorphTarget *morphTarget, RwSphere *boundingSphere) { *boundingSphere = morphTarget->calculateBoundingSphere(); return morphTarget; }
RwInt32 RpGeometryAddMorphTargets(RpGeometry *geometry, RwInt32 mtcount) { RwInt32 n = geometry->numMorphTargets; geometry->addMorphTargets(mtcount); return n; }
RwInt32 RpGeometryAddMorphTarget(RpGeometry *geometry) { return RpGeometryAddMorphTargets(geometry, 1); }
RpGeometry  *RpGeometryRemoveMorphTarget(RpGeometry *geometry, RwInt32 morphTarget);
RwInt32 RpGeometryGetNumMorphTargets(const RpGeometry *geometry);
RpMorphTarget  *RpGeometryGetMorphTarget(const RpGeometry *geometry, RwInt32 morphTarget) { return &geometry->morphTargets[morphTarget]; }
RwRGBA  *RpGeometryGetPreLightColors(const RpGeometry *geometry) { return geometry->colors; }
RwTexCoords  *RpGeometryGetVertexTexCoords(const RpGeometry *geometry, RwTextureCoordinateIndex uvIndex) {
	if(uvIndex == rwNARWTEXTURECOORDINATEINDEX)
		return nil;
	return geometry->texCoords[uvIndex-rwTEXTURECOORDINATEINDEX0];
}
RwInt32 RpGeometryGetNumTexCoordSets(const RpGeometry *geometry) { return geometry->numTexCoordSets; }
RwInt32 RpGeometryGetNumVertices (const RpGeometry *geometry) { return geometry->numVertices; }
RwV3d  *RpMorphTargetGetVertices(const RpMorphTarget *morphTarget) { return morphTarget->vertices; }
RwV3d  *RpMorphTargetGetVertexNormals(const RpMorphTarget *morphTarget) { return morphTarget->normals; }
RpTriangle  *RpGeometryGetTriangles(const RpGeometry *geometry) { return geometry->triangles; }
RwInt32 RpGeometryGetNumTriangles(const RpGeometry *geometry) { return geometry->numTriangles; }
RpMaterial  *RpGeometryGetMaterial(const RpGeometry *geometry, RwInt32 matNum) { return geometry->matList.materials[matNum]; }
const RpGeometry  *RpGeometryTriangleSetVertexIndices(const RpGeometry *geometry, RpTriangle *triangle, RwUInt16 vert1, RwUInt16 vert2, RwUInt16 vert3)
	{ triangle->v[0] = vert1; triangle->v[1] = vert2; triangle->v[2] = vert3; return geometry; }
RpGeometry  *RpGeometryTriangleSetMaterial(RpGeometry *geometry, RpTriangle *triangle, RpMaterial *material) {
	int id = geometry->matList.findIndex(material);
	if(id < 0)
		id = geometry->matList.appendMaterial(material);
	if(id < 0)
		return nil;
	triangle->matId = id;
	return geometry;
}
const RpGeometry  *RpGeometryTriangleGetVertexIndices(const RpGeometry *geometry, const RpTriangle *triangle, RwUInt16 *vert1, RwUInt16 *vert2, RwUInt16 *vert3);
RpMaterial   *RpGeometryTriangleGetMaterial(const RpGeometry *geometry, const RpTriangle *triangle);
RwInt32 RpGeometryGetNumMaterials(const RpGeometry *geometry);
RpGeometry  *RpGeometryForAllMaterials(RpGeometry *geometry, RpMaterialCallBack fpCallBack, void *pData) {
	int i;
	for(i = 0; i < geometry->matList.numMaterials; i++)
		if(fpCallBack(geometry->matList.materials[i], pData) == nil)
			break;
	return geometry;
}
//const RpGeometry  *RpGeometryForAllMeshes(const RpGeometry *geometry, RpMeshCallBack fpCallBack, void *pData);
RwInt32 RpGeometryRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwInt32 RpGeometryRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);
RwInt32 RpGeometrySetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
RwInt32 RpGeometryGetPluginOffset(RwUInt32 pluginID);
RwBool RpGeometryValidatePlugins(const RpGeometry *geometry);
RwUInt32 RpGeometryStreamGetSize(const RpGeometry *geometry);
const RpGeometry  *RpGeometryStreamWrite(const RpGeometry *geometry, RwStream *stream);
RpGeometry  *RpGeometryStreamRead(RwStream *stream) { return Geometry::streamRead(stream); }
//RpGeometryChunkInfo *_rpGeometryChunkInfoRead(RwStream *stream, RpGeometryChunkInfo *geometryChunkInfo, RwInt32 *bytesRead);
RwUInt32 RpGeometryGetFlags(const RpGeometry *geometry) { return geometry->flags; }
RpGeometry  *RpGeometrySetFlags(RpGeometry *geometry, RwUInt32 flags) { geometry->flags = flags; return geometry; }
const RwSurfaceProperties *_rpGeometryGetSurfaceProperties(const RpGeometry *geometry);
RpGeometry *_rpGeometrySetSurfaceProperties(RpGeometry *geometry, const RwSurfaceProperties *surfaceProperties);





RwFrame *RpClumpGetFrame(const RpClump * clump) { return clump->getFrame(); }
RpClump *RpClumpSetFrame(RpClump * clump, RwFrame * frame) { clump->setFrame(frame); return clump; }
RpClump *RpClumpForAllAtomics(RpClump * clump, RpAtomicCallBack callback, void *pData) {
	FORLIST(lnk, clump->atomics)
		if(callback(Atomic::fromClump(lnk), pData) == nil)
			break;
	return clump;
}
RpClump *RpClumpForAllLights(RpClump * clump, RpLightCallBack callback, void *pData);
RpClump *RpClumpForAllCameras(RpClump * clump, RwCameraCallBack callback, void *pData);
//RpClump *RpClumpCreateSpace(const RwV3d * position, RwReal radius);
RpClump *RpClumpRender(RpClump * clump) { clump->render(); return clump; }
RpClump *RpClumpRemoveAtomic(RpClump * clump, RpAtomic * atomic) { clump->removeAtomic(atomic); return clump; }
RpClump *RpClumpAddAtomic(RpClump * clump, RpAtomic * atomic) { clump->addAtomic(atomic); return clump; }
//RpClump *RpClumpRemoveLight(RpClump * clump, RpLight * light);
//RpClump *RpClumpAddLight(RpClump * clump, RpLight * light);
//RpClump *RpClumpRemoveCamera(RpClump * clump, RwCamera * camera);
//RpClump *RpClumpAddCamera(RpClump * clump, RwCamera * camera);
RwBool RpClumpDestroy(RpClump * clump) { clump->destroy(); return true; }
RpClump *RpClumpCreate(void) { return rw::Clump::create(); }
RpClump *RpClumpClone(RpClump * clump) { return clump->clone(); }
//RpClump *RpClumpSetCallBack(RpClump * clump, RpClumpCallBack callback);
//RpClumpCallBack RpClumpGetCallBack(const RpClump * clump);
RwInt32 RpClumpGetNumAtomics(RpClump * clump) { return clump->countAtomics(); }
//RwInt32 RpClumpGetNumLights(RpClump * clump);
//RwInt32 RpClumpGetNumCameras(RpClump * clump);
RpClump *RpClumpStreamRead(RwStream * stream) { return rw::Clump::streamRead(stream); }
//RpClump *RpClumpStreamWrite(RpClump * clump, RwStream * stream);
RwInt32 RpClumpRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
	{ return Clump::registerPlugin(size, pluginID, constructCB, destructCB, (CopyConstructor)copyCB); }
RwInt32 RpClumpRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack  readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
	{ return Clump::registerPluginStream(pluginID, readCB, (StreamWrite)writeCB, (StreamGetSize)getSizeCB); }
//RwInt32 RpClumpSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
//RwInt32 RpClumpGetPluginOffset(RwUInt32 pluginID);
//RwBool RpClumpValidatePlugins(const RpClump * clump);



RpAtomic *RpAtomicCreate(void) { return rw::Atomic::create(); }
RwBool RpAtomicDestroy(RpAtomic * atomic) { atomic->destroy(); return true; }
RpAtomic *RpAtomicClone(RpAtomic * atomic) { return atomic->clone(); }
RpAtomic *RpAtomicSetFrame(RpAtomic * atomic, RwFrame * frame) { atomic->setFrame(frame); return atomic; }
RpAtomic *RpAtomicSetGeometry(RpAtomic * atomic, RpGeometry * geometry, RwUInt32 flags) { atomic->setGeometry(geometry, flags); return atomic; }

RwFrame *RpAtomicGetFrame(const RpAtomic * atomic) { return atomic->getFrame(); }
RwSphere *RpAtomicGetBoundingSphere(RpAtomic * atomic) { return &atomic->boundingSphere; }
static void TraceAtomic(RpAtomic *atomic)
{
	RpGeometry *geometry = atomic->geometry;
	if (!geometry)
		return;
	fprintf(stderr, "atomic %p verts %d tris %d uvSets %d flags 0x%x mats %d\n",
	        (void *)atomic, geometry->numVertices, geometry->numTriangles, geometry->numTexCoordSets,
	        geometry->flags, geometry->matList.numMaterials);
	if (geometry->texCoords[0] && geometry->numVertices) {
		uint32 hash = 2166136261u;
		const uint8 *p = (const uint8 *)geometry->texCoords[0];
		for (int i = 0; i < geometry->numVertices * 8; i++)
			hash = (hash ^ p[i]) * 16777619u;
		fprintf(stderr, "  uv0 hash %08x first %.4f,%.4f %.4f,%.4f\n", hash,
		        geometry->texCoords[0][0].u, geometry->texCoords[0][0].v,
		        geometry->numVertices > 1 ? geometry->texCoords[0][1].u : 0.0f,
		        geometry->numVertices > 1 ? geometry->texCoords[0][1].v : 0.0f);
	}
	Skin *skin = Skin::get(geometry);
	HAnimHierarchy *hierarchy = Skin::getHierarchy(atomic);
	if (skin || hierarchy)
		fprintf(stderr, "  skin bones %d used %d weights %d hierarchy %d\n",
		        skin ? skin->numBones : -1, skin ? skin->numUsedBones : -1, skin ? skin->numWeights : -1,
		        hierarchy ? hierarchy->numNodes : -1);
	const char *dump = getenv("RESLOPSA_DUMP_TEX");
	for (int i = 0; i < geometry->matList.numMaterials; i++) {
		RpMaterial *material = geometry->matList.materials[i];
		RwTexture *texture = material ? material->texture : nil;
		fprintf(stderr, "  mat %d color %d,%d,%d,%d tex %s raster %p %dx%d fmt 0x%x depth %d dict %p\n", i,
		        material ? material->color.red : -1, material ? material->color.green : -1,
		        material ? material->color.blue : -1, material ? material->color.alpha : -1,
		        texture ? texture->name : "(none)", texture ? (void *)texture->raster : nil,
		        texture && texture->raster ? texture->raster->width : 0,
		        texture && texture->raster ? texture->raster->height : 0,
		        texture && texture->raster ? texture->raster->format : 0,
		        texture && texture->raster ? texture->raster->depth : 0,
		        texture ? (void *)texture->dict : nil);
		if (dump && texture)
			DumpTexture(texture, dump, "atomic_");
	}
}

RpAtomic *RpAtomicRender(RpAtomic * atomic)
{
	if (getenv("RESLOPSA_TRACE_ATOMIC") && tracedAtomics.insert(atomic).second)
		TraceAtomic(atomic);
	atomic->render();
	return atomic;
}
RpClump *RpAtomicGetClump(const RpAtomic * atomic) { return atomic->clump; }
//RpInterpolator *RpAtomicGetInterpolator(RpAtomic * atomic);
RpGeometry *RpAtomicGetGeometry(const RpAtomic * atomic) { return atomic->geometry; }
// WARNING: illegal cast
void RpAtomicSetRenderCallBack(RpAtomic * atomic, RpAtomicCallBackRender callback) { atomic->setRenderCB((Atomic::RenderCB)callback); }
RpAtomicCallBackRender RpAtomicGetRenderCallBack(const RpAtomic * atomic) { return (RpAtomicCallBackRender)atomic->renderCB; }
//RwBool RpAtomicInstance(RpAtomic *atomic);
//RwUInt32 RpAtomicStreamGetSize(RpAtomic * atomic);
//RpAtomic *RpAtomicStreamRead(RwStream * stream);
//RpAtomic *RpAtomicStreamWrite(RpAtomic * atomic, RwStream * stream);
RwInt32 RpAtomicRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
	{ return Atomic::registerPlugin(size, pluginID, constructCB, destructCB, (CopyConstructor)copyCB); }
//RwInt32 RpAtomicRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);
//RwInt32 RpAtomicSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
//RwInt32 RpAtomicSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB);
//RwInt32 RpAtomicGetPluginOffset(RwUInt32 pluginID);
//RwBool RpAtomicValidatePlugins(const RpAtomic * atomic);

RpAtomic *AtomicDefaultRenderCallBack(RpAtomic * atomic) {
	if (!engine->currentWorld && atomic->geometry)
	{
		static bool logged;
		if (!logged)
		{
			logged = true;
			if (getenv("RESLOPSA_TRACE_STENCIL"))
				fprintf(stderr, "AtomicDefaultRenderCallBack: no current world, stripping LIGHT flag\n");
		}
		uint32 oldFlags = atomic->geometry->flags;
		atomic->geometry->flags = oldFlags & ~Geometry::LIGHT;
		Atomic::defaultRenderCB(atomic);
		atomic->geometry->flags = oldFlags;
		return atomic;
	}
	Atomic::defaultRenderCB(atomic);
	return atomic;
}


// TODO: this is extremely simplified
RpWorld     *RpWorldCreate(RwBBox * boundingBox) { return World::create(); }
RwBool       RpWorldDestroy(RpWorld * world) { world->destroy(); return true; }

RwBool       RpWorldPluginAttach(void) {
	registerMeshPlugin();
	registerNativeDataPlugin();
	registerAtomicRightsPlugin();
	registerMaterialRightsPlugin();

	// not sure if this goes here
	rw::xbox::registerVertexFormatPlugin();
	return true;
}

RpWorld *RpWorldRemoveCamera(RpWorld *world, RwCamera *camera) { world->removeCamera(camera); return world; }
RpWorld *RpWorldAddCamera(RpWorld *world, RwCamera *camera) { world->addCamera(camera); return world; }
RpWorld *RwCameraGetWorld(const RwCamera *camera);
RpWorld *RpWorldRemoveAtomic(RpWorld *world, RpAtomic *atomic);
RpWorld *RpWorldAddAtomic(RpWorld *world, RpAtomic *atomic);
RpWorld *RpAtomicGetWorld(const RpAtomic *atomic);
RpWorld *RpWorldAddClump(RpWorld *world, RpClump *clump);
RpWorld *RpWorldRemoveClump(RpWorld *world, RpClump *clump);
RpWorld *RpClumpGetWorld(const RpClump *clump);
RpWorld *RpWorldAddLight(RpWorld *world, RpLight *light) { world->addLight(light); return world; }
RpWorld *RpWorldRemoveLight(RpWorld *world, RpLight *light) { world->removeLight(light); return world; }
RpWorld *RpLightGetWorld(const RpLight *light);
RwCamera *RwCameraForAllClumpsInFrustum(RwCamera *camera, void *data);
RwCamera *RwCameraForAllClumpsNotInFrustum(RwCamera *camera, RwInt32 numClumps, void *data);




RwBool RpMatFXPluginAttach( void ) { registerMatFXPlugin(); return true; }
RpAtomic *RpMatFXAtomicEnableEffects( RpAtomic *atomic ) { MatFX::enableEffects(atomic); return atomic; }
RpMatFXMaterialFlags RpMatFXMaterialGetEffects( const RpMaterial *material ){ return (RpMatFXMaterialFlags)MatFX::getEffects(material); }
RpMaterial *RpMatFXMaterialSetEffects( RpMaterial *material, RpMatFXMaterialFlags flags ) { MatFX::setEffects(material, (uint32)flags); return material; }
RwTexture *RpMatFXMaterialGetEnvMapTexture( const RpMaterial *material ) { MatFX *mfx = MatFX::get(material); return mfx ? mfx->getEnvTexture() : nil; }
RpMaterial *RpMatFXMaterialSetupEnvMap( RpMaterial *material, RwTexture *texture, RwFrame *frame, RwBool useFrameBufferAlpha, RwReal coef ) {
	MatFX *mfx = MatFX::get(material);
	mfx->setEnvTexture(texture);
	mfx->setEnvFrame(frame);
	mfx->setEnvCoefficient(coef);
	return material;
}
RpMaterial *RpMatFXMaterialSetEnvMapFrame( RpMaterial *material, RwFrame *frame )
{
	MatFX *mfx = MatFX::get(material);
	mfx->setEnvFrame(frame);
	return material;
}
RpMaterial *RpMatFXMaterialSetEnvMapFrameBufferAlpha( RpMaterial *material, RwBool useFrameBufferAlpha )
{
	MatFX *mfx = MatFX::get(material);
	mfx->setEnvFBAlpha(useFrameBufferAlpha);
	return material;
}
RpMaterial *RpMatFXMaterialSetEnvMapCoefficient( RpMaterial *material, RwReal coef )
{
	MatFX *mfx = MatFX::get(material);
	mfx->setEnvCoefficient(coef);
	return material;
}
RwReal RpMatFXMaterialGetEnvMapCoefficient( const RpMaterial *material )
{
	MatFX *mfx = MatFX::get(material);
	return mfx->getEnvCoefficient();
}



RwBool RpHAnimPluginAttach(void) {
	registerHAnimPlugin();
	return true;
}

RwInt32 RpHAnimFrameGetID(RwFrame *frame) { return HAnimData::get(frame)->id; }

RwInt32 RpHAnimIDGetIndex(RpHAnimHierarchy *hierarchy, RwInt32 ID) { return hierarchy->getIndex(ID); }

RwBool RpHAnimFrameSetHierarchy(RwFrame *frame, RpHAnimHierarchy *hierarchy) { HAnimData::get(frame)->hierarchy = hierarchy; return true; }
RpHAnimHierarchy *RpHAnimFrameGetHierarchy(RwFrame *frame) { return HAnimHierarchy::get(frame); }

RpHAnimHierarchy *RpHAnimHierarchySetFlags(RpHAnimHierarchy *hierarchy, RpHAnimHierarchyFlag flags) { hierarchy->flags = flags; return hierarchy; }

RwBool RpHAnimHierarchySetCurrentAnim(RpHAnimHierarchy *hierarchy, RpHAnimAnimation *anim) { hierarchy->interpolator->setCurrentAnim(anim); return true; }
RwBool RpHAnimHierarchyAddAnimTime(RpHAnimHierarchy *hierarchy, RwReal time) { hierarchy->interpolator->addTime(time); return true; }

RwMatrix *RpHAnimHierarchyGetMatrixArray(RpHAnimHierarchy *hierarchy) { return hierarchy->matrices; }
RwBool RpHAnimHierarchyUpdateMatrices(RpHAnimHierarchy *hierarchy) { hierarchy->updateMatrices(); return true; }

RpHAnimAnimation *RpHAnimAnimationCreate(RwInt32 typeID, RwInt32 numFrames, RwInt32 flags, RwReal duration)
	{ return Animation::create(AnimInterpolatorInfo::find(typeID), numFrames, flags, duration); }
RpHAnimAnimation  *RpHAnimAnimationDestroy(RpHAnimAnimation *animation) { animation->destroy(); return animation; }
RpHAnimAnimation  *RpHAnimAnimationStreamRead(RwStream *stream) { return Animation::streamRead(stream); }






RwBool RpSkinPluginAttach(void) {
	registerSkinPlugin();
	return true;
}

RwUInt32 RpSkinGetNumBones( RpSkin *skin ) { return skin->numBones; }
const RwMatrixWeights *RpSkinGetVertexBoneWeights( RpSkin *skin ) { return (RwMatrixWeights*)skin->weights; }
const RwUInt32 *RpSkinGetVertexBoneIndices( RpSkin *skin ) { return (RwUInt32*)skin->indices; }
const RwMatrix *RpSkinGetSkinToBoneMatrices( RpSkin *skin ) { return (const RwMatrix*)skin->inverseMatrices; }

RpSkin *RpSkinGeometryGetSkin( RpGeometry *geometry ) { return Skin::get(geometry); }

RpAtomic *RpSkinAtomicSetHAnimHierarchy( RpAtomic *atomic, RpHAnimHierarchy *hierarchy )
{
	Skin::setHierarchy(atomic, hierarchy);
	if (getenv("RESLOPSA_TRACE_ATOMIC") && hierarchy) {
		Skin *skin = atomic->geometry ? Skin::get(atomic->geometry) : nil;
		fprintf(stderr, "fakerw: skin hierarchy bones %d nodes %d\n", skin ? skin->numBones : -1, hierarchy->numNodes);
	}
	return atomic;
}
RpHAnimHierarchy *RpSkinAtomicGetHAnimHierarchy( const RpAtomic *atomic ) { return Skin::getHierarchy(atomic); }

RwImage *
RtBMPImageWrite(RwImage *image, const RwChar *imageName)
{
	rw::writeBMP(image, imageName);
	return image;
}
RwImage *
RtBMPImageRead(const RwChar *imageName)
{
	return rw::readBMP(imageName);
}


RwImage *
RtPNGImageWrite(RwImage *image, const RwChar *imageName)
{
	rw::writePNG(image, imageName);
	return image;
}
RwImage *
RtPNGImageRead(const RwChar *imageName)
{
	return rw::readPNG(imageName);
}

#include "rtquat.h"

RtQuat *RtQuatRotate(RtQuat * quat, const RwV3d * axis, RwReal angle, RwOpCombineType combineOp) { return (RtQuat*)((rw::Quat*)quat)->rotate(axis, angle/180.0f*3.14159f, (CombineOp)combineOp); }
void RtQuatConvertToMatrix(const RtQuat * const qpQuat, RwMatrix * const mpMatrix) { mpMatrix->rotate(*(rw::Quat*)qpQuat, COMBINEREPLACE); }


#include "rtcharse.h"

RwBool       RtCharsetOpen(void) { return Charset::open(); }
void         RtCharsetClose(void) { return Charset::close(); }
RtCharset   *RtCharsetPrint(RtCharset * charSet, const RwChar * string, RwInt32 x, RwInt32 y) { charSet->print(string, x, y, true); return charSet; }
RtCharset   *RtCharsetPrintBuffered(RtCharset * charSet, const RwChar * string, RwInt32 x, RwInt32 y, RwBool hideSpaces) { charSet->printBuffered(string, x, y, hideSpaces); return charSet; }
RwBool       RtCharsetBufferFlush(void) { Charset::flushBuffer(); return true; }
RtCharset   *RtCharsetSetColors(RtCharset * charSet, const RwRGBA * foreGround, const RwRGBA * backGround) { return charSet->setColors(foreGround, backGround); }
RtCharset   *RtCharsetGetDesc(RtCharset * charset, RtCharsetDesc * desc) { *desc = charset->desc; return charset; }
RtCharset   *RtCharsetCreate(const RwRGBA * foreGround, const RwRGBA * backGround) { return Charset::create(foreGround, backGround); }
RwBool       RtCharsetDestroy(RtCharset * charSet) { charSet->destroy(); return true; }



#include <rpanisot.h>

RwInt8      RpAnisotGetMaxSupportedMaxAnisotropy(void) { return rw::getMaxSupportedMaxAnisotropy(); }
RwTexture    *RpAnisotTextureSetMaxAnisotropy(RwTexture *tex, RwInt8 val) { tex->setMaxAnisotropy(val); return tex; }
RwInt8       RpAnisotTextureGetMaxAnisotropy(RwTexture *tex) { return tex->getMaxAnisotropy(); }
RwBool       RpAnisotPluginAttach(void) { rw::registerAnisotropyPlugin(); return true; }


static void *rwFileOpen(const RwChar *name, const RwChar *mode) { return fopen(name, mode); }
static RwInt32 rwFileClose(void *file) { return fclose((FILE *)file); }
static RwUInt32 rwFileRead(void *data, RwUInt32 size, RwUInt32 count, void *file)
	{ return fread(data, size, count, (FILE *)file); }
static RwUInt32 rwFileWrite(const void *data, RwUInt32 size, RwUInt32 count, void *file)
	{ return fwrite(data, size, count, (FILE *)file); }
static RwInt32 rwFileSeek(void *file, RwInt32 offset, RwInt32 whence) { return fseek((FILE *)file, offset, whence); }
static RwInt32 rwFileTell(void *file) { return (RwInt32)ftell((FILE *)file); }
static RwInt32 rwFileEof(void *file) { return feof((FILE *)file); }
static RwChar *rwFileGets(RwChar *line, RwInt32 count, void *file) { return fgets(line, count, (FILE *)file); }
static RwInt32 rwFilePuts(const RwChar *line, void *file) { return fputs(line, (FILE *)file); }

static RwFileFunctions fileFunctions =
{
	rwFileOpen, rwFileClose, rwFileRead, rwFileWrite, rwFileSeek, rwFileTell, rwFileEof, rwFileGets, rwFilePuts
};

RwFileFunctions *RwOsGetFileInterface(void) { return &fileFunctions; }

RwReal RwV3dNormalize(RwV3d *out, const RwV3d *in)
{
	RwReal len = length(*(const V3d *)in);
	*(V3d *)out = normalize(*(const V3d *)in);
	return len;
}

void RwV3dCrossProduct(RwV3d *out, const RwV3d *ina, const RwV3d *inb)
{
	*(V3d *)out = cross(*(const V3d *)ina, *(const V3d *)inb);
}

RwV3d *RwV3dTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
	V3d::transformVectors((V3d *)vectorsOut, (const V3d *)vectorsIn, numPoints, matrix);
	return vectorsOut;
}

RwMatrix *RwMatrixMultiply(RwMatrix *matrixOut, const RwMatrix *matrixIn1, const RwMatrix *matrixIn2)
{
	Matrix::mult(matrixOut, matrixIn1, matrixIn2);
	return matrixOut;
}

RwInt32 RwRasterGetFormat(const RwRaster *raster) { return raster->format; }

static int32 D3DPitch(int32 width, int32 bpp) { return (width * bpp + 3) & ~3; }

static bool RasterLockFormat(const RwRaster *raster, int32 &format, int32 &bpp)
{
	if (raster->platform != rw::PLATFORM_GL3)
		return false;
	if (raster->type != Raster::TEXTURE && raster->type != Raster::CAMERATEXTURE && raster->type != Raster::NORMAL)
		return false;
	using namespace rw::gl3;
	if (GETGL3RASTEREXT((RwRaster *)raster)->isCompressed)
		return false;
	if (raster->format & (Raster::PAL4 | Raster::PAL8))
		return false;
	format = raster->format & 0xF00;
	if (format == Raster::C8888)
		bpp = 4;
	else if (format == Raster::C888)
		bpp = 3;
	else if (format == Raster::C1555)
		bpp = 2;
	else
		return false;
	return true;
}

static uint16 SwapR5G5B5A1(uint16 v)
{
	return (uint16)((v & 0x8000) | ((v & 0x001F) << 10) | (v & 0x03E0) | ((v >> 10) & 0x001F));
}

static void PixelsToD3D(uint8 *dst, const uint8 *src, int32 format)
{
	if (format == Raster::C1555) {
		uint16 v;
		memcpy(&v, src, 2);
		v = SwapR5G5B5A1(v);
		memcpy(dst, &v, 2);
	} else {
		dst[0] = src[2];
		dst[1] = src[1];
		dst[2] = src[0];
		if (format == Raster::C8888)
			dst[3] = src[3];
	}
}

static void PixelsFromD3D(uint8 *dst, const uint8 *src, int32 format)
{
	PixelsToD3D(dst, src, format);
}

RwInt32 RwRasterGetStride(const RwRaster *raster)
{
	std::map<RwRaster *, RasterLockState>::const_iterator it = rasterLocks.find((RwRaster *)raster);
	if (it != rasterLocks.end())
		return it->second.stride;
	int32 format, bpp;
	if (raster->stride && RasterLockFormat(raster, format, bpp))
		return D3DPitch(raster->width, bpp);
	return raster->stride;
}

RwUInt8 *RwRasterLock(RwRaster *raster, RwUInt8 level, RwInt32 lockMode)
{
	int32 format, bpp;
	if (level == 0 && RasterLockFormat(raster, format, bpp)) {
		std::map<RwRaster *, RasterLockState>::iterator it = rasterLocks.find(raster);
		if (it != rasterLocks.end()) {
			it->second.lockMode |= lockMode;
			return it->second.staging;
		}
		RasterLockState state;
		state.level = 0;
		state.lockMode = lockMode;
		state.width = raster->width;
		state.height = raster->height;
		state.bpp = bpp;
		state.format = format;
		state.stride = D3DPitch(state.width, bpp);
		state.staging = (uint8 *)rwMalloc(state.stride * state.height, MEMDUR_EVENT);
		if (!state.staging)
			return nil;
		if ((lockMode & rwRASTERLOCKREAD) || !(lockMode & rwRASTERLOCKNOFETCH)) {
			uint8 *pixels = raster->lock(0, Raster::LOCKREAD);
			if (pixels) {
				int32 srcStride = raster->stride;
				for (int32 y = 0; y < state.height; y++)
					for (int32 x = 0; x < state.width; x++)
						PixelsToD3D(state.staging + y * state.stride + x * state.bpp,
						            pixels + (state.height - 1 - y) * srcStride + x * state.bpp, format);
				raster->unlock(0);
			}
		}
		rasterLocks[raster] = state;
		if (getenv("RESLOPSA_TRACE_RASTERS"))
			fprintf(stderr, "raster lock: %p %dx%d depth %d format 0x%x mode %d stride %d d3d\n", (void *)raster,
			        state.width, state.height, raster->depth, raster->format, lockMode, state.stride);
		return state.staging;
	}
	int flags = 0;
	if (lockMode & rwRASTERLOCKREAD)
		flags |= Raster::LOCKREAD;
	if (lockMode & rwRASTERLOCKWRITE)
		flags |= Raster::LOCKWRITE;
	if (lockMode & rwRASTERLOCKNOFETCH)
		flags |= Raster::LOCKNOFETCH;
	RwUInt8 *pixels = raster->lock(level, flags);
	if (getenv("RESLOPSA_TRACE_RASTERS"))
		fprintf(stderr, "raster lock: %p %dx%d depth %d format 0x%x mode %d stride %d raw\n", (void *)raster,
		        raster->width, raster->height, raster->depth, raster->format, lockMode, raster->stride);
	return pixels;
}

RwRaster *RwRasterUnlock(RwRaster *raster)
{
	std::map<RwRaster *, RasterLockState>::iterator it = rasterLocks.find(raster);
	if (it == rasterLocks.end()) {
		raster->unlock(0);
		return raster;
	}
	RasterLockState state = it->second;
	rasterLocks.erase(it);
	if (state.lockMode & rwRASTERLOCKWRITE) {
		uint8 *pixels = raster->lock(0, Raster::LOCKWRITE | Raster::LOCKNOFETCH);
		if (pixels) {
			int32 dstStride = raster->stride;
			for (int32 y = 0; y < state.height; y++)
				for (int32 x = 0; x < state.width; x++)
					PixelsFromD3D(pixels + (state.height - 1 - y) * dstStride + x * state.bpp,
					              state.staging + y * state.stride + x * state.bpp, state.format);
			raster->unlock(0);
		}
	}
	rwFree(state.staging);
	return raster;
}
RwUInt8 *RwRasterLockPalette(RwRaster *raster, RwInt32 lockMode) { return raster->lockPalette(lockMode); }
RwRaster *RwRasterUnlockPalette(RwRaster *raster) { raster->unlockPalette(); return raster; }

RwImage *RwImageSetFromRaster(RwImage *image, RwRaster *raster)
{
	Image *converted = raster->toImage();
	if (converted == nil)
		return nil;
	image->width = converted->width;
	image->height = converted->height;
	image->depth = converted->depth;
	image->bpp = converted->bpp;
	image->stride = converted->stride;
	image->allocate();
	if (image->pixels && converted->pixels)
		memcpy(image->pixels, converted->pixels, converted->stride * converted->height);
	converted->destroy();
	return image;
}

RwImage *RwImageMakeMask(RwImage *image) { image->makeMask(); return image; }

RwUInt32 RwRGBAToPixel(RwRGBA *rgbIn, RwInt32 rasterFormat)
{
	RwUInt32 r = rgbIn->red, g = rgbIn->green, b = rgbIn->blue, a = rgbIn->alpha;
	switch (rasterFormat & 0xF00) {
	case Raster::C1555: return ((a >> 7) << 15) | ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3);
	case Raster::C565: return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
	case Raster::C4444: return ((a >> 4) << 12) | ((r >> 4) << 8) | ((g >> 4) << 4) | (b >> 4);
	case Raster::C8888: return (a << 24) | (r << 16) | (g << 8) | b;
	case Raster::C888: return (r << 16) | (g << 8) | b;
	case Raster::C555: return ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3);
	case Raster::LUM8: return (r + g + b) / 3;
	default: return (a << 24) | (r << 16) | (g << 8) | b;
	}
}

RwBool RwIm3DRenderPrimitive(RwPrimitiveType primType)
{
	im3d::RenderPrimitive((PrimitiveType)primType);
	return true;
}

RwTextureFilterMode RwTextureGetFilterMode(const RwTexture *texture)
{
	return (RwTextureFilterMode)((Texture *)texture)->getFilter();
}

RwTexture *RwTexDictionaryRemoveTexture(RwTexture *texture)
{
	if (texture->dict)
		texture->dict->remove(texture);
	return texture;
}

RwInt32 RpMaterialRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                 RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
	return Material::registerPlugin(size, pluginID, constructCB, destructCB, (CopyConstructor)copyCB);
}

RwInt32 RpMaterialRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                       RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
	return Material::registerPluginStream(pluginID, readCB, (StreamWrite)writeCB, (StreamGetSize)getSizeCB);
}

RwInt32 RpMaterialGetPluginOffset(RwUInt32 pluginID)
{
	return Material::getPluginOffset(pluginID);
}

RwInt32 RpGeometryRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                 RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
	return Geometry::registerPlugin(size, pluginID, constructCB, destructCB, (CopyConstructor)copyCB);
}

RwInt32 RpGeometryRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                       RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
	return Geometry::registerPluginStream(pluginID, readCB, (StreamWrite)writeCB, (StreamGetSize)getSizeCB);
}

RwInt32 RpAtomicRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                     RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
	return Atomic::registerPluginStream(pluginID, readCB, (StreamWrite)writeCB, (StreamGetSize)getSizeCB);
}

RwInt32 RwTexDictionaryRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                      RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
	return TexDictionary::registerPlugin(size, pluginID, constructCB, destructCB, (CopyConstructor)copyCB);
}

RwInt32 RpGeometryGetNumMaterials(const RpGeometry *geometry) { return geometry->matList.numMaterials; }
RpMaterial *RpGeometryTriangleGetMaterial(const RpGeometry *geometry, const RpTriangle *triangle)
	{ return geometry->matList.materials[triangle->matId]; }
RpGeometry *_rpGeometryAddRef(RpGeometry *geometry) { geometry->addRef(); return geometry; }
RwBool RpAtomicInstance(RpAtomic *atomic) { atomic->instance(); return true; }
RpClump *RpClumpStreamWrite(RpClump *clump, RwStream *stream) { clump->streamWrite((Stream *)stream); return clump; }
RpMaterial *RpMaterialSetSurfaceProperties(RpMaterial *material, const RwSurfaceProperties *surfaceProperties)
	{ material->surfaceProps = *surfaceProperties; return material; }
RwBool RpMatFXAtomicQueryEffects(RpAtomic *atomic) { (void)atomic; return false; }
RwFrame *_rwFrameCloneAndLinkClones(RwFrame *root) { return root->cloneAndLink(); }
