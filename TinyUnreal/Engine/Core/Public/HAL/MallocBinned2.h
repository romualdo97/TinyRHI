#pragma once
#include "MallocBinnedCommon.h"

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
class FMallocBinned2 : public TMallocBinnedCommon<FMallocBinned2, UE_MB2_MAX_SMALL_POOL_SIZE, UE_MB2_SMALL_POOL_COUNT>
{
	struct FFreeBlock;

public:
	struct FPoolTable;

	/**
	 * FPoolInfo points to a linked list of FFreeBlock's which represent a
	 * sequence of 1 or more free bins (of same size) that can be returned
	 * by FMallocBinned2::Malloc Initially a FPoolInfo it’s only associated
	 * to a single FFreeBlock of 2^16 bytes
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
			Unassigned = 0x3941, // This pool has not been assigned to a big allocation or group of small allocation
			FirstFreeBlockIsOSAllocSize = 0x17ea, // Assigned to a big allocation
			FirstFreeBlockIsPtr = 0xf317 // Assigned to a group of bins for small allocations
		};

		/**
		 * Number of allocated elements in this pool, when counts down to zero can free the entire pool
		 */
		uint16_t	Taken;

		/**
		 * TODO
		 */
		ECanary		Canary;

		/**
		 * Number of bytes allocated
		 */
		uint32_t	AllocSize;

		/**
		 * Pointer to first free memory in this pool or the OS Allocation Size in bytes if this allocation is not binned
		 */
		FFreeBlock* FirstFreeBlock;

		/**
		 * Pointer to the next pool, aka: next node in the singly linked list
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
		 * Updates the Head of the linked list to be this node, or update the Node->Next pointer of a given node,
		 * the passed pointer will be modified.
		 * e.g. given Head -> A and B.Link(Head)
		 * - `Head` will point to `B`
		 * - `B` will point to `A`
		 * - `B.PtrToPrevNext` will point to `AddressOf(Head)`
		 * - `A.PtrToPrevNext` will point to `AddressOf(B.Next)`
		 * Which is equivalent to Head -> B -> A
		 *
		 * @param Head A reference to the pointer that holds the head of the linked list or an arbitrary Node->Next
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
	};
};
