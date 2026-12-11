#pragma once
#include "Platform.h"
#include <cstdint>

struct FProcessorGroupDesc 
{
	static constexpr uint16_t MaxNumProcessorGroups = 16;
	uint64_t ThreadAffinities[MaxNumProcessorGroups] = {}; 
	uint16_t NumProcessorGroups = 0;
};

/**
 * Generic implementation for most platforms
 */
struct FGenericPlatformMisc
{
	/**
	* @return a description of all the groups in the current system and their affinities
	*/
	static MODULE_API const FProcessorGroupDesc& GetProcessorGroupDesc();
};