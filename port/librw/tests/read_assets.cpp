#include <rw.h>
#include <stdio.h>
#include <string.h>

using namespace rw;

static int readTxd(const char *path)
{
	StreamFile f;
	if(!f.open(path, "rb")){
		printf("%s: cannot open\n", path);
		return 0;
	}
	if(!findChunk(&f, ID_TEXDICTIONARY, nil, nil)){
		printf("%s: no tex dictionary chunk\n", path);
		return 0;
	}
	TexDictionary *txd = TexDictionary::streamRead(&f);
	if(!txd){
		printf("%s: tex dictionary read failed\n", path);
		return 0;
	}
	printf("%s: %d textures\n", path, txd->count());
	return txd->count();
}

static int readDff(const char *path)
{
	StreamFile f;
	if(!f.open(path, "rb")){
		printf("%s: cannot open\n", path);
		return 0;
	}
	if(!findChunk(&f, ID_CLUMP, nil, nil)){
		printf("%s: no clump chunk\n", path);
		return 0;
	}
	Clump *clump = Clump::streamRead(&f);
	if(!clump){
		printf("%s: clump read failed\n", path);
		return 0;
	}
	printf("%s: %d atomics\n", path, clump->countAtomics());
	FORLIST(lnk, clump->atomics){
		Atomic *atomic = Atomic::fromClump(lnk);
		printf("  %d vertices, %d triangles, %d materials\n", atomic->geometry->numVertices,
		       atomic->geometry->numTriangles, atomic->geometry->matList.numMaterials);
	}
	return clump->countAtomics();
}

int main(int argc, char **argv)
{
	if(argc < 2){
		printf("usage: %s ASSETS_DIR\n", argv[0]);
		return 2;
	}
	if(!Engine::init(nil)){
		printf("Engine::init failed\n");
		return 1;
	}
	SDL_Window *window = nil;
	EngineOpenParams params;
	params.window = &window;
	params.width = 640;
	params.height = 480;
	params.windowtitle = "librw asset test";
	if(!Engine::open(&params)){
		printf("Engine::open failed\n");
		return 1;
	}
	if(!Engine::start()){
		printf("Engine::start failed\n");
		return 1;
	}
	char path[1024];
	int ok = 1;
	snprintf(path, sizeof(path), "%s/models/particle.txd", argv[1]);
	ok &= readTxd(path) > 0;
	snprintf(path, sizeof(path), "%s/models/generic/hoop.dff", argv[1]);
	ok &= readDff(path) > 0;
	return ok ? 0 : 1;
}
