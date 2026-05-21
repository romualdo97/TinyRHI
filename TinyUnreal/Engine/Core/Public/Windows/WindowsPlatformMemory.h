#pragma once
#ifdef PLATFORM_WINDOWS
#include "GenericPlatform/GenericPlatformMemory.h"
#include "Platform.h"

// Prefetch
#define PLATFORM_CACHE_LINE_SIZE	64

/**
 * Interacts with Win32 memory functions
 */
struct FWindowsPlatformMemory : public FGenericPlatformMemory
{
    /**
     * Returns the active custom allocator, creates one if not previously done
     */
    MODULE_API static FMalloc* BaseAllocator();

    /**
     * @return platform specific memory constants.
     */
    MODULE_API static const FPlatformMemoryConstants& GetConstants();

    /**
     * Allocates pages from the OS.
     *
     * @param Size Size to allocate, not necessarily aligned
     *
     * @return OS allocated pointer for use by binned allocator
     */
    static void* BinnedAllocFromOS(size_t Size);

    /**
     * Returns pages allocated by BinnedAllocFromOS to the OS.
     *
     * @param Ptr pointer previously returned from BinnedAllocFromOS
     * @param Size size of the allocation previously passed to BinnedAllocFromOS
     */
    static void BinnedFreeToOS(void* Ptr, size_t Size);

private:
	static FMalloc* CreateAllocator(); // Unreal doesn't have this, which makes unreal not thread safe at FWindowsPlatformMemory::BaseAllocator()
};

// typedef FWindowsPlatformMemory FPlatformMemory; // Moved to HAL for better auto completion when auto including
#endif // PLATFORM_WINDOWS