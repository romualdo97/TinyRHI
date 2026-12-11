#include "HAL/ThreadingBase.h"

#include <optional>

#include "CoreGlobals.h"
#include "HAL/Event.h"
#include "HAL/Runnable.h"
#include "HAL/ThreadManager.h"
#include "Misc/EventPool.h"
#include "Misc/LazySingleton.h"
#include "Misc/SingleThreadRunnable.h"

/*-----------------------------------------------------------------------------
	CoreGlobals.h
-----------------------------------------------------------------------------*/

bool IsInGameThread()
{
	// TODO implement tasks abstraction
	// if (GIsGameThreadIdInitialized)
	// {
	// 	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	// 			bool newValue = FTaskTagScope::IsCurrentTag(ETaskTag::EGameThread) || FTaskTagScope::IsRunningDuringStaticInit();
	// #if !UE_BUILD_SHIPPING && !UE_BUILD_TEST && !USING_INSTRUMENTATION
	// 	if (!UE::Tasks::Private::IsThreadRetractingTask())
	// 	{
	// 		const uint32 CurrentThreadId = FPlatformTLS::GetCurrentThreadId();
	// 		bool oldValue = CurrentThreadId == GGameThreadId;
	// 		ensureMsgf(oldValue == newValue, TEXT("oldValue(%i) newValue(%i) If this check fails make sure that there is a FTaskTagScope(ETaskTag::EGameThread) as deep as possible on the current callstack, you can see the current value in ActiveNamedThreads(%x)"), oldValue, newValue, int32{EnumToUnderlyingType(FTaskTagScope::GetCurrentTag())});
	// 		newValue = oldValue;
	// 	}
	// #endif
	// 	return newValue;
	// 	PRAGMA_ENABLE_DEPRECATION_WARNINGS
	// }

	return true;
}

/*-----------------------------------------------------------------------------
	FakeThreads
-----------------------------------------------------------------------------*/

namespace
{
	/**
	 * Fake thread created when multi-threading is disabled.
	 */
	class FFakeThread : public FRunnableThread
	{
		/** Thread Id pool */
		static uint32_t ThreadIdCounter;

	protected:

		/** Thread is suspended. */
		bool bIsSuspended;

		/** Runnable object associated with this thread. */
		FSingleThreadRunnable* SingleThreadRunnable;

	public:

		/** Use the MSB as a mask to prevent clashes between kernel assigned thread ids and fake thread ids */
		static constexpr uint32_t FakeIdReservedBit = 1 << 31;

		/** Constructor. */
		FFakeThread()
			: bIsSuspended(false)
			, SingleThreadRunnable(nullptr)
		{
			ThreadID = ThreadIdCounter++;
			ThreadID |= FakeIdReservedBit;
			// Auto register with single thread manager.
			FThreadManager::Get().AddThread(ThreadID, this);
		}

		/** Virtual destructor. */
		~FFakeThread() override
		{
			// Remove from the manager.
			FThreadManager::Get().RemoveThread(this);
		}

	private:
		/** Tick one time per frame. */
		void Tick() override
		{
			if (SingleThreadRunnable && !bIsSuspended)
			{
				SingleThreadRunnable->Tick();
			}
		}

	public:

		// FRunnableThread interface

		void SetThreadPriority(EThreadPriority NewPriority) override
		{
			// Not relevant.
		}

		void Suspend(bool bShouldPause) override
		{
			bIsSuspended = bShouldPause;
		}

		bool Kill(bool bShouldWait) override
		{
			FThreadManager::Get().RemoveThread(this);
			return true;
		}

		void WaitForCompletion() override
		{
			FThreadManager::Get().RemoveThread(this);
		}

		[[nodiscard]] ThreadType GetThreadType() const override
		{
			return ThreadType::Fake;
		}

	protected:
		bool CreateInternal(
			FRunnable* InRunnable,
			const FUtf8String& InThreadName,
			uint32_t InStackSize,
			EThreadPriority InThreadPri,
			uint64_t InThreadAffinityMask,
			EThreadCreateFlags InCreateFlags) override

		{
			ThreadName = InThreadName;
			ThreadAffinityMask = InThreadAffinityMask;

			SingleThreadRunnable = InRunnable->GetSingleThreadInterface();
			if (SingleThreadRunnable)
			{
				InRunnable->Init();

				Runnable = InRunnable;
			}
			return SingleThreadRunnable != nullptr;
		}
	};

	uint32_t FFakeThread::ThreadIdCounter = 0xffff;
}

/*-----------------------------------------------------------------------------
	FThreadManager
-----------------------------------------------------------------------------*/

FThreadManager::FThreadManager()
{
	// TODO
	// FCoreDelegates::OnParentPreFork.AddRaw(this, &FThreadManager::HandleOnParentPreFork);
}

FThreadManager::~FThreadManager()
{
	// TODO
	// FCoreDelegates::OnParentPreFork.AddRaw(this, &FThreadManager::HandleOnParentPreFork);
}

void FThreadManager::AddThread(uint32_t ThreadId, FRunnableThread* Thread)
{
	// TODO: Trace related
	// // Convert the thread's priority into an ordered value that is suitable
	// // for sorting. Note we're using higher values so as to not collide with
	// // existing trace data that's using TPri directly, and leaving gaps so
	// // values can be added in between should need be
	// int8 PriRemap[][2] = {
	// 	{ TPri_TimeCritical,		0x10 },
	// 	{ TPri_Highest,				0x20 },
	// 	{ TPri_AboveNormal,			0x30 },
	// 	{ TPri_Normal,				0x40 },
	// 	{ TPri_SlightlyBelowNormal,	0x50 },
	// 	{ TPri_BelowNormal,			0x60 },
	// 	{ TPri_Lowest,				0x70 },
	// };
	// static_assert(TPri_Num == UE_ARRAY_COUNT(PriRemap), "Please update PriRemap when adding/removing thread priorities. Many thanks.");
	// int32 SortHint = UE_ARRAY_COUNT(PriRemap);
	// for (auto Candidate : PriRemap)
	// {
	// 	if (Candidate[0] == Thread->GetThreadPriority())
	// 	{
	// 		SortHint = Candidate[1];
	// 		break;
	// 	}
	// }
	//
	// // Note that this must be called from thread being registered.
	// UE::Trace::ThreadRegister(*(Thread->GetThreadName()), Thread->GetThreadID(), SortHint);


	const bool bIsSingleThreadEnvironment = FPlatformProcess::SupportsMultithreading() == false;

	if (bIsSingleThreadEnvironment && Thread->GetThreadType() == FRunnableThread::ThreadType::Real)
	{
		assert(
			(ThreadId & FFakeThread::FakeIdReservedBit) == 0 &&
			"The thread ID  assigned by the kernel clashes with the bit reserved for identifying fake threads. Need to revisit the fake ID assignment algo.");
	}

	bool bAlreadyInThreadPool = false;
	{
		std::scoped_lock ScopedLock{ThreadsCritical};
		// Some platforms do not support TLS
		bAlreadyInThreadPool = Threads.contains(ThreadId);
		if (!bAlreadyInThreadPool)
		{
			Threads.emplace(ThreadId, Thread);
			OnThreadListModified();
		}
	}

	// Notify observers only about new threads
	if (!bAlreadyInThreadPool)
	{
		// TODO
		// ThreadEvent.Broadcast(ThreadId, Thread, EThreadEventType::Added);
	}
}

void FThreadManager::RemoveThread(FRunnableThread* Thread)
{
	std::optional<uint32_t> RemovedThreadId;
	{
		std::scoped_lock ScopedLock{ThreadsCritical};
		if (const auto ThreadIdIt = Threads.find(Thread->GetThreadID());
			ThreadIdIt != Threads.end())
		{
			RemovedThreadId.emplace(ThreadIdIt->first);
			// `ThreadId` can be invalidated after it
			Threads.erase(ThreadIdIt);
			OnThreadListModified();
		}
	}
	// notify observers only about existing threads
	if (RemovedThreadId)
	{
		// TODO: Notify
		// ThreadEvent.Broadcast(RemovedThreadId.GetValue(), Thread, EThreadEventType::Removed);
	}
}

void FThreadManager::Tick()
{
	if (const bool bIsSingleThreadEnvironment = FPlatformProcess::SupportsMultithreading() == false)
	{
		// QUICK_SCOPE_CYCLE_COUNTER(STAT_FSingleThreadManager_Tick);
		ForEachThread(
			[] (uint32_t ThreadId, FRunnableThread* Thread)
			{
				// Only fake and forkable threads are ticked by the ThreadManager
				if (Thread->GetThreadType() != FRunnableThread::ThreadType::Real)
				{
					Thread->Tick();
				}
			}
		);
	}
}

const FUtf8String& FThreadManager::GetThreadName(uint32_t ThreadId)
{
	static FUtf8String GameThreadName("GameThread");
	static FUtf8String RenderThreadName("RenderThread");

	if (ThreadId == GGameThreadId)
	{
		return GameThreadName;
	}

	if (ThreadId == GRenderThreadId)
	{
		return RenderThreadName;
	}

	return Get().GetThreadNameInternal(ThreadId);
}

void FThreadManager::ForEachThread(const std::function<void(uint32_t ThreadId, FRunnableThread* Thread)>& Func)
{
	std::scoped_lock ScopedLock{ThreadsCritical};
	// Threads can be added or removed while iterating over them, thus invalidating the iterator, so we iterate over the
	// copy of threads collection
	for (const FThreads ThreadsCopy = Threads;
		const std::pair<uint32_t, FRunnableThread*> Thread : ThreadsCopy)
	{
		Func(Thread.first, Thread.second);
	}
}

FThreadManager& FThreadManager::Get()
{
	static FThreadManager Singleton;
	return Singleton;
}

bool FThreadManager::CheckThreadListSafeToContinueIteration() const
{
	if (bIsThreadListDirty)
	{
		TINY_LOG(LogCore, ELogVerbosity::Error, "FThreadManager::Threads was modified during unsafe iteration. Iteration will be aborted.");
		return false;
	}

	return true;
}

void FThreadManager::OnThreadListModified()
{
	bIsThreadListDirty = true;
}

const FUtf8String& FThreadManager::GetThreadNameInternal(uint32_t ThreadId)
{
	static FUtf8String NoThreadName;
	std::scoped_lock ScopedLock{ThreadsCritical};
	if (const auto FountIt = Threads.find(ThreadId);
		FountIt != Threads.end())
	{
		return FountIt->second->GetThreadName();
	}
	return NoThreadName;
}

/*-----------------------------------------------------------------------------
	FRunnableThread
-----------------------------------------------------------------------------*/

uint32_t FRunnableThread::RunnableTlsSlot = FRunnableThread::GetTlsSlot();

uint32_t FRunnableThread::GetTlsSlot()
{
	assert(IsInGameThread());
	const uint32_t SlotIndex = FPlatformTLS::AllocTlsSlot();
	assert(FPlatformTLS::IsValidTlsSlot(SlotIndex));
	return SlotIndex;
}

FRunnableThread* FRunnableThread::Create(
	FRunnable* InRunnable,
	const FUtf8String& ThreadName,
	uint32_t InStackSize,
	EThreadPriority InThreadPri,
	uint64_t InThreadAffinityMask,
	EThreadCreateFlags InCreateFlags)
{
	assert(InRunnable &&"Needs a runnable object");
	bool bCreateRealThread = FPlatformProcess::SupportsMultithreading();

	FRunnableThread* NewThread = nullptr;

	if (bCreateRealThread)
	{
		assert(InRunnable);
		// Create a new thread object
		NewThread = FPlatformProcess::CreateRunnableThread();
	}
	else if (InRunnable->GetSingleThreadInterface())
	{
		// Create a fake thread when multithreading is disabled.
		NewThread = new FFakeThread();
	}

	if (NewThread)
	{
		SetupCreatedThread(NewThread, InRunnable, ThreadName, InStackSize, InThreadPri, InThreadAffinityMask, InCreateFlags);
	}

	return NewThread;
}

void FRunnableThread::SetupCreatedThread(
	FRunnableThread*& NewThread,
	FRunnable* InRunnable,
	const FUtf8String& ThreadName,
	uint32_t InStackSize,
	EThreadPriority InThreadPri,
	uint64_t InThreadAffinityMask,
	EThreadCreateFlags InCreateFlags)
{
	// Call the thread's create method

	if (bool bIsValid = NewThread->CreateInternal(
			InRunnable,
			ThreadName,
			InStackSize,
			InThreadPri,
			InThreadAffinityMask,
			InCreateFlags) )
	{
		assert(NewThread->Runnable);
		NewThread->PostCreate(InThreadPri);
	}
	else
	{
		// We failed to start the thread correctly so clean up
		delete NewThread;
		NewThread = nullptr;
	}
}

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
		FThreadManager::Get().RemoveThread(this);
	}
}

void FRunnableThread::SetTls()
{
	// Make sure it's called from the owning thread.
	assert( ThreadID == FPlatformTLS::GetCurrentThreadId() );
	assert( FPlatformTLS::IsValidTlsSlot(RunnableTlsSlot) );
	FPlatformTLS::SetTlsValue( RunnableTlsSlot, this );
	// FTaskTagScope::SetTagNone(); TODO: implement
}

void FRunnableThread::FreeTls()
{
	// Make sure it's called from the owning thread.
	assert( ThreadID == FPlatformTLS::GetCurrentThreadId() );
	assert( FPlatformTLS::IsValidTlsSlot(RunnableTlsSlot) );
	FPlatformTLS::SetTlsValue( RunnableTlsSlot, nullptr );
}

void FRunnableThread::PostCreate(EThreadPriority ThreadPriority)
{
	// romu: Does nothing for now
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
