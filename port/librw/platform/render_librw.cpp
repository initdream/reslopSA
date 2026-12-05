#include "platform.h"

#include <string.h>

namespace {
const char *const backendName = "librw";
const char *failure = "";
}

bool PortRenderBackendLinked(const char *name)
{
    return strcmp(name, backendName) == 0;
}

bool PortRenderBackendSelect(const char *name)
{
    return strcmp(name, backendName) == 0;
}

const char *PortRenderSelected()
{
    return backendName;
}

const char *PortRenderDescription()
{
    return "librw (GL3, SDL2)";
}

const char *PortRenderFailure()
{
    return failure;
}

void PortRenderSetFailure(const char *why)
{
    failure = why ? why : "";
}
