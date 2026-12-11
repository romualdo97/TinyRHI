#pragma once
#include <cstdint>
#include <mutex>

/**
 * A cache for pages that are no longer used by the high-level allocator but which we don't
 * want to return to the OS yet (for future usage and avoid kernel calls), pages here don't need to be the same
 * size of an OS page (4KB), e.g. for MallocBinned2 a page is 64KB (16 OS pages).
 */
struct FCachedOSPageAllocator
{
protected:
	struct FFreePageBlock
	{
		void*  Ptr;
		size_t ByteSize;

		FFreePageBlock()
			: Ptr(nullptr)
			, ByteSize(0)
		{}
	};

	void* AllocateImpl(
		size_t Size,
		uint32_t CachedByteLimit,
		FFreePageBlock* First,
		FFreePageBlock* Last,
		uint32_t& FreedPageBlocksNum,
		size_t& CachedTotal,
		std::recursive_mutex* Mutex);

	void FreeImpl(
		void* Ptr,
		size_t Size,
		uint32_t NumCacheBlocks,
		uint32_t CachedByteLimit,
		FFreePageBlock* First,
		uint32_t& FreedPageBlocksNum,
		size_t& CachedTotal,
		std::recursive_mutex* Mutex,
		bool ThreadIsTimeCritical);

	void FreeAllImpl(
		FFreePageBlock* First,
		uint32_t& FreedPageBlocksNum,
		size_t& CachedTotal,
		std::recursive_mutex* Mutex);

	/**
	 * Check if the memory should be allocated and returned to the OS without caching
	 * @param Size The requested allocation size
	 * @param CachedByteLimit The max bytes that can be cached by this cache
	 * @return True if this is a big enough allocation (1/4 of the cache)
	 */
	static bool IsOSAllocation(size_t Size, uint32_t CachedByteLimit)
	{
		// CachedByteLimit is 64 * 1024 * 1024 (67108864MB = ~67MB) for MallocBinned2 when 64bits platforms
		// 67108864 / 4 = 16777216, so if the allocation is bigger than 16MB, we consider it an OS allocation,
		// in other words if an allocation takes one quarter of the total cache, we will do special treatment
		return Size > CachedByteLimit / 4; //(FPlatformMemory::BinnedPlatformHasMemoryPoolForThisSize(Size) || Size > CachedByteLimit / 4);
	}
};

/**
 * A paged allocator, a cache for big chunks of memory (> 64KB per page),
 * used to avoid kernel calls the high-level allocator is returning memory to the OS
 * @tparam NumCacheBlocks Max num of cached blocks
 * @tparam CachedByteLimit Max bytes that can be cached
 */
template <uint32_t NumCacheBlocks, uint32_t CachedByteLimit>
struct TCachedOSPageAllocator : private FCachedOSPageAllocator
{
	TCachedOSPageAllocator()
		: CachedTotal(0)
		, FreedPageBlocksNum(0)
	{
	}

	void* Allocate(size_t Size, uint32_t AllocationHint = 0, std::recursive_mutex* Mutex = nullptr)
	{
		return AllocateImpl(
			Size,
			CachedByteLimit,
			FreedPageBlocks,
			FreedPageBlocks + FreedPageBlocksNum,
			FreedPageBlocksNum,
			CachedTotal,
			Mutex);
	}

	void Free(void* Ptr, size_t Size, std::recursive_mutex* Mutex = nullptr, bool ThreadIsTimeCritical = false)
	{
		return FreeImpl(
			Ptr,
			Size,
			ThreadIsTimeCritical ? NumCacheBlocks * 2 : NumCacheBlocks,
			CachedByteLimit,
			FreedPageBlocks,
			FreedPageBlocksNum,
			CachedTotal,
			Mutex,
			ThreadIsTimeCritical);
	}

	void FreeAll(std::recursive_mutex* Mutex = nullptr)
	{
		return FreeAllImpl(
			FreedPageBlocks,
			FreedPageBlocksNum,
			CachedTotal,
			Mutex);
	}

	// Refresh cached os allocator if needed. Does nothing for this implementation
	void Refresh()
	{
	}

	void UpdateStats()
	{
	}

	[[nodiscard]] uint64_t GetCachedFreeTotal() const
	{
		return CachedTotal;
	}

	[[nodiscard]] uint64_t GetCachedImmediatelyFreeable() const
	{
		return GetCachedFreeTotal();
	}

	bool IsOSAllocation(size_t Size)
	{
		return FCachedOSPageAllocator::IsOSAllocation(Size, CachedByteLimit);
	}

	// TODO
	// void DumpAllocatorStats(class FOutputDevice& Ar)
	// {
	// 	Ar.Logf(TEXT("CachedOSPageAllocator = %fkb"), (double)GetCachedFreeTotal() / 1024.0);
	// }

private:
	/**
	 * Pointers to cached memory
	 */
	FFreePageBlock FreedPageBlocks[NumCacheBlocks * 2];

	/**
	 * Total bytes cached by this allocator
	 */
	size_t         CachedTotal;

	/**
	 * Num of page blocks cached, this is the total valid entries in the FreedPageBlocks fixed array cache
	 */
	uint32_t       FreedPageBlocksNum;
};
