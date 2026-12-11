#pragma once
#include "MallocBinnedCommon.h"
#include "Allocators/CachedOSPageAllocator.h"
#include "Platform.h"

#define UE_MB2_MAX_CACHED_OS_FREES (64)
#if PLATFORM_64BITS
#	define UE_MB2_MAX_CACHED_OS_FREES_BYTE_LIMIT (64*1024*1024)
#else
#	define UE_MB2_MAX_CACHED_OS_FREES_BYTE_LIMIT (16*1024*1024)
#endif

#define UE_MB2_LARGE_ALLOC					65536		// Alignment of OS-allocated pointer - pool-allocated pointers will have a non-aligned pointer

#if AGGRESSIVE_MEMORY_SAVING
#	define UE_MB2_MAX_SMALL_POOL_SIZE		(13104)		// Maximum bin size in SmallBinSizesInternal in cpp file
#	define UE_MB2_SMALL_POOL_COUNT			48
#else
#	define UE_MB2_MAX_SMALL_POOL_SIZE		(32768-16)	// Maximum bin size in SmallBinSizesInternal in cpp file
#	define UE_MB2_SMALL_POOL_COUNT			51
#endif

// Canary value used in FFreeBlock
// Unreal has some additional setting here for the fork and pre fork which is specific to linux servers
// Unreal Says: A constant value unless we're compiled with fork support in which case there are two values identifying whether the page
// was allocated pre- or post-fork
enum class EBlockCanary : uint8_t
{
	// Zero = 0x0, // Not clear why this is needed by FreeBundles
	Value = 0xe3
};

/**
 * Optimized virtual memory allocator. binned allocator, each allocation is a bin, bins are allocated in blocks 64kb,
 * Allocator contains 2 level caches for quick re-use of previously returned memory, first a thread local cache,
 * then a cache that is shared between all threads using a cache friendly and thread safe with non locking mechanism.
 */
class FMallocBinned2 : public TMallocBinnedCommon<FMallocBinned2, UE_MB2_SMALL_POOL_COUNT, UE_MB2_MAX_SMALL_POOL_SIZE>
{
	// struct FPoolInfo;
	struct FFreeBlock;
	struct FPoolList;
	struct FPoolTable;
	struct Private;
	friend class FMallocBinnedCommonUtils;
	friend class TMallocBinnedCommon;

public:
	/**
	 * Book-keeps the "availability" status of a range of memory of 2**16 bytes (if small allocation otherwise it holds the size of the large allocation),
	 * "available" means memory that can be used by any thread to satisfy a Malloc request,
	 * in other words, this tracks memory that is not owned by the thread local nor the thread shared caches
	 * nor the client code.
	 *
	 * Available memory is tracked using a linked list of FFreeBlock's which represent a
	 * sequence of 1 or more free bins (of same size) that can be returned
	 * by FMallocBinned2::Malloc. Initially a FPoolInfo it’s only associated
	 * to a single FFreeBlock of 2^16 bytes (if this tracks a block of bins for small allocations)
	 *
	 * Implemented as an asymmetric linked list,
	 * supports easy insertions at the front/beginning of the list
	 * or at a given node by providing a Node->Next pointer,
	 * as well as removals at arbitrary positions, e.g.:
	 * ```
	 * A.Link(Head); // Head -> A
	 * B.Link(Head); // Head -> B -> A
	 * C.Link(Head); // Head -> C -> B -> A
	 * B.Unlink();   // Head -> C -> A
	 * B.Link(A.Next)// Head -> C -> A -> B
	 * ```
	 * See https://stackoverflow.com/questions/30403209/what-is-the-need-for-asymmetric-linked-list
	 */
	struct FPoolInfo
	{
		/**
		 * Tracks if this pool is assigned to a big allocation (FirstFreeBlockIsOSAllocSize) or a ptr of small ones (FirstFreeBlockIsPtr)
		 */
		enum class ECanary : uint16_t
		{
			Unassigned = 0x3941, // This pool has not been assigned to a large allocation or group of small allocations
			FirstFreeBlockIsOSAllocSize = 0x17ea, // Assigned to a large allocation
			FirstFreeBlockIsPtr = 0xf317 // Assigned to a group of bins for small allocations
		};

		/**
		 * Number of allocated elements in this pool, when counts down to zero can free the entire pool
		 */
		uint16_t	Taken;

		/**
		 * A value used to detect if memory used to represent this pool has been modified unexpectedly (corrupted)
		 */
		ECanary		Canary;

		/**
		 * Only for large allocations, number of units of 16 bytes allocated
		 */
		uint32_t	AllocSize;

		/**
		 * Pointer to first free memory in this pool or the OS Allocation Size in bytes if this allocation is not binned
		 */
		FFreeBlock* FirstFreeBlock;

		/**
		 * Pointer to the next pool, aka: next node in the asymmetric linked list
		 */
		FPoolInfo*  Next;

		/**
		 * Unreal: Pointer to whichever pointer points to this pool.
		 * Points to the Head/Start pointer if this is the first node in the linked list,
		 * Otherwise, points to the address of the `Next` pointer in the previous node
		 * e.g. given the linked list `Head -> B -> A` the following is true:
		 * AddressOf(Head) == B.PtrToPrevNext and AddressOf(B.Next) == A.PtrToPrevNext
		 */
		FPoolInfo** PtrToPrevNext;

		MODULE_API FPoolInfo();

		/**
		 * Check if the canary of this pool equals the passed argument, crashes if not.
		 */
		void CheckCanary(ECanary ShouldBe) const;

		/**
		 * Update the canary (aka guard) of this pool
		 * @param ShouldBe The new canary value of this pool
		 * @param bPreexisting True if this pool is being freed (The piece of memory managed by this pool is all available)
		 * @param bGuaranteedToBeNew True if this pool has just been created
		 */
		void SetCanary(ECanary ShouldBe, bool bPreexisting, bool bGuaranteedToBeNew);

		/**
		 * Check if this pool has free bins
		 */
		[[nodiscard]] bool HasFreeBin() const;

		/**
		 * Remove a bin from the first FFreeBlock listed in the pool
		 */
		[[nodiscard]] void* AllocateBin();

		/**
		 * Updates the Head or an arbitrary Node->Next pointer of the linked list to be this node,
		 * the passed pointer will be modified. e.g. given Head -> A and B.Link(Head)
		 * - `Head` will point to `B`
		 * - `B` will point to `A`
		 * - `B.PtrToPrevNext` will point to `AddressOf(Head)`
		 * - `A.PtrToPrevNext` will point to `AddressOf(B.Next)`
		 * Which is equivalent to Head -> B -> A
		 *
		 * @param PrevNext A reference to the pointer that holds the head of the linked list or an arbitrary Node->Next
		 * ie a pointer to the `Next` field in the previous node, given a linked list `A -> Other`, assume `A.Next == PrevNext`
		 * the insertion will update the linked list to be `A -> this -> Other`
		 */
		MODULE_API void Link(FPoolInfo*& PrevNext);

		/**
		 * Remove this node from the `Next` chain of the linked list nodes
		 * e.g.
		 * Given Head -> A -> B and A.Unlink()
		 * - `B.PtrToPrevNext` will be AddressOf(Head)
		 * - `Head.Next` will be B
		 */
		MODULE_API void Unlink();

		/**
		 * Large Allocation Only, get the num of bytes requested for this large allocation
		 */
		[[nodiscard]] size_t GetOSRequestedBytes() const;

		/**
		 * Large Allocation Only, get the actual num of bytes allocated by the OS to fulfill this large allocation
		 */
		[[nodiscard]] size_t GetOsAllocatedBytes() const;

		/**
		 * Large Allocation Only, tracks the bytes that this pool will track
		 * @param InRequestedBytes The bytes requested
		 * @param InAllocatedBytes The bytes requested aligned to the allocation granularity
		 */
		void SetOSAllocationSizes(size_t InRequestedBytes, UPTRINT InAllocatedBytes);

	private:
		void ExhaustPoolIfNecessary();
	};

private:
	/**
	 * Information about a piece of free memory. i.e. memory that is available to fulfill a Malloc request
	 * it encodes a linear array of bins of the same size (for small allocations) or a single bin that was
	 * returned back from the thread caches
	 *
	 * The first 16 bytes (sizeof(FFreeBlock)) of the block (of 64KB) is the header of the block (or the pool) and
	 * will be preserved (never returned to client code), an allocation from this block will return the successive bins
	 * that are located after the header.
	 *
	 * When this object represents a single bin (that was returned back into the pool from the thread caches), the FFreeBlock
	 * itself can be returned to fulfill future allocations, which forces by design this object
	 * to not be bigger than 16 bytes (the min bin size for small allocations).
	 */
	struct FFreeBlock
	{
		/**
		 * Construct a free block of memory
		 * @param InPageSize The size of this block of memory, 64kb in windows if this is freshly created block, or the size of
		 * single bin if this represent a block that was returned to the allocator from the caches (thread local and thread shared)
		 * @param InBinSize The size of all bins in this block of memory
		 * @param InPoolIndex The pool index (in a given hash bucket) that is associated to this block of memory
		 * @param InCanary The default value of each byte in the block, used to track memory corruptions
		 */
		FFreeBlock(uint32_t InPageSize, uint16_t InBinSize, uint8_t InPoolIndex, EBlockCanary InCanary)
			: BinSize(InBinSize)
			, PoolIndex(InPoolIndex)
			, CanaryAndForkState(InCanary)
			, NextFreeBlock(nullptr)
		{
			assert(InPoolIndex < std::numeric_limits<uint8_t>::max() && InBinSize <= std::numeric_limits<uint16_t>::max());

			// How many bins are in this block? The remainder of the division is considered slack memory (a leftover that is not used)
			NumFreeBins = InPageSize / InBinSize;

			// If an extra 16 bytes doesn't fit in the slack memory of this block (16 byte is the min bin size and the sizeof(FFreeBlock))
			if (NumFreeBins * InBinSize + sizeof(FFreeBlock) > InPageSize)
			{
				NumFreeBins--; // Consume one of the free bins to use as the footer of this FFreeBlock
			}

			// NumFreeBins + SizeOfFooter must fit in a page
			assert(NumFreeBins * InBinSize + sizeof(FFreeBlock) <= InPageSize);
		}

		/**
		 * Num of available bins in this free block
		 */
		[[nodiscard]] uint32_t GetNumFreeBins() const
		{
			return NumFreeBins;
		}

		[[nodiscard]] void* AllocateBin()
		{
			--NumFreeBins;

			// This is a pointer to a whole 64KB block
			// - We go this path when returning a freshly allocated block of memory from the PageAllocator
			if (IsAligned(this, UE_MB2_LARGE_ALLOC))
			{
				// | ------- Page Size --------|
				// | BinA | BinB | BinC | BinD |
				// 0      1      2      3      4  <<< Location
				// Expression `(uint8_t*)this + UE_MB2_LARGE_ALLOC` would be location 4 in above diagram
				// - The block contains 4 bins of the same size
				// - As there's no slack memory in the block/page, NumFreeBins would be 3 before the initial call of this function (because of the subtraction in the constructor of this object)
				// - The subtraction at the start of this function will protect against returning BinA the first time that function gets called
				// - Expression `(NumFreeBins + 1)` is used to start returning after the header/start of the block i.e. first BinB, then BinC, then BinD
				// - BinA is the memory that holds the representation of this object
				return (uint8_t*)this + UE_MB2_LARGE_ALLOC - (NumFreeBins + 1) * BinSize;
			}

			// This is a pointer to a single bin within the 64KB block
			// We go this path when a block is returned to the allocator by means of FMalloc::Free and the returned
			// bin is no longer cached by the `thread local` nor the `thread shared` cache
			return (uint8_t*)this + (NumFreeBins * BinSize);
		}

		uint16_t BinSize;				// Size of the bins that this list points to
		uint8_t PoolIndex;				// Index of this pool

		// Normally this value just functions as a canary to detect invalid memory state.
		// When process forking is supported, it's still a canary, but it has two valid values.
		// One value is used pre-fork and one post-fork and the value is used to avoid freeing memory in pages shared with the parent process.
		EBlockCanary CanaryAndForkState;

		uint32_t NumFreeBins;          // Number of consecutive free bins here, at least 1.
		FFreeBlock*  NextFreeBlock;    // Next free block in another pool
	};

	/**
	 * A list of pools tracking memory that was returned to the client code by means of FMalloc::Malloc,
	 * this list is stored in a table where each entry represents a bin size, this way we classify pools by bin size.
	 */
	struct FPoolList
	{
		FPoolList() = default;

		/**
		 * Clear the head of the contained linked list
		 */
		void Clear();

		/**
		 * Check if there are pools contained in this list
		 */
		[[nodiscard]] bool IsEmpty() const;

		/**
		 * Get the first pool in the contained linked list
		 */
		[[nodiscard]] FPoolInfo& GetFrontPool();
		[[nodiscard]] const FPoolInfo& GetFrontPool() const;

		/**
		 * Link a new pool to the head of this linked list
		 * @param Pool The new head of the linked list
		 */
		void LinkToFront(FPoolInfo* Pool);

		/**
		 * Allocate a new block of free memory, associate it with a pool (in a hash bucket) and make the pool the new
		 * head of this linked list
		 * @param Allocator A reference to the allocator
		 * @param Table The table of pool lists containing this object
		 * @param InPoolIndex The index of the passed `Table` in the table of `FPoolLists`, this table has one entry per each supported bin size, this will be tracked by the FFreeBlock header
		 * @return The pool info associated to the freshly created block of free memory
		 */
		[[nodiscard]] FPoolInfo& PushNewPoolToFront(FMallocBinned2& Allocator, FPoolTable& Table, uint32_t InPoolIndex);

		/**
		 * Validate that all active pools have blocks of free memory that can be used, crashes if not
		 */
		void ValidateActivePools() const;

		/**
		 * Validate that exhausted pools don't have any block of free memory available
		 */
		void ValidateExhaustedPools() const;

	private:
		FPoolInfo* Front = nullptr; // Head of the asymmetric linked list of pools
	};

	/** An entry for a table "Pool vs BinSize", it tracks the bin size partitioning
	 * for the managed memory in a given pool. */
	struct FPoolTable
	{
		FPoolList ActivePools;
		FPoolList ExhaustedPools;
		uint32_t BinSize = 0;

		  // TODO
// #if UE_MB2_ALLOCATOR_STATS
// 		uint32 TotalUsedBins = 0;			// Used to calculated load factor, i.e.:
// 		uint32 TotalAllocatedBins = 0;		// used bins divided by total bins number in all allocated blocks
// 		uint32 TotalAllocatedMem = 0;
// #endif

		std::recursive_mutex Mutex; // Lock for when we need to update ActivePools or ExhaustedPools

		FPoolTable() = default;
	};

public:
	static bool IsOSAllocation(const void* Ptr)
	{
		return IsAligned(Ptr, UE_MB2_LARGE_ALLOC);
	}

	static FFreeBlock* GetPoolHeaderFromPointer(void* Ptr);

	// =========================================
	// FMalloc interface.
	// =========================================
public:
	FMallocBinned2();
	~FMallocBinned2() override = default;

	[[nodiscard]] void* Malloc(size_t Size, uint32_t Alignment) override;
	[[nodiscard]] void* Realloc(void* Ptr, size_t NewSize, uint32_t Alignment) override;
	void Free(void* Ptr) override;

	void Trim(bool bTrimThreadCaches) override;
	[[nodiscard]] size_t QuantizeSize(size_t Count, uint32_t Alignment) override;
	[[nodiscard]] bool GetAllocationSize(void* Ptr, size_t& SizeOut) override;
	[[nodiscard]] bool IsInternallyThreadSafe() const override;

	[[nodiscard]] const char* GetDescriptiveName() override;

	// =========================================
	// Internal implementation
	// =========================================
protected:
	static bool UseSmallAlloc(size_t Size, uint32_t Alignment); // Check if should use small or large malloc
	void* MallocInternal(size_t Size, uint32_t Alignment); // MallocInline in unreal
	void* MallocSelect(size_t Size, uint32_t Alignment, bool bUseSmallPool);  // Calls large or small malloc depending
	void* MallocSelect(size_t Size, uint32_t Alignment); // Calls large or small malloc depending on UseSmallMalloc()
	void* MallocExternalSmall(size_t Size, uint32_t Alignment);
	void* MallocExternalLarge(size_t Size, uint32_t Alignment);

	void* ReallocInternal(void* Ptr, size_t NewSize, uint32_t Alignment); // ReallocInline in unreal
	void* ReallocExternal(void* Ptr, size_t NewSize, uint32_t Alignment);

	void FreeInternal(void* Ptr); // FreeInline in unreal
	void FreeExternal(void* Ptr);

	// =========================================
	// Used by TMallocBinnedCommon
	// =========================================
private:
	static void* AllocateMetaDataMemory(size_t Size);
	static void FreeMetaDataMemory(void* Ptr, size_t Size);
	void FlushCurrentThreadCacheInternal(bool bNewEpochOnly = false);
	void FreeBundles(FBundleNode* Bundles, uint32_t PoolIndex);
	[[nodiscard]] uint32_t PoolIndexToBinSize(uint32_t PoolIndex) const;
	[[nodiscard]] bool GetSmallAllocationSize(void* Ptr, size_t& SizeOut) const;

	// =========================================
	// Canary
	// =========================================
private:
	void CanaryFail(const FFreeBlock* Block) const;
	void CanaryTest(const FFreeBlock* Block) const;

	// void DumpAllocatorStats(class FOutputDevice& Ar) override;

	// =========================================
	// Data
	// =========================================
private:
	/**
	 * A paged allocator, requests and returns memory from/to OS in big chunks and caches chunks that were freed
	 */
	TCachedOSPageAllocator<UE_MB2_MAX_CACHED_OS_FREES, UE_MB2_MAX_CACHED_OS_FREES_BYTE_LIMIT> CachedOSPageAllocator;

	/**
	 * Pool tables for different pool sizes, tracks the pools associated to a given bin size
	 */
	FPoolTable SmallPoolTables[UE_MB2_SMALL_POOL_COUNT];

	/**
	 * List of supported bin sizes
	 */
	static uint16_t SmallBinSizes[UE_MB2_SMALL_POOL_COUNT];

	/**
	 * Mapping of sizes to small table indices, divides the range [0, UE_MB2_MAX_SMALL_POOL_SIZE] in steps of 16 bytes,
	 * and associate to each step the upper nearest supported bin size.
	 */
	static uint8_t MemSizeToPoolIndex[1 + (UE_MB2_MAX_SMALL_POOL_SIZE >> UE_MBC_MIN_SMALL_POOL_ALIGNMENT_SHIFT)];

	/**
	 * The default value of available bins in a free block
	 */
	static constexpr EBlockCanary CurrentCanary = EBlockCanary::Value;

	/**
	 * The singleton instance of this object
	 */
	static FMallocBinned2* MallocBinned2;
};
