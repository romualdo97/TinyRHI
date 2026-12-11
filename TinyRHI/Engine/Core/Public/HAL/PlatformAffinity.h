#pragma once

#ifdef PLATFORM_WINDOWS
#include "Windows/WindowsPlatformAffinity.h" // IWYU pragma: export
#endif

/**
 * Configure the affinity of a Runnable thread
 */
struct FThreadAffinity 
{
	/**
	 * The thread affinity to change to (can be 0 to keep previously set affinity mask)
	 */
	uint64_t ThreadAffinityMask = FPlatformAffinity::GetNoAffinityMask();

	/**
	 * The thread group to change to
	 */
	uint16_t ProcessorGroup = 0; 
};
