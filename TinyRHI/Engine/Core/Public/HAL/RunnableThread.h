#pragma once

#include <cinttypes>
#include <cassert>
#include "HAL/PlatformAffinity.h"
#include "HAL/PlatformTLS.h"
#include "Platform.h"
#include "Utf8String.h"

class FRunnable;
class FEvent;

/**
 * Interface for runnable threads.
 *
 * This interface specifies the methods used to manage a thread's life cycle.
 */
class FRunnableThread
{
	friend class FThreadManager; // To allow the thread manager tick FakeThread and ForkableThreads

	/** Index of TLS slot for FRunnableThread pointer. */
	static uint32_t RunnableTlsSlot;

public:
	/** Gets a new Tls slot for storing the runnable thread pointer. */
	static MODULE_API uint32_t GetTlsSlot();

	/**
	 * Factory method to create a thread with the specified stack size and thread priority.
	 *
	 * @param InRunnable The runnable object to execute
	 * @param ThreadName Name of the thread
	 * @param InStackSize The size of the stack to create. 0 means use the current thread's stack size
	 * @param InThreadPri Tells the thread whether it needs to adjust its priority or not. Defaults to normal priority
	 * @param InThreadAffinityMask The affinity of this thread to existing processors
	 * @param InCreateFlags Creation flags like exclusivity to symmetric-multi-processors
	 * @return The newly created thread or nullptr if it failed
	 */
	static MODULE_API FRunnableThread* Create(
		FRunnable* InRunnable,
		const FUtf8String& ThreadName,
		uint32_t InStackSize = 0,
		EThreadPriority InThreadPri = TPri_Normal,
		uint64_t InThreadAffinityMask = FPlatformAffinity::GetNoAffinityMask(),
		EThreadCreateFlags InCreateFlags = EThreadCreateFlags::None);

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
	virtual void Suspend(bool bShouldPause) = 0;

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
	virtual bool Kill(bool bShouldWait) = 0;

	/** Halts the caller until this thread is has completed its work. */
	virtual void WaitForCompletion() = 0;

	/** List of unique thread types we can create */
	enum class ThreadType
	{
		// Regular thread that executes the runnable object in it's own context
		Real,
		// Fake threads are created for a single threaded environment and are always executed from the main tick
		Fake,
		// Forkable threads will behave like fake threads for the master process, but will become real threads on forked processes
		Forkable,
	};

	/** Returns the type of thread this is */
	[[nodiscard]] virtual ThreadType GetThreadType() const
	{
		return ThreadType::Real;
	}

	/**
	 * Thread ID for this thread
	 *
	 * @return ID that was set by CreateThread
	 * @see GetThreadName
	 */
	[[nodiscard]] uint32_t GetThreadID() const
	{
		return ThreadID;
	}

	/**
	 * Retrieves the given name of the thread
	 *
	 * @return Name that was set by CreateThread
	 * @see GetThreadID
	 */
	[[nodiscard]] const FUtf8String& GetThreadName() const
	{
		return ThreadName;
	}

	/** Returns the runnable's thread priority */
	[[nodiscard]] EThreadPriority GetThreadPriority() const
	{
		return ThreadPriority;
	}

	/**
	 * @return a runnable thread that is executing this runnable, if return value is nullptr, it means the running thread can be game thread or a thread created outside the runnable interface
	 */
	static FRunnableThread* GetRunnableThread()
	{
		const auto RunnableThread = static_cast<FRunnableThread*>(FPlatformTLS::GetTlsValue(RunnableTlsSlot));
		return RunnableThread;
	}

	/** Default constructor. */
	MODULE_API FRunnableThread();
	
	/** Virtual destructor */
	MODULE_API virtual ~FRunnableThread();

protected:
	/**
	 * Creates the thread with the specified stack size and thread priority.
	 *
	 * @param InRunnable The runnable object to execute
	 * @param InThreadName Name of the thread
	 * @param InStackSize The size of the stack to create. 0 means use the current thread's stack size
	 * @param InThreadPri Tells the thread whether it needs to adjust its priority or not. Defaults to normal priority
	 * @param InThreadAffinityMask The affinity of this thread to existing processors
	 * @param InCreateFlags Creation flags like exclusivity to symmetric-multi-processors
	 * @return True if the thread and all of its initialization was successful, false otherwise
	 */
	virtual bool CreateInternal(
		FRunnable* InRunnable,
		const FUtf8String& InThreadName,
		uint32_t InStackSize,
		EThreadPriority InThreadPri,
		uint64_t InThreadAffinityMask,
		EThreadCreateFlags InCreateFlags) = 0;
	
	/**
	 * Creates the thread with the specified stack size and thread priority.
	 *
	 * @param InRunnable The runnable object to execute
	 * @param InThreadName Name of the thread
	 * @return True if the thread and all of its initialization was successful, false otherwise
	 */
	bool CreateInternal(FRunnable* InRunnable, const FUtf8String& InThreadName)
	{
		// romu: Created to handle Clang-Tidy: Default arguments on virtual or override methods are prohibited, note that this overload one it's not virtual
		return CreateInternal(InRunnable, InThreadName, 0, EThreadPriority::TPri_Normal, 0, EThreadCreateFlags::None);
	}

	/** Stores this instance in the runnable thread TLS slot. */
	MODULE_API void SetTls();

	/** Deletes all FTlsAutoCleanup objects created for this thread. */
	MODULE_API void FreeTls();

	/** Holds the name of the thread. */
	FUtf8String ThreadName;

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

private:

	/** Called to setup a newly created RunnableThread */
	static void SetupCreatedThread(
		FRunnableThread*& NewThread,
		FRunnable* InRunnable,
		const FUtf8String& ThreadName,
		uint32_t InStackSize,
		EThreadPriority InThreadPri,
		uint64_t InThreadAffinityMask,
		EThreadCreateFlags InCreateFlags);

	/** Used by the thread manager to tick threads in single-threaded mode */
	virtual void Tick() {}

	/**
	 * Called on the parent process before the fork occurs
	 */
	virtual void OnPreFork()
	{
		assert(false && "Only forkable threads should receive OnPreFork.");
	}

	/**
	 * Called on the forked process when the forkable thread can create a real thread
	 */
	virtual void OnPostFork()
	{
		assert(false && "Only forkable threads should receive OnPostFork.");
	}

	/**
	 * Called after the internal thread is created so it can register debug information
	 */
	void PostCreate(EThreadPriority ThreadPriority);
};