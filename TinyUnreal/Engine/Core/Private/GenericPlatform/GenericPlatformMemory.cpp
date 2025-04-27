#include "GenericPlatform/GenericPlatformMemory.h"
#include "CoreLogs.h"
#include "Logging/Log.h"

const FPlatformMemoryConstants& FGenericPlatformMemory::GetConstants()
{
    TINY_LOG(LogMemory, ELogVerbosity::Error, "FGenericPlatformMemory::GetConstants() not implemented on this platform");
    static FPlatformMemoryConstants MemoryConstants;
    return MemoryConstants;
}

void* FGenericPlatformMemory::BinnedAllocFromOS(size_t Size)
{
    TINY_LOG(LogMemory, ELogVerbosity::Error, "FGenericPlatformMemory::BinnedAllocFromOS() not implemented on this platform");
    return nullptr;
}

void FGenericPlatformMemory::BinnedFreeToOS(void* Ptr, size_t Size)
{
    TINY_LOG(LogMemory, ELogVerbosity::Error, "FGenericPlatformMemory::BinnedFreeToOS() not implemented on this platform");
}
