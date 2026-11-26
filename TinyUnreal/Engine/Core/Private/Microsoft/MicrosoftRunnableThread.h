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

	static int TranslateThreadPriority(EThreadPriority Priority);
};