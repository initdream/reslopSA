#include <rwcore.h>
#include <rpworld.h>

#ifdef PLATFORM_LINUX
#include <d3d9.h>
#endif

using namespace rw;

static rwD3D9DeviceRestoreCallBack restoreCallback;
static RwUInt8 capsStorage[1024];

rwD3D9DeviceRestoreCallBack _rwD3D9DeviceGetRestoreCallback(void)
{
	return restoreCallback;
}

void _rwD3D9DeviceSetRestoreCallback(rwD3D9DeviceRestoreCallBack callback)
{
	restoreCallback = callback;
}

RwBool RwD3D9ChangeMultiSamplingLevels(RwUInt32 level)
{
	return Engine::setMultiSamplingLevels(level);
}

RwBool RwD3D9ChangeVideoMode(RwInt32 mode)
{
	(void)mode;
	return true;
}

RwBool RwD3D9DeviceSupportsDXTTexture(void)
{
	return true;
}

void *RwD3D9GetCaps(void)
{
	return capsStorage;
}

RwUInt32 RwD3D9EngineGetMaxMultiSamplingLevels(void)
{
	return Engine::getMaxMultiSamplingLevels();
}

void RwD3D9EngineSetMultiSamplingLevels(RwUInt32 level)
{
	Engine::setMultiSamplingLevels(level);
}

void RwD3D9EngineSetRefreshRate(RwUInt32 rate)
{
	(void)rate;
}

void RwD3D9SetStencilClear(RwUInt32 value)
{
	(void)value;
}

#ifdef PLATFORM_LINUX
struct FakeD3D9Device : IDirect3DDevice9
{
	D3DGAMMARAMP ramp;

	void STDMETHODCALLTYPE SetGammaRamp(UINT, DWORD, const D3DGAMMARAMP *newRamp)
	{
		ramp = *newRamp;
	}

	void STDMETHODCALLTYPE GetGammaRamp(UINT, D3DGAMMARAMP *out)
	{
		*out = ramp;
	}
};

static FakeD3D9Device device;

void *RwD3D9GetCurrentD3DDevice(void)
{
	return &device;
}
#else
void *RwD3D9GetCurrentD3DDevice(void)
{
	return 0;
}
#endif
