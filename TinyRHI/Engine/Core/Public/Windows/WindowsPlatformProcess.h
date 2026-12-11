#pragma once
#include "GenericPlatform/GenericPlatformProcess.h"

/**
* Windows implementation of the Process OS functions.
**/
struct FWindowsPlatformProcess :
	public FGenericPlatformProcess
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
	 *
	 * @param ThreadName Name to set
	 */
	static MODULE_API void SetThreadName(const FUtf8String& ThreadName);

	/**
	 * [Windows-Specific] Process affinity restricts an entire process to a set of CPUs. Unless overridden, its threads inherit that allowed CPU set.
	 *
	 * @return True if SetProcessAffinity was called before
	 */
	static MODULE_API bool SetProcessAffinity(uint32_t NumCoresForAffinity, bool bPhysicalCoresOnly);

	/**
	 * [Windows-Specific] Check the the process affinity it's being used, if true then thread affinity will be ignored
	 *
	 * @return True if SetProcessAffinity was called before
	 */
	static MODULE_API bool IsProcessAffinitySet();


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
	 * Request the current thread to sleep
	 * @param Seconds Duration of the sleep
	 */
	static MODULE_API void SleepNoStats(float Seconds);
};

// typedef FWindowsPlatformProcess FPlatformProcess; // Moved to HAL for better auto completion when auto including
