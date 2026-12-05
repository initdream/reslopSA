#include <rwcore.h>
#include <rwplcore.h>
#include <rpworld.h>
#include <rpskin.h>
#include <rphanim.h>
#include <rpmatfx.h>
#include <rpanisot.h>
#include <rtquat.h>
#include <rtbmp.h>
#include <rtpng.h>
#include <rtcharse.h>

static RwFrame *shimFrame;
static RwStream *shimStream;
static RwCamera *shimCamera;
static RwRaster *shimRaster;
static RwTexture *shimTexture;
static RwTexDictionary *shimTexDictionary;
static RwImage *shimImage;
static RwMatrix *shimMatrix;
static RwV3d shimV3d;
static RwRGBA shimRGBA;
static RpWorld *shimWorld;
static RpGeometry *shimGeometry;
static RpAtomic *shimAtomic;
static RpClump *shimClump;
static RpMaterial *shimMaterial;
static RpLight *shimLight;
static RpSkin *shimSkin;
static RpHAnimHierarchy *shimHierarchy;
static RpHAnimAnimation *shimAnimation;
static RpMatFXMaterialFlags shimMatFXFlags;
static RtQuat shimQuat;

void fakerw_headers_probe(void)
{
	shimFrame = RwFrameCreate();
	shimCamera = RwCameraCreate();
	shimTexture = RwTextureCreate(shimRaster);
	shimTexDictionary = RwTexDictionaryCreate();
	shimStream = RwStreamOpen(rwSTREAMMEMORY, rwSTREAMREAD, nil);
	shimMatrix = RwFrameGetMatrix(shimFrame);
	shimGeometry = RpGeometryCreate(1, 1, 0);
	shimAtomic = RpAtomicCreate();
	shimClump = RpClumpCreate();
	shimWorld = RpWorldCreate(nil);
	shimMaterial = RpMaterialCreate();
	shimLight = RpLightCreate(rpLIGHTDIRECTIONAL);
	shimImage = RwImageCreate(1, 1, 32);
	shimQuat.imag.x = shimV3d.x;
	shimRGBA.alpha = 1;
	shimMatFXFlags = rpMATFXEFFECTENVMAP;
	(void)shimHierarchy;
	(void)shimAnimation;
	(void)shimSkin;
}
