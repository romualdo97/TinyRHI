#pragma once
#include "GenericPlatform/GenericPlatformProcess.h"

/**
* Windows implementation of the Process OS functions.
**/
struct FWindowsPlatformProcess :
	public FGenericPlatformProcess
{
	/**
	 * Creates a new event.
	 *
	 * @param bIsManualReset Whether the event requires manual resetting or not.
	 * @return A new event, or nullptr none could be created.
	 * @see GetSynchEventFromPool, ReturnSynchEventToPool
	 */
	// Message to others in the future, don't try to delete this function as it isn't exactly deprecated, but it should only ever be called from TEventPool::GetEventFromPool()
	// UE_DEPRECATED(5.0, "Please use GetSynchEventFromPool to create a new event, and ReturnSynchEventToPool to release the event.")
	static MODULE_API FEvent* CreateSynchEvent(bool bIsManualReset = false);
};

typedef FWindowsPlatformProcess FPlatformProcess;
