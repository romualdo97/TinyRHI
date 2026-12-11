#include "GenericPlatform/GenericPlatformMisc.h"
#include "HAL/TinyUnrealMemory.h"

namespace
{
	FProcessorGroupDesc InternalGetProcessorGroupDesc()
	{
		FProcessorGroupDesc Desc;
		Desc.NumProcessorGroups = 1;
		FMemory::Memset(Desc.ThreadAffinities, 0xFF, sizeof(Desc.ThreadAffinities));
		return Desc;
	}
}

const FProcessorGroupDesc& FGenericPlatformMisc::GetProcessorGroupDesc()
{
	static FProcessorGroupDesc Desc = InternalGetProcessorGroupDesc();
	return Desc;
}