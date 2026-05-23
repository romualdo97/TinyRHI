#include "HAL/ThreadingBase.h"
#include "CoreGlobals.h"

/*-----------------------------------------------------------------------------
	FRunnableThread
-----------------------------------------------------------------------------*/

FRunnableThread::FRunnableThread()
	: Runnable(nullptr)
	, ThreadInitSyncEvent(nullptr)
	, ThreadAffinityMask(FPlatformAffinity::GetNoAffinityMask())
	, ThreadPriority(TPri_Normal)
	, ThreadID(0)
{
}

FRunnableThread::~FRunnableThread()
{
	if (!IsEngineExitRequested())
	{
		// TODO
		// FThreadManager::Get().RemoveThread(this);
	}
}
