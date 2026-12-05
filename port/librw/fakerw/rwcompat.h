#pragma once
#include <rwcore.h>

#define STREAMPOS(stream) (((rw::Stream *)(stream))->tell())
#define STREAMFILE(stream) (((rw::StreamFile *)(stream))->file)
#define STREAMSEEK(stream, position) (((rw::Stream *)(stream))->seek((position), 0))
