#pragma once

#include "Windows/MinWindows.h"
#include "HAL/RunnableThread.h"

/**
 * This is the base interface for all runnable thread classes. It specifies the
 * methods used in managing its life cycle.
 * romu: Manages a Win32 thread and wraps a FRunnable to run on it.
 */
class FRunnableThreadWin :
	public FRunnableThread
{
	/** The thread handle for the thread. */
	HANDLE Thread = nullptr;

	/** Guarding works only if debugger is not attached or GAlwaysReportCrash is true. */
	uint32_t GuardedRun();

	/**
	 * The real thread entry point. It calls the Init/Run/Exit methods on
	 * the runnable object
	 */
	uint32_t Run();

public:
	void SetThreadPriority(EThreadPriority NewPriority) override
	{
		// https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setthreadpriority
		// https://learn.microsoft.com/en-us/windows/win32/procthread/scheduling-priorities
		::SetThreadPriority(Thread, TranslateThreadPriority(NewPriority));
	}

	void Suspend(bool bShouldPause) override
	{

	}

	bool Kill(bool bShouldWait) override
	{
		return false;
	}

	void WaitForCompletion() override;

	bool SetThreadAffinity(const FThreadAffinity& Affinity) override;

	static int TranslateThreadPriority(EThreadPriority Priority);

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
		uint32_t InStackSize = 0,
		EThreadPriority InThreadPri = TPri_Normal,
		uint64_t InThreadAffinityMask = 0,
		EThreadCreateFlags InCreateFlags = EThreadCreateFlags::None);
};