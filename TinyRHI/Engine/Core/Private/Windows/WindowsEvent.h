#pragma once
#include "Windows/MinWindows.h"
#include "HAL/Event.h"

/**
 * Implements the Windows version of the FEvent interface.
 */
class FEventWin final
	: public FEvent
{
public:
	/** Default constructor. */
	FEventWin()
		: Event(nullptr)
		, ManualReset(false)
	{ }

	/** Virtual destructor. */
	~FEventWin() override
	{
		if (Event != nullptr)
		{
			CloseHandle(Event);
		}
	}

	// FEvent interface

	bool Create(const bool bIsManualReset /*= false*/) override
	{
		// Create the event and default it to non-signaled
		Event = CreateEvent(nullptr, bIsManualReset, 0, nullptr);
		ManualReset = bIsManualReset;

		return Event != nullptr;
	}

	bool IsManualReset() override
	{
		return ManualReset;
	}

	void Trigger() override;
	void Reset() override;
	bool Wait(uint32_t WaitTime, /*const*/ bool bIgnoreThreadIdleStats/* = false*/) override;
	
private:
	/** Holds the handle to the event. */
	HANDLE Event;

	/** Whether the signaled state of the event needs to be reset manually. */
	bool ManualReset;
};
