#include "HAL/Allocators/CachedOSPageAllocator.h"

#include <assert.h>

#include "HAL/PlatformMemory.h"
#include "HAL/TinyUnrealMemory.h"

void* FCachedOSPageAllocator::AllocateImpl(
	size_t Size,
	uint32_t CachedByteLimit,
	FFreePageBlock* First,
	FFreePageBlock* Last,
	uint32_t& FreedPageBlocksNum,
	size_t& CachedTotal,
	std::recursive_mutex* Mutex)
{
	if (!IsOSAllocation(Size, CachedByteLimit))
	{
		if (First != Last)
		{
			// Find a cache entry that matches exactly the requested size
			FFreePageBlock* Found = nullptr;
			for (FFreePageBlock* Block = First; Block != Last; ++Block)
			{
				// Look for exact matches first, these are aligned to the page size, so it should be quite common to hit these on small pages sizes
				if (Block->ByteSize == Size)
				{
					Found = Block;
					break;
				}
			}

			// Return the memory pointed by the cache entry
			if (Found)
			{
				void* Result = Found->Ptr; // Pointer to the cached memory
				assert(Result != nullptr); // OS memory allocation cache has been corrupted!
				CachedTotal -= Found->ByteSize; // Remove total bytes cached
				if (Found + 1 != Last) // Do nothing if this is the last item in the cache
				{
					// Fill the empty slot with items after the found entry
					FMemory::Memmove(Found, Found + 1, sizeof(FFreePageBlock) * ((Last - Found) - 1));
				}
				--FreedPageBlocksNum; // Reduce total used cache slots
				return Result;
			}

			// No cache entry found that matches the expected size, requesting memory from OS
			{
// #if UE_ALLOW_OSMEMORYLOCKFREE
// 				UE::TScopeUnlock ScopeUnlock(Mutex);
// #endif
// 				LLM_PLATFORM_SCOPE(ELLMTag::FMalloc);
				void* Ptr = FPlatformMemory::BinnedAllocFromOS(Size);
				if (Ptr)
				{
					return Ptr;
				}
			}

			// Request to OS failed, return all the memory that we have cached
			for (FFreePageBlock* Block = First; Block != Last; ++Block)
			{
				FPlatformMemory::BinnedFreeToOS(Block->Ptr, Block->ByteSize);
				Block->Ptr = nullptr;
				Block->ByteSize = 0;
			}
			FreedPageBlocksNum = 0;
			CachedTotal = 0;
		}
	}

	// Allocate from OS
	void* Ret = nullptr;
	{
// #if UE_ALLOW_OSMEMORYLOCKFREE
// 		UE::TScopeUnlock ScopeUnlock(Mutex);
// #endif
// 		LLM_PLATFORM_SCOPE(ELLMTag::FMalloc);
		Ret = FPlatformMemory::BinnedAllocFromOS(Size);
	}

	return Ret;
}

void FCachedOSPageAllocator::FreeImpl(
	void* Ptr,
	size_t Size,
	uint32_t NumCacheBlocks,
	uint32_t CachedByteLimit,
	FFreePageBlock* First,
	uint32_t& FreedPageBlocksNum,
	size_t& CachedTotal,
	std::recursive_mutex* Mutex,
	bool ThreadIsTimeCritical)
{
	// Big allocation are not cached (1/4 of CachedByteLimit which is ~16MB for 64bit systems)
	if (IsOSAllocation(Size, CachedByteLimit))
	{
// #if UE_ALLOW_OSMEMORYLOCKFREE
// 		UE::TScopeUnlock ScopeUnlock(Mutex);
// #endif
		FPlatformMemory::BinnedFreeToOS(Ptr, Size);
		return;
	}

	// Return oldest entry if cache limits are already reached
	while (FreedPageBlocksNum && // Any cache entry being used?
		(FreedPageBlocksNum >= NumCacheBlocks || // No available cache entries
		CachedTotal + Size > CachedByteLimit)) // Reached cached byte limit
	{
		// Remove the oldest one (which is the first entry)
		void* FreePtr = First->Ptr;
		size_t FreeSize = First->ByteSize;
		CachedTotal -= FreeSize;
		--FreedPageBlocksNum;
		if (FreedPageBlocksNum)
		{
			// Fill the empty gap
			FMemory::Memmove(First, First + 1, sizeof(FFreePageBlock) * FreedPageBlocksNum);
		}

		// Return memory to OS
		{
// #if UE_ALLOW_OSMEMORs
			FPlatformMemory::BinnedFreeToOS(FreePtr, FreeSize);
		}
	}

	// Cache the freed element
	First[FreedPageBlocksNum].Ptr      = Ptr;
	First[FreedPageBlocksNum].ByteSize = Size;

	// Update usage
	CachedTotal += Size;
	++FreedPageBlocksNum;
}

void FCachedOSPageAllocator::FreeAllImpl(
	FFreePageBlock* First,
	uint32_t& FreedPageBlocksNum,
	size_t& CachedTotal,
	std::recursive_mutex* Mutex)
{
	// Return everything to the OS
	FFreePageBlock* Last = First + FreedPageBlocksNum;
	for (FFreePageBlock* Block = First; Block != Last; ++Block)
	{
		FPlatformMemory::BinnedFreeToOS(Block->Ptr, Block->ByteSize);
		Block->Ptr = nullptr;
		Block->ByteSize = 0;
	}

	CachedTotal = 0;
	FreedPageBlocksNum = 0;

	// Unreal implementation
	// while (FreedPageBlocksNum)
	// {
	// 	// Remove the oldest one
	// 	void* FreePtr = First->Ptr;
	// 	size_t FreeSize = First->ByteSize;
	// 	CachedTotal -= FreeSize;
	// 	FreedPageBlocksNum--;
	// 	if (FreedPageBlocksNum)
	// 	{
	// 		FMemory::Memmove(First, First + 1, sizeof(FFreePageBlock) * FreedPageBlocksNum);
	// 	}
	// 	FPlatformMemory::BinnedFreeToOS(FreePtr, FreeSize);
	// }
}
