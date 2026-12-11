#pragma once
#include <cstdint>
#include <cstdlib>
#include <type_traits>

#include "Platform.h"
#include "MemoryBase.h"
#include "PlatformMemory.h"

class FMalloc;

/**
 * Memory utilities
 */
struct FMemory
{
	/** Some allocators can be given hints to treat allocations differently depending on how the memory is used, it's lifetime etc. */
	enum class EAllocationHints : uint8_t
	{
		None = 0,
		Default,
		Temporary,
		SmallPool,

		Max
	};

	/** @name Memory functions (wrapper for FPlatformMemory) */

	static void* Memmove(void* Dest, const void* Src, size_t Count)
	{
		return FPlatformMemory::Memmove(Dest, Src, Count);
	}

	static int32_t Memcmp(const void* Buf1, const void* Buf2, size_t Count)
	{
		return FPlatformMemory::Memcmp(Buf1, Buf2, Count);
	}

	static void* Memset(void* Dest, uint8_t Char, size_t Count)
	{
		return FPlatformMemory::Memset(Dest, Char, Count);
	}

	static void* Memzero(void* Dest, size_t Count)
	{
		return FPlatformMemory::Memzero(Dest, Count);
	}

	static void* Memcpy(void* Dest, const void* Src, size_t Count)
	{
		return FPlatformMemory::Memcpy(Dest, Src, Count);
	}

	template<class T>
	static void* Memcpy(T& Dest, const T& Src)
	{
		static_assert(!std::is_pointer<T>::value, "For pointers use the three parameters functions");
		return Memcpy(&Dest, &Src, sizeof(T));
	}

    /**
     * Calls the C runtime malloc function
     */
    static void* SystemMalloc(size_t Size)
    {
        return ::malloc(Size);
    }

    /**
     * Calls the C runtime free function
     */
    static void SystemFree(void* Memory)
    {
        ::free(Memory);
    }

	/**
	* Set up TLS caches on the current thread. These are the threads that we can trim.
	*/
	MODULE_API static void SetupTLSCachesOnCurrentThread();

	/**
	* Clears the TLS caches on the current thread and disables any future caching.
	*/
	MODULE_API static void ClearAndDisableTLSCachesOnCurrentThread();

    /**
     * Allocates memory using the active memory allocator
     */
    MODULE_API static void* Malloc(size_t ByteCount, uint32_t AddressAlignment = DEFAULT_ALIGNMENT);

    /**
     * Reallocates a previously allocated block of memory using the active allocator
     */
    static void* Realloc(void* Original, uint32_t ByteCount, uint32_t AddressAlignment = DEFAULT_ALIGNMENT);

    /**
     * Frees a previously allocated block of memory
     */
    MODULE_API static void Free(void* Original);

    /**
     * The real internal size for a previously allocated block of memory
     */
    static size_t GetAllocSize(void* Original);

    /**
    * For some allocators this will return the actual size that should be requested to eliminate
    * internal fragmentation. The return value will always be >= ByteCount. This can be used to grow
    * and shrink containers to optimal sizes.
    * This call is always fast and threadsafe with no locking.
    */
    static size_t QuantizeSize(size_t ByteCount, uint32_t AddressAlignment = DEFAULT_ALIGNMENT);

    /**
    * Releases as much memory as possible. Must be called from the main thread.
    */
    MODULE_API static void Trim(bool bTrimThreadCaches = true);

private:
    static FMalloc* GetMalloc();
};
