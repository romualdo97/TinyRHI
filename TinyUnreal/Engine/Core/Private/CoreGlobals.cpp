#include "CoreGlobals.h"
#include "CoreLogs.h"
#include "Logging/Log.h"

namespace
{
    bool GEngineExitRequested = false;
}

/** Thread ID of the main/game thread																		*/
uint32_t					GGameThreadId					= 0;
uint32_t					GRenderThreadId					= 0;
uint32_t					GSlateLoadingThreadId			= 0;

/** Has GGameThreadId been set yet?																			*/
bool						GIsGameThreadIdInitialized		= false;

bool IsEngineExitRequested()
{
    return GEngineExitRequested;
}

void RequestEngineExit(const FUtf8String& ExitReason)
{
	TINY_LOG(
		LogCore,
		ELogVerbosity::Log,
		"Engine exit requested (reason: %s%s)",
		*ExitReason,
		GEngineExitRequested ? "; note: exit was already requested" : "");
    GEngineExitRequested = true;
}
