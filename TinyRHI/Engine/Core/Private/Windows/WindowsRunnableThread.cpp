#include "Windows/WindowsRunnableThread.h"

#include <utility>

#include "CoreLogs.h"
#include "HAL/Event.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "HAL/Runnable.h"
#include "HAL/ThreadManager.h"
#include "Logging/Log.h"
#include "Misc/CommandLine.h"

void FRunnableThreadWin::WaitForCompletion()
{
	WaitForSingleObject(Thread, INFINITE);
}

void FRunnableThreadWin::Suspend(bool bShouldPause)
{
	assert(Thread);
	if (bShouldPause == true)
	{
		::SuspendThread(Thread);
	}
	else
	{
		::ResumeThread(Thread);
	}
}

bool FRunnableThreadWin::Kill(bool bShouldWait)
{
	assert(Thread && "Did you forget to call Create()?");
	bool bDidExitOK = true;

	// Let the runnable have a chance to stop without brute force killing
	if (Runnable)
	{
		Runnable->Stop();
	}

	if (bShouldWait == true)
	{
		// Wait indefinitely for the thread to finish.  IMPORTANT:  It's not safe to just go and
		// kill the thread with TerminateThread() as it could have a mutex lock that's shared
		// with a thread that's continuing to run, which would cause that other thread to
		// dead-lock.  
		//
		// This can manifest itself in code as simple as the synchronization
		// object that is used by our logging output classes

		WaitForSingleObject(Thread, INFINITE);
	}

	CloseHandle(Thread);
	Thread = nullptr;

	// TODO: Handle tracers
	// #if UE_MEMORY_TRACE_ENABLED || ENABLE_LOW_LEVEL_MEM_TRACKER
	// 	const uint64 FakeAddress = uint64(this) | (1ull << 47);
	// 	MemoryTrace_Free(FakeAddress);
	// 	LLM_IF_ENABLED(FLowLevelMemTracker::Get().OnLowLevelFree(ELLMTracker::Default, (const void*)FakeAddress));
	// 	LLM_IF_ENABLED(FLowLevelMemTracker::Get().OnLowLevelFree(ELLMTracker::Platform, (const void*)FakeAddress));
	// #endif // UE_MEMORY_TRACE_ENABLED || ENABLE_LOW_LEVEL_MEM_TRACKER

	return bDidExitOK;
}

bool FRunnableThreadWin::SetThreadAffinity(const FThreadAffinity& Affinity)
{
	assert(false);
	// While it's technically possible to use both process and thread affinities,
	// it requires restricting the set of cores eligible for affinity to respect 
	// the process affinity mask.
	// For simplicity, as long as the process-wide affinity is a debugging option,
	// disallow thread affinities when using process affinity.
	if (FWindowsPlatformProcess::IsProcessAffinitySet())
	{
		return false;
	}

	const FProcessorGroupDesc& ProcessorGroups = FPlatformMisc::GetProcessorGroupDesc();
	int32_t CpuGroupCount = ProcessorGroups.NumProcessorGroups;
	assert(Affinity.ProcessorGroup < CpuGroupCount);

	GROUP_AFFINITY GroupAffinity = {};
	GROUP_AFFINITY PreviousGroupAffinity = {};
	GroupAffinity.Mask = Affinity.ThreadAffinityMask & ProcessorGroups.ThreadAffinities[Affinity.ProcessorGroup];
	GroupAffinity.Group = Affinity.ProcessorGroup;
	if (SetThreadGroupAffinity(Thread, &GroupAffinity, &PreviousGroupAffinity) == 0)
	{
		DWORD LastError = GetLastError();
		// UE_LOG( LogThreadingWindows, Warning, TEXT( "Runnable thread %s call to SetThreadAffinity failed with: 0x%x" ), *ThreadName, LastError);
		return  false;
	}
	ThreadAffinityMask = Affinity.ThreadAffinityMask;
	return PreviousGroupAffinity.Mask != GroupAffinity.Mask || PreviousGroupAffinity.Group != GroupAffinity.Group;
}

void FRunnableThreadWin::SetThreadPriority(EThreadPriority NewPriority)
{
	// https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setthreadpriority
	// https://learn.microsoft.com/en-us/windows/win32/procthread/scheduling-priorities
	::SetThreadPriority(Thread, TranslateThreadPriority(NewPriority));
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

DWORD FRunnableThreadWin::_ThreadProc(LPVOID pThis)
{
	assert(pThis);
	auto* ThisThread = static_cast<FRunnableThreadWin*>(pThis);
	FThreadManager::Get().AddThread(ThisThread->GetThreadID(), ThisThread);
	return ThisThread->GuardedRun();
}

bool FRunnableThreadWin::CreateInternal(
	FRunnable* InRunnable,
	const FUtf8String& InThreadName,
	uint32_t InStackSize,
	EThreadPriority InThreadPri,
	uint64_t InThreadAffinityMask,
	EThreadCreateFlags InCreateFlags)
{
	Runnable = InRunnable;
	ThreadAffinityMask = InThreadAffinityMask;

	// Create a sync event to guarantee the Init() function is called first
	ThreadInitSyncEvent = FPlatformProcess::GetSynchEventFromPool(/*IsManualReset*/ true);

	ThreadName = InThreadName.Len() != 0 ? InThreadName : FUtf8String{"Unnamed UE"};
	ThreadPriority = InThreadPri;
	
	{
		// TODO: UE_MEMORY_TRACE_ENABLED || ENABLE_LOW_LEVEL_MEM_TRACKER
		
		// CreationFlags:
		//  - STACK_SIZE_PARAM_IS_A_RESERVATION: Tells CreateThread() to treat the
		//    StackSize parameter as the *reserved* size of the thread's stack
		//    (virtual address space is reserved up front, but physical memory is
		//    only committed as the stack is actually used). Without this flag,
		//    Windows would treat the value as the reservation AND commit size for
		//    32-bit processes, effectively giving the thread a 2x larger stack
		//    than intended. We want exactly InStackSize reserved, so we set this.
		//  - CREATE_SUSPENDED: Start the thread in a suspended (not running)
		//    state so that all setup — thread registration, TLS initialization and
		//    the Init()/Run() ordering — can be completed on the creating thread
		//    before the new thread is allowed to execute. A suspended thread
		//    consumes no CPU until it is explicitly started with ResumeThread(),
		//    which prevents the new thread from racing ahead of its own
		//    initialization. (Remember: a suspended thread must be resumed or
		//    terminated, otherwise it will block forever and leak its resources.)
		
		Thread = ::CreateThread(
			/*ThreadAttributes*/ nullptr,
			/*StackSize*/ InStackSize,
			/*ThreadProcess*/ _ThreadProc,
			/*Parameter for thread Entry Point*/this,
			/*CreationFlags*/ STACK_SIZE_PARAM_IS_A_RESERVATION | CREATE_SUSPENDED,
			/*ThreadId Returned by Windows*/ reinterpret_cast<::DWORD*>(&ThreadID));
	}
	
	// If it fails, clear all the vars
	if (Thread == nullptr)
	{
		// TODO: UE_MEMORY_TRACE_ENABLED || ENABLE_LOW_LEVEL_MEM_TRACKER
		Runnable = nullptr;
	}
	else
	{
		ResumeThread(Thread);

		// Let the thread start up
		ThreadInitSyncEvent->Wait(INFINITE);

		ThreadPriority = TPri_Normal; // Set back to default in case any SetThreadPrio() impls compare against current value to reduce syscalls
		SetThreadPriority(InThreadPri);
	}

	// Cleanup the sync event
	FPlatformProcess::ReturnSynchEventToPool(ThreadInitSyncEvent);
	ThreadInitSyncEvent = nullptr;
	return Thread != nullptr;
}

uint32_t FRunnableThreadWin::GuardedRun()
{
	return Run();
	// TODO Handle the guarded run with SEH
	// uint32_t ExitCode = 0;
	//
	// 	FPlatformProcess::SetThreadAffinityMask(ThreadAffinityMask);
	//
	// 	FPlatformProcess::SetThreadName(ThreadName);
	// 	bool bNoExceptionHandler = FParse::Value(FCommandLine::Get(), FUtf8String{"noexceptionhandler"});
	// #if UE_BUILD_DEBUG
	// 	if (true && !GAlwaysReportCrash)
	// #else
	// 	if (bNoExceptionHandler || (FPlatformMisc::IsDebuggerPresent() && !GAlwaysReportCrash))
	// #endif // UE_BUILD_DEBUG
	// 	{
	// 		ExitCode = Run();
	// 	}
	// 	else
	// 	{
	// #if !PLATFORM_SEH_EXCEPTIONS_DISABLED
	// 		__try
	// #endif // !PLATFORM_SEH_EXCEPTIONS_DISABLED
	// 		{
	// 			ExitCode = Run();
	// 		}
	// #if !PLATFORM_SEH_EXCEPTIONS_DISABLED
	// 		__except (FPlatformMisc::GetCrashHandlingType() == ECrashHandlingType::Default ? ReportCrash(GetExceptionInformation()) : EXCEPTION_CONTINUE_SEARCH)
	// 		{
	// 			__try
	// 			{
	// 				// Make sure the information which thread crashed makes it into the log.
	// 				UE_LOG( LogThreadingWindows, Error, TEXT( "Runnable thread %s crashed." ), *ThreadName );
	// 				GWarn->Flush();
	//
	// 				// Append the thread name at the end of the error report.
	// 				FCString::StrncatTruncateDest( GErrorHist, UE_ARRAY_COUNT(GErrorHist), TEXT(LINE_TERMINATOR_ANSI "Crash in runnable thread " ) );
	// 				FCString::StrncatTruncateDest( GErrorHist, UE_ARRAY_COUNT(GErrorHist), *ThreadName );
	//
	// 				// Crashed.
	// 				ExitCode = 1;
	// 				GError->HandleError();
	// 				FPlatformMisc::RequestExit(true, TEXT("FRunnableThreadWin::GuardedRun.ExceptionHandler"));
	// 			}
	// 			__except(EXCEPTION_EXECUTE_HANDLER)
	// 			{
	// 				// The crash handler crashed itself, exit with a code which the 
	// 				// out-of-process monitor will be able to pick up and report into 
	// 				// analytics.
	//
	// 				::exit(ECrashExitCodes::CrashHandlerCrashed);
	// 			}
	// 		}
	// #endif // !PLATFORM_SEH_EXCEPTIONS_DISABLED
	// 	}
	//
	// 	return ExitCode;
}

// ReSharper disable once CppMemberFunctionMayBeConst
uint32_t FRunnableThreadWin::Run()
{
	uint32_t ExitCode = 1;
	assert(Runnable);

	if (Runnable->Init() == true)
	{
		ThreadInitSyncEvent->Trigger();

		// Setup TLS for this thread, used by FTlsAutoCleanup objects.
		SetTls();

		ExitCode = Runnable->Run();

		// Allow any allocated resources to be cleaned up
		Runnable->Exit();

#if STATS
		// FThreadStats::Shutdown();
#endif
		FreeTls();
	}
	else
	{
		// Initialization has failed, release the sync event
		ThreadInitSyncEvent->Trigger();
	}
	
	return ExitCode;
}
