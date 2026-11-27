#include "Windows/WindowsRunnableThread.h"

#include "CoreLogs.h"
#include "HAL/Runnable.h"
#include "Logging/Log.h"

void FRunnableThreadWin::WaitForCompletion()
{
	WaitForSingleObject(Thread, INFINITE);
}

bool FRunnableThreadWin::SetThreadAffinity(const FThreadAffinity& Affinity)
{
	// TODO: Implement
	return false;
}

int FRunnableThreadWin::TranslateThreadPriority(EThreadPriority Priority)
{
	// If this triggers, 
	static_assert(TPri_Num == 7, "Need to add a case for new TPri_xxx enum value");

	switch (Priority)
	{
		case TPri_AboveNormal:			return THREAD_PRIORITY_ABOVE_NORMAL;
		case TPri_Normal:				return THREAD_PRIORITY_NORMAL;
		case TPri_BelowNormal:			return THREAD_PRIORITY_BELOW_NORMAL;
		case TPri_Highest:				return THREAD_PRIORITY_HIGHEST;
		case TPri_TimeCritical:			return THREAD_PRIORITY_HIGHEST;
		case TPri_Lowest:				return THREAD_PRIORITY_LOWEST;

		// There is no such things as slightly below normal on Windows.
		// This can't be below normal since we don't want latency sensitive task to go to efficient cores on Alder Lake.
		case TPri_SlightlyBelowNormal:	return THREAD_PRIORITY_NORMAL;

		default:
			TINY_LOG(LogHAL, ELogVerbosity::Fatal, "Unknown Priority passed to TranslateThreadPriority()");
			return THREAD_PRIORITY_NORMAL;
	}
}

bool FRunnableThreadWin::CreateInternal(
	FRunnable* InRunnable,
	const FUtf8String& InThreadName,
	uint32_t InStackSize,
	EThreadPriority InThreadPri,
	uint64_t InThreadAffinityMask,
	EThreadCreateFlags InCreateFlags)
{
	// TODO: Implement
	return false;
}


// TODO: FRunnableThreadWin::SetThreadAffinity

uint32_t FRunnableThreadWin::GuardedRun()
{
	// TODO: Implement
	return 0;
}

// ReSharper disable once CppMemberFunctionMayBeConst
uint32_t FRunnableThreadWin::Run()
{
	uint32_t ExitCode = 1;
	assert(Runnable);

	if (Runnable->Init() == true)
	{
		// ThreadInitSyncEvent->Trigger();

		// Setup TLS for this thread, used by FTlsAutoCleanup objects.
		// SetTls();

		ExitCode = Runnable->Run();

		// Allow any allocated resources to be cleaned up
		Runnable->Exit();

#if STATS
		// FThreadStats::Shutdown();
#endif
		// FreeTls();
	}
	else
	{
		// Initialization has failed, release the sync event
		// ThreadInitSyncEvent->Trigger();
	}
	
	return ExitCode;
}
