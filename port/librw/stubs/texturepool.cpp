// The game's Direct3D 9 resource pools, inert: librw owns its textures and buffers.
#include "RwStuff/TexturePool.h"

void D3DPoolsInitialise() {}
void D3DPoolsShutdown() {}
void D3DPoolsClear() {}
void D3DPoolsSetEnabled(RwInt32) {}
void D3DPoolsReleaseTextures(RwInt32) {}
void D3DPoolsReleaseIndexBuffers(RwInt32) {}
