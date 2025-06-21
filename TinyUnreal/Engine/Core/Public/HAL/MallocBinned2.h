#pragma once
#include "MallocBinnedCommon.h"

#if AGGRESSIVE_MEMORY_SAVING
#	define UE_MB2_MAX_SMALL_POOL_SIZE		(13104)		// Maximum bin size in SmallBinSizesInternal in cpp file
#	define UE_MB2_SMALL_POOL_COUNT			48
#else
#	define UE_MB2_MAX_SMALL_POOL_SIZE		(32768-16)	// Maximum bin size in SmallBinSizesInternal in cpp file
#	define UE_MB2_SMALL_POOL_COUNT			51
#endif

#define UE_MB2_LARGE_ALLOC					65536		// Alignment of OS-allocated pointer - pool-allocated pointers will have a non-aligned pointer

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
class FMallocBinned2 : public TMallocBinnedCommon<FMallocBinned2, UE_MB2_MAX_SMALL_POOL_SIZE, UE_MB2_SMALL_POOL_COUNT>
{
	struct FFreeBlock;

public:
	struct FPoolTable;

	/**
	 * FPoolInfo points to a linked list of FFreeBlock's which represent a
	 * sequence of 1 or more free bins (of same size) that can be returned
	 * by FMallocBinned2::Malloc Initially a FPoolInfo it’s only associated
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
		 * Only for large allocations, number of bytes allocated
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

		FPoolInfo();

		/**
		 * Check if the canary of this pool equals the passed argument, crashes if not.
		 */
		void CheckCanary(ECanary ShouldBe) const;

		/**
		 * 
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
		void Link(FPoolInfo*& PrevNext);

		/**
		 * Remove this node from the `Next` chain of the linked list nodes
		 * e.g.
		 * Given Head -> A -> B and A.Unlink()
		 * - `B.PtrToPrevNext` will be AddressOf(Head)
		 * - `Head.Next` will be B
		 */
		void Unlink();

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
	// Forward declares.
	struct Private;

	/** Information about a piece of free memory. */
	struct FFreeBlock
	{
		/**
		 * A piece of memory that is free and available to fulfill a Malloc request, it encodes a linear array of bins
		 * of the same size (for small allocations) or a single large allocation, when this is a linear array of bins and
		 * there's only one element left in the block we return `this` object to fulfill the allocation, which forces this object
		 * to not be bigger than 16 bytes (the min alloc size for small allocations).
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
			NumFreeBins = InPageSize / InBinSize; // How many bins are in this block?
			if (NumFreeBins * InBinSize + sizeof(FFreeBlock) > InPageSize) // TODO confirm, Mark one bin as used, which will be used as header to track status of other bins in the block
			{
				NumFreeBins--;
			}
			assert(NumFreeBins * InBinSize + sizeof(FFreeBlock) <= InPageSize); // Size of all bind cannot be bigger than the size of a page
		}

		[[nodiscard]] uint32_t GetNumFreeBins() const
		{
			return NumFreeBins;
		}

		[[nodiscard]] void* AllocateBin()
		{
			--NumFreeBins;

			// This is a pointer to a whole 64KB block
			if (IsAligned(this, UE_MB2_LARGE_ALLOC))
			{
				return (uint8_t*)this + UE_MB2_LARGE_ALLOC - (NumFreeBins + 1) * BinSize;
			}

			// This is a pointer to a single bin within the 64KB block
			return (uint8_t*)this + (NumFreeBins * BinSize);
		}

		uint16_t BinSize;				// Size of the bins that this list points to
		uint8_t PoolIndex;				// Index of this pool

		// Normally this value just functions as a canary to detect invalid memory state.
		// When process forking is supported, it's still a canary but it has two valid values.
		// One value is used pre-fork and one post-fork and the value is used to avoid freeing memory in pages shared with the parent process.
		EBlockCanary CanaryAndForkState;

		uint32_t NumFreeBins;          // Number of consecutive free bins here, at least 1.
		FFreeBlock*  NextFreeBlock;    // Next free block in another pool
	};
};
