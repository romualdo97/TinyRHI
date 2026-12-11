#pragma once

#include "Containers/LockFreeList.h"
#include "HAL/Event.h"
#include "HAL/PlatformProcess.h"

#ifndef USE_EVENT_POOLING
	#define USE_EVENT_POOLING 1
#endif

// Prefetch
#define PLATFORM_CACHE_LINE_SIZE	64

class FSafeRecyclableEvent final : public FEvent
{
public:
	FEvent* InnerEvent;

	FSafeRecyclableEvent(FEvent* InInnerEvent)
		: InnerEvent(InInnerEvent)
	{
	}

	~FSafeRecyclableEvent() override
	{
		InnerEvent = nullptr;
	}

	bool Create(bool bIsManualReset = false) override // NOLINT(*-default-arguments)
	{
		// PRAGMA_DISABLE_DEPRECATION_WARNINGS
		return InnerEvent->Create(bIsManualReset);
		// PRAGMA_ENABLE_DEPRECATION_WARNINGS
	}

	bool IsManualReset() override
	{
		return InnerEvent->IsManualReset();
	}

	void Trigger() override
	{
		InnerEvent->Trigger();
	}

	void Reset() override
	{
		InnerEvent->Reset();
	}

	bool Wait(uint32_t WaitTime, const bool bIgnoreThreadIdleStats = false) override // NOLINT(*-default-arguments)
	{
		return InnerEvent->Wait(WaitTime, bIgnoreThreadIdleStats);
	}
};

/**
 * Template class for event pools.
 *
 * Events are expensive to create on most platforms. This pool allows for efficient
 * recycling of event instances that are no longer used. Events can have their signaled
 * state reset automatically or manually. The PoolType template parameter specifies
 * which type of events the pool managers.
 *
 * @tparam PoolType Specifies the type of pool.
 * @see FEvent
 */
template<EEventMode PoolType>
class TEventPool
{
public:
#if USE_EVENT_POOLING
	~TEventPool()
	{
		EmptyPool();
	}
#endif

	/**
	 * Gets an event from the pool or creates one if necessary.
	 *
	 * @return The event.
	 * @see ReturnToPool
	 */
	FEvent* GetEventFromPool()
	{
		return new FSafeRecyclableEvent(GetRawEvent());
	}

	/**
	 * Returns an event to the pool.
	 *
	 * @param Event The event to return.
	 * @see GetEventFromPool
	 */
	void ReturnToPool(FEvent* Event)
	{
		assert(Event);
		assert(Event->IsManualReset() == (PoolType == EEventMode::ManualReset));

		const FSafeRecyclableEvent* SafeEvent = static_cast<FSafeRecyclableEvent*>(Event);
		FEvent* InnerEvent = SafeEvent->InnerEvent;

		// Make sure the safe event can't be used anymore before returning the inner event to the pool
		// This will help trap use-after-free of events that can end up triggering events while they're in the pool
		// and causing issues for other pool users.
		delete SafeEvent;
		ReturnRawEvent(InnerEvent);
	}

	void EmptyPool()
	{
#if USE_EVENT_POOLING
		while (const FEvent* Event = Pool.Pop())
		{
			delete Event;
		}
#endif
	}

	/**
	* Gets a "raw" event (as opposite to `FSafeRecyclableEvent` handle returned by `GetEventFromPool`) from the pool or
	* creates one if necessary.
	* @see ReturnRaw
	*/
	FEvent* GetRawEvent()
	{
		FEvent* Event =
#if USE_EVENT_POOLING
			Pool.Pop();
#else
			nullptr;
#endif

		if (Event == nullptr)
		{
			// PRAGMA_DISABLE_DEPRECATION_WARNINGS
			Event = FPlatformProcess::CreateSynchEvent(PoolType == EEventMode::ManualReset);
			// PRAGMA_ENABLE_DEPRECATION_WARNINGS
		}

		assert(Event);

		// Event->AdvanceStats();

		return Event;
	}

	/**
	 * Returns a "raw" event to the pool.
	 * @see GetRaw
	 */
	void ReturnRawEvent(FEvent* Event)
	{
		assert(Event);

#if USE_EVENT_POOLING
		Event->Reset();
		Pool.Push(Event);
#else
		delete Event;
#endif
	}

private:
#if USE_EVENT_POOLING
	/** Holds the collection of recycled events. */
	TLockFreePointerListUnordered<FEvent, PLATFORM_CACHE_LINE_SIZE> Pool;
#endif
};
