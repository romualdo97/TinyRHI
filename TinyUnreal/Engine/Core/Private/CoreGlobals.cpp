#include "CoreGlobals.h"

namespace
{
    bool GEngineExitRequested = false;
}

bool IsEngineExitRequested()
{
    return GEngineExitRequested;
}

void RequestEngineExit()
{
    GEngineExitRequested = true;
}
