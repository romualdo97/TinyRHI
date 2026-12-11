#pragma once
#include <cstdint>
#include <cstring>

#include "Platform.h"

class FMalloc;

/**
 * Struct used to hold common memory constants for all platforms.
 * These values don't change over the entire life of the executable.
 */
struct FGenericPlatformMemoryConstants
{
	/** The amount of actual physical memory, in bytes (needs to handle >4GB for 64-bit devices running 32-bit code). */
	uint64_t TotalPhysical = 0;

	/** The amount of virtual memory, in bytes. */
	uint64_t TotalVirtual = 0;

	/** The size of a physical page, in bytes. This is also the granularity for PageProtect(), commitment and properties (e.g. ability to access) of the physical RAM. */
	size_t PageSize = 0;

	/**
	 * Some platforms have advantages if memory is allocated in chunks larger than PageSize (e.g. VirtualAlloc() seems to have 64KB granularity as of now).
     * This value is the minimum allocation size that the system will use behind the scenes.
	 */
	size_t OsAllocationGranularity = 0;

	/** The size of a "page" in Binned2 malloc terms, in bytes. Should be at least 64KB. BinnedMalloc expects memory returned from BinnedAllocFromOS() to be aligned on BinnedPageSize boundary. */
	size_t BinnedPageSize = 0;

	/** This is the "allocation granularity" in Binned malloc terms, i.e. BinnedMalloc will allocate the memory in increments of this value. If zero, Binned will use BinnedPageSize for this value. */
	size_t BinnedAllocationGranularity = 0;

	/**
	 * Starting address for the available virtual address space.
	 * Can be used with AddressLimit to determine address space range for binned allocators
	 */
	size_t AddressStart = 0;

	/**
	 * An estimate of the range of addresses expected to be returned by BinnedAllocFromOS(). Binned
	 * Malloc will adjust its internal structures to make lookups for memory allocations O(1) for this range.
	 * It is ok to go outside this range, lookups will just be a little slower
	 */
	size_t AddressLimit = (size_t)0xffffffff + 1;

	/** Approximate physical RAM in GB; 1 on everything except PC. Used for "course tuning", like FPlatformMisc::NumberOfCores(). */
	size_t TotalPhysicalGB = 1;
};

typedef FGenericPlatformMemoryConstants FPlatformMemoryConstants;

/**
 * Common interface to interact with memory functions in the operating system
 */
struct FGenericPlatformMemory
{
	/** Which allocator is being used */
	enum class EMemoryAllocatorToUse : uint8_t
	{
		Binned2 // Newer binned malloc
	};

	/** Current allocator */
	MODULE_API static EMemoryAllocatorToUse AllocatorToUse;

    /**
     * Returns the active custom allocator, creates one if not previously done
     */
    static FMalloc* BaseAllocator();

    /**
     * @return platform specific memory constants.
     */
    static const FPlatformMemoryConstants& GetConstants();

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

    /** @name Memory functions */

    /** Copies count bytes of characters from Src to Dest. If some regions of the source
    * area and the destination overlap, memmove ensures that the original source bytes
    * in the overlapping region are copied before being overwritten.  NOTE: make sure
    * that the destination buffer is the same size or larger than the source buffer!
    */
    static void* Memmove(void* Dest, const void* Src, size_t Count)
    {
        return std::memmove(Dest, Src, Count);
    }

    static int32_t Memcmp(const void* Buf1, const void* Buf2, size_t Count)
    {
        return std::memcmp(Buf1, Buf2, Count);
    }

    static void* Memset(void* Dest, uint8_t Char, size_t Count)
    {
        return std::memset(Dest, Char, Count);
    }

    static void* Memzero(void* Dest, size_t Count)
    {
        return std::memset(Dest, 0, Count);
    }

    static void* Memcpy(void* Dest, const void* Src, size_t Count)
    {
        return std::memcpy(Dest, Src, Count);
    }
};
