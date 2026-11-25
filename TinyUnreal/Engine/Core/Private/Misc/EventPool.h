#pragma once

#include "Containers/LockFreeList.h"
#include "HAL/Event.h"

#ifndef USE_EVENT_POOLING
	#define USE_EVENT_POOLING 1
#endif

// Prefetch
#define PLATFORM_CACHE_LINE_SIZE	64

class FSafeRecyclableEvent  final: public FEvent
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

	virtual bool Create(bool bIsManualReset = false) override
	{
		// PRAGMA_DISABLE_DEPRECATION_WARNINGS
		return InnerEvent->Create(bIsManualReset);
		// PRAGMA_ENABLE_DEPRECATION_WARNINGS
	}

	virtual bool IsManualReset() override
	{
		return InnerEvent->IsManualReset();
	}

	virtual void Trigger() override
	{
		InnerEvent->Trigger();
	}

	virtual void Reset() override
	{
		InnerEvent->Reset();
	}

	virtual bool Wait(uint32 WaitTime, const bool bIgnoreThreadIdleStats = false) override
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
 * @param PoolType Specifies the type of pool.
 * @see FEvent
 */
template<EEventMode PoolType>
class TEventPool
{
private:
#if USE_EVENT_POOLING
	/** Holds the collection of recycled events. */
	TLockFreePointerListUnordered<FEvent, PLATFORM_CACHE_LINE_SIZE> Pool;
#endif
}