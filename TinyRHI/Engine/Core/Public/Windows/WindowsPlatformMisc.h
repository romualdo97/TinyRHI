#pragma once
#include "GenericPlatform/GenericPlatformMisc.h"

/**
 * Windows implementation of the misc OS functions
 **/
struct FWindowsPlatformMisc
	: public FGenericPlatformMisc
{
	/**
	* @return a description of all the groups in the current system and their affinities
	*/
	static MODULE_API const FProcessorGroupDesc& GetProcessorGroupDesc();
};

// Moved to HAL for better intellisense
// #if WINDOWS_USE_FEATURE_PLATFORMMISC_CLASS
// typedef FWindowsPlatformMisc FPlatformMisc;
// #endif
