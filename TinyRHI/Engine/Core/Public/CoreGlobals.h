
#pragma once
#include "Platform.h"
#include <cstdint>

class FUtf8String;

/** Thread ID of the main/game thread */
extern uint32_t					GGameThreadId;

/** Thread ID of the render thread, if any */ // UE_DEPRECATED(4.26, "Please use `IsInActualRenderingThread()`")
extern uint32_t					GRenderThreadId;

/** Thread ID of the slate thread, if any */
extern uint32_t					GSlateLoadingThreadId;

/** Has GGameThreadId been set yet? */
extern bool						GIsGameThreadIdInitialized;

/**
 * @return True if engine have been requested to be closed
 */
MODULE_API bool IsEngineExitRequested();

/**
 * Request to close the engine
 */
MODULE_API void RequestEngineExit(const FUtf8String& ExitReason);

/**
 * @return True if called from the game thread.
 */
MODULE_API bool IsInGameThread();
