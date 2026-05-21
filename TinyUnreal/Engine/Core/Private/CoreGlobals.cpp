#include "CoreGlobals.h"
#include "Platform.h"

namespace
{
    bool GEngineExitRequested = false;
}

MODULE_API bool IsEngineExitRequested()
{
    return GEngineExitRequested;
}

MODULE_API void RequestEngineExit()
{
    GEngineExitRequested = true;
}
