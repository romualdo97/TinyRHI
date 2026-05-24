#pragma once
#include "Platform.h"

class FEvent;

/**
 * Generic implementation for most platforms, these tend to be unused and unimplemented
 **/
struct FGenericPlatformProcess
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

	/**
	 * Gets an event from the pool or creates a new one if necessary.
	 *
	 * @param bIsManualReset Whether the event requires manual resetting or not.
	 * @return An event, or nullptr none could be created.
	 * @see CreateSynchEvent, ReturnSynchEventToPool
	 */
	static MODULE_API FEvent* GetSynchEventFromPool(bool bIsManualReset = false);

	/**
	 * Deletes all the recycled sync events contained by the pools
	 */
	static MODULE_API void FlushPoolSyncEvents();

	/**
	 * Returns an event to the pool.
	 *
	 * @param Event The event to return.
	 * @see CreateSynchEvent, GetSynchEventFromPool
	 */
	static MODULE_API void ReturnSynchEventToPool(FEvent* Event);

	/**
	 * Gets whether this platform can use multiple threads.
	 *
	 * @return true if the platform can use multiple threads, false otherwise.
	 */
	static MODULE_API bool SupportsMultithreading();
};