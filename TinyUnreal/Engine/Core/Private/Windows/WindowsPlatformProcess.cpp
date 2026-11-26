#include "HAL/PlatformProcess.h"

#include "Windows/WindowsRunnableThread.h"
#include "Windows/WindowsPlatformAffinity.h"
#include "Misc/SingleThreadEvent.h"
#include "WindowsEvent.h"
#include "HAL/RunnableThread.h"

/*-----------------------------------------------------------------------------
	FWindowsPlatformProcess
-----------------------------------------------------------------------------*/

FRunnableThread* FWindowsPlatformProcess::CreateRunnableThread()
{
	return new FRunnableThreadWin;
}

void FWindowsPlatformProcess::SetThreadAffinityMask(uint64_t AffinityMask)
{
	// While it's technically possible to use both process and thread affinities,
	// it requires restricting the set of cores eligible for affinity to respect
	// the process affinity mask.
	// For simplicity, as long as the process-wide affinity is a debugging option,
	// disallow thread affinities when using process affinity.
	if (FWindowsPlatformProcess::IsProcessAffinitySet())
	{
		return;
	}

	if (AffinityMask != FPlatformAffinity::GetNoAffinityMask())
	{
		::SetThreadAffinityMask(::GetCurrentThread(), static_cast<DWORD_PTR>(AffinityMask));
	}
}

void FWindowsPlatformProcess::SetThreadPriority(EThreadPriority NewPriority)
{
	::SetThreadPriority(::GetCurrentThread(), FRunnableThreadWin::TranslateThreadPriority(NewPriority));
}

namespace WindowsPlatformProcessImpl
{
	static void SetThreadName(LPCSTR ThreadName)
	{
#if !PLATFORM_SEH_EXCEPTIONS_DISABLED
		/**
		 * Code setting the thread name for use in the debugger.
		 *
		 * http://msdn.microsoft.com/en-us/library/xcb2z8hs.aspx
		 */

		const uint32_t MS_VC_EXCEPTION=0x406D1388;

		struct THREADNAME_INFO
		{
			uint32_t dwType;		// Must be 0x1000.
			LPCSTR szName;			// Pointer to name (in user addr space).
			uint32_t dwThreadID;	// Thread ID (-1=caller thread).
			uint32_t dwFlags;		// Reserved for future use, must be zero.
		};

		THREADNAME_INFO ThreadNameInfo;
		ThreadNameInfo.dwType		= 0x1000;
		ThreadNameInfo.szName		= ThreadName;
		ThreadNameInfo.dwThreadID	= ::GetCurrentThreadId();
		ThreadNameInfo.dwFlags		= 0;

#pragma warning(push)
#pragma warning(disable: 6320 6322)
		__try
		{
			RaiseException(
				MS_VC_EXCEPTION,
				0,
				sizeof(ThreadNameInfo) / sizeof(ULONG_PTR),
				reinterpret_cast<ULONG_PTR*>(&ThreadNameInfo));
		}
		__except(EXCEPTION_EXECUTE_HANDLER)
		{
		}
#pragma warning(pop)

		// __try
		// {
		// 	RaiseException( MS_VC_EXCEPTION, 0, sizeof(ThreadNameInfo)/sizeof(ULONG_PTR), (ULONG_PTR*)&ThreadNameInfo );
		// }
		// __except( EXCEPTION_EXECUTE_HANDLER )
		// CA_SUPPRESS(6322)
		// {
		// }
#endif
	}

	static void SetThreadDescription(PCWSTR lpThreadDescription)
	{
		// // SetThreadDescription is only available from Windows 10 version 1607 / Windows Server 2016
		// //
		// // So in order to be compatible with older Windows versions we probe for the API at runtime
		// // and call it only if available.
		//
		// typedef HRESULT(WINAPI *SetThreadDescriptionFnPtr)(HANDLE hThread, PCWSTR lpThreadDescription);
		//
		// PRAGMA_DISABLE_CAST_FUNCTION_TYPE_MISMATCH_WARNINGS
		// 	static SetThreadDescriptionFnPtr RealSetThreadDescription = (SetThreadDescriptionFnPtr) GetProcAddress(GetModuleHandle(TEXT("kernel32.dll")), "SetThreadDescription");
		// PRAGMA_ENABLE_CAST_FUNCTION_TYPE_MISMATCH_WARNINGS
		//
		// 	if (RealSetThreadDescription)
		// 	{
		// 		RealSetThreadDescription(::GetCurrentThread(), lpThreadDescription);
		// 	}
	}

	static void SetThreadPriority(int NewPriority)
	{
		::SetThreadPriority(::GetCurrentThread(), NewPriority);
	}
}

void FWindowsPlatformProcess::SetThreadName(const FUtf8String& ThreadName)
{
	// We try to use the SetThreadDescription API where possible since this
	// enables thread names in crashdumps and ETW traces
	// WindowsPlatformProcessImpl::SetThreadDescription(TCHAR_TO_WCHAR(ThreadName));
	//
	// WindowsPlatformProcessImpl::SetThreadName(TCHAR_TO_ANSI(ThreadName));
}

bool FWindowsPlatformProcess::SetProcessAffinity(uint32_t NumCoresForAffinity, bool bPhysicalCoresOnly)
{
	// TODO: Implement
	return false;
}

bool FWindowsPlatformProcess::IsProcessAffinitySet()
{
	// TODO: Implement
	return false;
}

FEvent* FWindowsPlatformProcess::CreateSynchEvent(bool bIsManualReset)
{
	// unreal: While windows does not support forking we can still simulate the forking codeflow and test the single thread to multithread switch on Win targets
	const bool bIsMultithread = FPlatformProcess::SupportsMultithreading(); // || FForkProcessHelper::SupportsMultithreadingPostFork();

	FEvent* Event = nullptr;
	if (bIsMultithread)
	{
		Event = new FEventWin;
	}
	else
	{
		// Fake event object.
		Event = new FSingleThreadEvent;
	}

	// If the internal create fails, delete the instance and return NULL
	// PRAGMA_DISABLE_DEPRECATION_WARNINGS
	if (!Event->Create(bIsManualReset))
	// PRAGMA_ENABLE_DEPRECATION_WARNINGS
	{
		delete Event;
		Event = nullptr;
	}

	return Event;
}

void FWindowsPlatformProcess::SleepNoStats(float Seconds)
{
	auto Milliseconds = static_cast<uint32_t>(Seconds * 1000.0);
	if (Milliseconds == 0)
	{
		// Causes the calling thread to yield execution to another thread
		// that is ready to run on the current processor. The operating system selects the next thread to be executed.
		::SwitchToThread();
	}
	else
	{
		::Sleep(Milliseconds);
	}
}

/*-----------------------------------------------------------------------------
	FEventWin
-----------------------------------------------------------------------------*/

void FEventWin::Trigger()
{
	// unreal: TriggerForStats();
	assert(Event);
	SetEvent(Event);
}

void FEventWin::Reset()
{
	// unreal: ResetForStats(); 
	assert(Event);
	ResetEvent(Event);
}

bool FEventWin::Wait(const uint32_t WaitTime, /*const*/ bool bIgnoreThreadIdleStats/* = false*/)
{
	// unreal: WaitForStats();
	assert(Event);
	return WaitForSingleObject(Event, WaitTime) == WAIT_OBJECT_0;
}
