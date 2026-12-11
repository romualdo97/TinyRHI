#pragma once
#include <atomic>
#include <cstdint>
#include <limits>
#include <memory>

#include "Platform.h"

/**
 * Interface for waitable events.
 *
 * This interface has platform-specific implementations that are used to wait for another
 * thread to signal that it is ready for the waiting thread to do some work. It can also
 * be used for telling groups of threads to exit.
 *
 * Consider using FEventRef as a safer and more convenient alternative.
 */
class FEvent
{
public:

	/**
	 * Creates the event.
	 *
	 * Manually reset events stay triggered until reset.
	 * Named events share the same underlying event.
	 *
	 * @param bIsManualReset Whether the event requires manual resetting or not.
	 * @return true if the event was created, false otherwise.
	 */
	// UE_DEPRECATED(5.0, "Direct creation of FEvent is discouraged for performance reasons. Please use FPlatformProcess::GetSynchEventFromPool/ReturnSynchEventToPool.")
	virtual bool Create(bool bIsManualReset /*= false*/) = 0;

	/**
	 * Whether the signaled state of this event needs to be reset manually.
	 *
	 * @return true if the state requires manual resetting, false otherwise.
	 * @see Reset
	 */
	virtual bool IsManualReset() = 0;

	/**
	 * Triggers the event so any waiting threads are activated.
	 *
	 * @see IsManualReset, Reset
	 */
	virtual void Trigger() = 0;

	/**
	 * Resets the event to an untriggered (waitable) state.
	 *
	 * @see IsManualReset, Trigger
	 */
	virtual void Reset() = 0;

	/**
	 * Waits the specified amount of time for the event to be triggered.
	 *
	 * A wait time of MAX_uint32 is treated as infinite wait.
	 *
	 * @param WaitTime The time to wait (in milliseconds).
	 * @param bIgnoreThreadIdleStats If true, ignores ThreadIdleStats
	 * @return true if the event was triggered, false if the wait timed out.
	 */
	virtual bool Wait(uint32_t WaitTime, /*const*/ bool bIgnoreThreadIdleStats /*= false*/) = 0;
	
	/**
	 * Waits the specified amount of time for the event to be triggered.
	 *
	 * A wait time of MAX_uint32 is treated as infinite wait.
	 *
	 * @param WaitTime The time to wait (in milliseconds).
	 * @return true if the event was triggered, false if the wait timed out.
	 */
	virtual bool Wait(uint32_t WaitTime)
	{
		// romu: added to avoid default values in parameters of virtual methods
		return Wait(WaitTime, /*bIgnoreThreadIdleStats*/ false);
	}

	
	/**
	 * Waits an infinite amount of time for the event to be triggered.
	 *
	 * @return true if the event was triggered.
	 */
	bool Wait()
	{
		return Wait(std::numeric_limits<uint32_t>::max(), /*bIgnoreThreadIdleStats*/ false);
	}

	/** Default constructor. */
	FEvent()
		: EventId( 0 )
		, EventStartCycles( 0 )
	{}

	/** Virtual destructor. */
	virtual ~FEvent() = default;

	// DO NOT MODIFY THESE

	/** Advances stats associated with this event. Used to monitor wait->trigger history. */
	void AdvanceStats(); // romu: these are for instrumentation tooling, ignoring
	
protected:
	/** Sends to the stats a special messages which encodes a wait for the event. */
	void WaitForStats(); // romu: these are for instrumentation tooling, ignoring

	/** Send to the stats a special message which encodes a trigger for the event. */
	void TriggerForStats(); // romu: these are for instrumentation tooling, ignoring

	/** Resets start cycles to 0. */
	void ResetForStats(); // romu: these are for instrumentation tooling, ignoring

	/** Counter used to generate an unique id for the events. */
	static std::atomic<uint32_t> EventUniqueId;

	/** A unique id of this event. */
	uint32_t EventId;

	/** Greater than 0, if the event called wait. */
	std::atomic<uint32_t> EventStartCycles;
};

enum class EEventMode { AutoReset, ManualReset };

/**
 * RAII-style pooled `FEvent`
 *
 * non-copyable, non-movable
 */
class FEventRef final
{
public:
	MODULE_API explicit FEventRef(EEventMode Mode = EEventMode::AutoReset);

	MODULE_API ~FEventRef();

	FEventRef(const FEventRef&) = delete;
	FEventRef& operator=(const FEventRef&) = delete;
	FEventRef(FEventRef&& Other) = delete;
	FEventRef& operator=(FEventRef&& Other) = delete;

	FEvent* operator->() const
	{
		return Event;
	}

	[[nodiscard]] FEvent* Get() const
	{
		return Event;
	}

private:
	FEvent* Event;
};

/**
 * RAII-style shared and pooled `FEvent`
 */
class FSharedEventRef final
{
public:
	MODULE_API explicit FSharedEventRef(EEventMode Mode = EEventMode::AutoReset);

	FEvent* operator->() const
	{
		return Ptr.get();
	}

	// Support intrusive TOptional state
	// constexpr static bool bHasIntrusiveUnsetOptionalState = true;
	// using IntrusiveUnsetOptionalStateType = FSharedEventRef;

	// romu: This is used to allow ptr == (size_t)-1 if an instance of `FIntrusiveUnsetOptionalState` is passed
	// explicit FSharedEventRef(FIntrusiveUnsetOptionalState Tag)
	// 	: Ptr(Tag)
	// {}
	// bool operator==(FIntrusiveUnsetOptionalState Tag) const
	// {
	// 	return Ptr == Tag;
	// }

private:
	std::shared_ptr<FEvent> Ptr;
};