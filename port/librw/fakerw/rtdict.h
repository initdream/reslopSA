#pragma once
#include "rwlib.h"
#include "rwplcore.h"

typedef rw::UVAnimDictionary RtDict;

struct RtDictSchema
{
	RtDict *currentDict;
};

extern RtDictSchema _rpUVAnimDictSchema;

RtDict *RtDictSchemaStreamReadDict(RtDictSchema *schema, RwStream *stream);
void RtDictSchemaSetCurrentDict(RtDictSchema *schema, RtDict *dict);
RtDict *RtDictDestroy(RtDict *dict);
