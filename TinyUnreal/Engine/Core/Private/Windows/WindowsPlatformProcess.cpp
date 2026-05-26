#include "Windows/WindowsPlatformProcess.h"

#include "Misc/SingleThreadEvent.h"
#include "WindowsEvent.h"

/*-----------------------------------------------------------------------------
	FWindowsPlatformProcess
-----------------------------------------------------------------------------*/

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
