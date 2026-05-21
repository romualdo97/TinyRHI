#pragma once

#include <cinttypes>
#include "HAL/PlatformAffinity.h"
#include "Platform.h"
// #include "Utf8String.h"

class FRunnable;
class FEvent;

/**
 * Interface for runnable threads.
 *
 * This interface specifies the methods used to manage a thread's life cycle.
 */
class FRunnableThread
{
	/** Index of TLS slot for FRunnableThread pointer. */
	// static MODULE_API uint32_t RunnableTlsSlot;

public:
	/**
	 * Changes the thread priority of the currently running thread
	 *
	 * @param NewPriority The thread priority to change to
	 */
	virtual void SetThreadPriority(EThreadPriority NewPriority) = 0;

	/**
	* Changes the thread affinity of the currently running thread
	*
	* @param Affinity Configure Thread affinity
	* @return returns true if the affinity changed, false if affinity did not change
	*/
	virtual bool SetThreadAffinity(const FThreadAffinity& Affinity) { return false; };

	/**
	 * Tells the thread to either pause execution or resume depending on the
	 * passed in value.
	 *
	 * @param bShouldPause Whether to pause the thread (true) or resume (false)
	 */
	virtual void Suspend(bool bShouldPause = true) = 0;

	/**
	 * Tells the thread to exit. If the caller needs to know when the thread has exited, it should use the bShouldWait value.
	 * It's highly recommended not to kill the thread without waiting for it.
	 * Having a thread forcibly destroyed can cause leaks and deadlocks.
	 * 
	 * The kill method is calling Stop() on the runnable to kill the thread gracefully.
	 * 
	 * @param bShouldWait	If true, the call will wait infinitely for the thread to exit.					
	 * @return Always true
	 */
	virtual bool Kill(bool bShouldWait = true) = 0;
	
	/** Default constructor. */
	MODULE_API FRunnableThread();
	
	/** Virtual destructor */
	MODULE_API virtual ~FRunnableThread();

protected:
	/** Holds the name of the thread. */
	// FUtf8String ThreadName;

	/** The runnable object to execute on this thread. */
	FRunnable* Runnable;

	/** Sync event to make sure that Init() has been completed before allowing the main thread to continue. */
	FEvent* ThreadInitSyncEvent;

	/** The Affinity to run the thread with. */
	uint64_t ThreadAffinityMask;

	/** The priority to run the thread at. */
	EThreadPriority ThreadPriority;

	/** ID set during thread creation. */
	uint32_t ThreadID;
};