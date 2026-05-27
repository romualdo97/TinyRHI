#pragma once

#include <cassert>
#include "HAL/Event.h"

/**
 * Fake event object used when running with only one thread.
 */
class FSingleThreadEvent final :
	public FEvent
{
	/** Flag to know whether this event has been triggered. */
	bool bTriggered;

	/** Should this event reset automatically or not. */
	bool bManualReset;

public:

	/** Default constructor. */
	FSingleThreadEvent()
		: bTriggered(false)
		, bManualReset(false)
	{ }

	// FEvent interface
	bool Create(const bool bIsManualReset /*= false*/) override
	{
		bManualReset = bIsManualReset;
		return true;
	}

	bool IsManualReset() override
	{
		return bManualReset;
	}

	void Trigger() override
	{
		bTriggered = true;
	}

	void Reset() override
	{
		bTriggered = false;
	}
	
	bool Wait(uint32_t WaitTime, const bool bIgnoreThreadIdleStats /*= false*/) override
	{
		// With only one thread it's assumed the event has been triggered
		// before Wait is called, otherwise it would end up waiting forever or always fail.
		assert(bTriggered);
		bTriggered = bManualReset;
		return true; 
	}
};