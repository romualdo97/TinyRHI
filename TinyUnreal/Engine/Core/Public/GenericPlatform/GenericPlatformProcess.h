#pragma once
#include <cstdint>

#include "Platform.h"

class FUtf8String;
class FEvent;
class FRunnableThread;

enum EThreadPriority : uint8_t;

/**
 * Generic implementation for most platforms, these tend to be unused and unimplemented
 **/
struct FGenericPlatformProcess
{
	// ========================================
	// Threads
	// ========================================

	/**
	 * Creates the platform-specific runnable thread. This should only be called from FRunnableThread::Create.
	 *
	 * @return The newly created thread
	 */
	static MODULE_API FRunnableThread* CreateRunnableThread();

	/**
	 * Thread affinity restricts an individual thread to a subset of the process’s permitted CPUs. It enables fine-grained scheduling control.
	 *
	 * @param AffinityMask A bitfield indicating what processors the thread is allowed to run on.
	 */
	static MODULE_API void SetThreadAffinityMask(uint64_t AffinityMask);

	/**
	 * Change the thread processor priority
	 *
	 * @param NewPriority an EThreadPriority indicating what priority the thread is to run at.
	 */
	static MODULE_API void SetThreadPriority(EThreadPriority NewPriority);

	/**
	 * Helper function to set thread name of the current thread.
	 * @param ThreadName   Name to set
	 */
	static MODULE_API void SetThreadName(const FUtf8String& ThreadName);

	// ========================================
	// Events
	// ========================================

	/**
	 * Creates a new event.
	 *
	 * @param bIsManualReset Whether the event requires manual resetting or not.
	 * @return A new event, or nullptr none could be created.
	 * @see GetSynchEventFromPool, ReturnSynchEventToPool
	 * Message to others in the future, don't try to delete this function as it isn't exactly deprecated, but it should only ever be called from TEventPool::GetEventFromPool()
	 * UE_DEPRECATED(5.0, "Please use GetSynchEventFromPool to create a new event, and ReturnSynchEventToPool to release the event.")
	 */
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