#include "HAL/ThreadingBase.h"
#include "CoreGlobals.h"
#include "HAL/Event.h"
#include "Misc/EventPool.h"
#include "Misc/LazySingleton.h"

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

/*-----------------------------------------------------------------------------
	FEventRef
-----------------------------------------------------------------------------*/

FEventRef::FEventRef(EEventMode Mode)
{
	if (Mode == EEventMode::AutoReset)
	{
		Event = TLazySingleton<TEventPool<EEventMode::AutoReset>>::Get().GetEventFromPool();
	}
	else
	{
		Event = TLazySingleton<TEventPool<EEventMode::ManualReset>>::Get().GetEventFromPool();
	}
}

FEventRef::~FEventRef()
{
	if (Event->IsManualReset())
	{
		TLazySingleton<TEventPool<EEventMode::ManualReset>>::Get().ReturnToPool(Event);
	}
	else
	{
		TLazySingleton<TEventPool<EEventMode::AutoReset>>::Get().ReturnToPool(Event);
	}
}

/*-----------------------------------------------------------------------------
	FSharedEventRef
-----------------------------------------------------------------------------*/

FSharedEventRef::FSharedEventRef(EEventMode Mode)
{
	Ptr = std::shared_ptr<FEvent>
	(
		Mode == EEventMode::AutoReset ?
			TLazySingleton<TEventPool<EEventMode::AutoReset>>::Get().GetRawEvent() :
			TLazySingleton<TEventPool<EEventMode::ManualReset>>::Get().GetRawEvent(),
		[Mode](FEvent* InEvent)
		{
			if (Mode == EEventMode::ManualReset)
			{
				TLazySingleton<TEventPool<EEventMode::ManualReset>>::Get().ReturnToPool(InEvent);
			}
			else
			{
				TLazySingleton<TEventPool<EEventMode::AutoReset>>::Get().ReturnToPool(InEvent);
			}
		}
	);
}
