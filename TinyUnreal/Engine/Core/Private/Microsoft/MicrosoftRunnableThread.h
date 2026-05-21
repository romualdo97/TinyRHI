#pragma once

#include <windows.h>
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

public:
	void SetThreadPriority(EThreadPriority NewPriority) override
	{
		// https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setthreadpriority
		::SetThreadPriority(Thread, THREAD_MODE_BACKGROUND_END);
	}

	void Suspend(bool bShouldPause) override;

	bool Kill(bool bShouldWait) override;
};