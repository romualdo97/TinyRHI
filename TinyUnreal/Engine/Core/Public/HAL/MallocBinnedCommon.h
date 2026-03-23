#pragma once

#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstdint>
#include <mutex>
#include <vector>

#include "CoreLogs.h"
#include "HAL/PlatformTLS.h"
#include "Logging/Log.h"
#include "Math/UnrealMathUtility.h"
#include "MemoryBase.h"
#include "Templates/MemoryOps.h"
#include "Templates/AlignmentTemplates.h"

// TABLE OF CONTENT
// 1. General defines
// 		Description: Constants to configure the allocator
// 2. FMallocBinnedCommonBase
// 		Description: Container types and fields related to metadata for
//		tracking memory that has been returned to the allocator (memory owned by the thread local cache or the thread shared cache)
// 		A. FBundleNode
//			Description: Tracks a bin that has been returned to the allocator
//		B. FPtrToPoolMapping
//			Description: Subdivides the virtual memory in different buckets, used to implement a hash table
//		C. FBundle
//			Description: Memory that was returned to the allocator by client code using Free, and now will be owned by a cache
// 		D. FFreeBlockList
//			Description: Manages free bundles in a thread local cache

#define AGGRESSIVE_MEMORY_SAVING 1 // TODO: Move to cmake
#if AGGRESSIVE_MEMORY_SAVING
#	define UE_DEFAULT_GMallocBinnedBundleSize			8192
#else
#	define UE_DEFAULT_GMallocBinnedBundleSize			65536
#endif

#if !defined(UE_DEFAULT_GMallocBinnedPerThreadCaches)
#	define UE_DEFAULT_GMallocBinnedPerThreadCaches			0
#endif
// #	define UE_DEFAULT_GMallocBinnedPerThreadCaches		1

#define UE_DEFAULT_GMallocBinnedAllocExtra				32
#define UE_DEFAULT_GMallocBinnedBundleCount				64
#define UE_DEFAULT_GMallocBinnedMaxBundlesBeforeRecycle	8

#if UE_MBC_ALLOW_RUNTIME_TWEAKING
extern CORE_API int32 GMallocBinnedPerThreadCaches;
extern CORE_API int32 GMallocBinnedBundleSize;
extern CORE_API int32 GMallocBinnedBundleCount;
extern CORE_API int32 GMallocBinnedAllocExtra;
extern CORE_API int32 GMallocBinnedMaxBundlesBeforeRecycle;
#else
#	define GMallocBinnedPerThreadCaches					UE_DEFAULT_GMallocBinnedPerThreadCaches
#	define GMallocBinnedBundleSize						UE_DEFAULT_GMallocBinnedBundleSize
#	define GMallocBinnedBundleCount						UE_DEFAULT_GMallocBinnedBundleCount
#	define GMallocBinnedAllocExtra						UE_DEFAULT_GMallocBinnedAllocExtra
#	define GMallocBinnedMaxBundlesBeforeRecycle			UE_DEFAULT_GMallocBinnedMaxBundlesBeforeRecycle
#endif	//~UE_MBC_ALLOW_RUNTIME_TWEAKING

#define UE_MBC_MIN_SMALL_POOL_ALIGNMENT					16	// Minimum alignment of bins
#define UE_MBC_MIN_SMALL_POOL_ALIGNMENT_SHIFT			4	// Alignment of bins, expressed as a shift
#define UE_MBC_MAX_SMALL_POOL_ALIGNMENT					256 // Maximum alignment of bins

typedef size_t UPTRINT;

/**
 * Base class from which different binned implementations will extend from, Tiny unreal
 * only support MallocBinned2 currently, but unreal has Binned1, Binned2, Binned3 and BinnedGPU.
 */
class FMallocBinnedCommonBase : public FMalloc
{
public:
    /**
     * A bundle node represents memory that was previously returned to the allocator by FMalloc::Free()
     * and it's now cached by the local thread cache or by the global recycler (a cache shared by
     * multiple threads but uses a lock free and cache friendly algorithm), the purpose of these caches is to serve
     * subsequent similar allocations faster without potentially blocking other threads.
     * Unreal Says: This needs to be small enough to fit inside the
     * smallest allocation handled by MallocBinned2\3 (16 bytes), hence the union.
     */
    struct FBundleNode
    {
        /**
         * For each bin size supported by the allocator, there's a chain (linked list) of bundle nodes, this field represents
         * the next node in the linked list
         */
        FBundleNode* NextNodeInCurrentBundle;

        union
        {
            /** NextBundle ptr is valid when node is stored in FFreeBlockList in a thread-local list of reusable allocations. */
            FBundleNode* NextBundle;

            /** Count is valid when node is stored in global recycler and caches the number of nodes in the list formed by NextNodeInCurrentBundle. */
            uint32_t Count;
        };
    };

    static_assert(
        sizeof(FBundleNode) <= UE_MBC_MIN_SMALL_POOL_ALIGNMENT,
        "Bundle nodes must fit into the smallest block size");

protected:
    /**
     * Metadata used to retrieve/calculate the given pool, pool page and hash bucket that is tracking
     * the "availability" status of the pointed memory.
     * Every chunk of memory that can be returned by FMalloc::Malloc()
     * is associated and tracked by a given pool (FPoolInfo), every pool is contained in a pool page (a big array of pool infos),
     * and every pool page is tracked by a hash bucket (hash table)
     */
    struct FPtrToPoolMapping
    {
        FPtrToPoolMapping() = default;

        explicit FPtrToPoolMapping(uint32_t InPageSize, uint64_t InNumPoolsPerPage, uint64_t AddressBase, uint64_t AddressLimit)
        {
            Init(InPageSize, InNumPoolsPerPage, AddressBase, AddressLimit);
        }

        /**
         * Initializes the metadata object
         * @param InPageSize Is the size of a page according to the binned allocator,
         * in windows this is 2**16 (the allocation granularity), instead of the page
         * size (2**11), so the allocator page size encompasses multiple OS virtual memory pages
         * @param InNumPoolsPerPage How many pools fir in one allocator page size (sizeof(FPoolInfo) / AllocatorPageSize)
         * @param AddressBase Usually zero, unreal makes this non zero in nintendo, why? sounds interesting
         * @param AddressLimit Usually the total physical memory rounded up to the next power of two, this is used
         * to calculate the num of hash buckets depending on the installed physical memory
         */
        void Init(uint32_t InPageSize, uint64_t InNumPoolsPerPage, uint64_t AddressBase, uint64_t AddressLimit)
        {
            // How many bits do we need to encode the index of a pool in a pool page (an array of FPoolInfo objects)
            const uint64_t PoolPageToPoolBitShift = FPlatformMath::CeilLogTwo64(InNumPoolsPerPage);

            // How many bits are used to address a byte in a page of memory that can be returned by FMalloc::Malloc()
            PtrToPoolPageBitShift = FPlatformMath::CeilLogTwo64(InPageSize);

            // Right shift that will be applied to a pointer
            HashKeyShift = PtrToPoolPageBitShift + PoolPageToPoolBitShift;

            // Mask the bits encoding the pool index
            PoolMask = (1ull << PoolPageToPoolBitShift) - 1;

            // Calculate the max num of hash buckets depending on the total available physical memory
            MaxHashBuckets = FPlatformMath::RoundUpToPowerOfTwo64(AddressLimit - AddressBase) >> HashKeyShift;

            // Usually zero
            AddressSpaceBase = AddressBase;
        }

        void GetHashBucketAndPoolIndices(const void* InPtr, uint32_t& OutBucketIndex, UPTRINT& OutBucketCollision, uint32_t& OutPoolIndex) const
        {
            // The numeric value of the pointer to the "managed memory" is used to track to which
            // pool, pool page and hash bucket a given managed address is associated.
            // Assuming:
            // InPageSize = 2 ** 16
            // InNumPoolsPerPage = 2**16/sizeof(FPoolInfo) = 2**16/32
            // AddressBase = 0
            // AddressLimit = 4GB
            // The numeric value of the pointer would be interpreted as a number NHPB, where each letter represents
            // a sequence of binary digits as follows:
            // B: (B)yte offset in a page of "managed addresses", 16 bits in windows
            // P: Index of a (P)ool in a pool page (A pool page is an array of pools), 11bits based on above assumptions
            // this allows a number between [0, 2**11-1] = [0, 2048 - 1]
            // H: index of a (H)ash bucket of the hash table, this number is calculated
            // dynamically depending on the available physical memory
            // - For 1 GB of memory creates 8 hash buckets
            // - For 4 GB of memory creates 32 hash buckets
            // - For 128GB of memory creates 1024 hash buckets
            // N: If N != 0, it means that the operating system assigned a memory range outside of the physical memory range
            // which is possible given how virtual memory for an operating system process works, given the
            // "managed address" 0HPB and 1HPB, we say that both addresses collide into the same hash bucket
            // of the hash table, more generally XHBP collides with YHBP if X and Y are different.
            // the max theoretical number of collision for a given bucket si 2**(NumOfBits(NHBP) - NumOfBits(HBP)),
            // which for a 64 bit computer and accepting above assumptions would be 2**(64-32), fortunately this is just
            // theoretical and operating system assigns memory close
            // 4GB = 0b00000000'00000000'00000000'00000001'00000000'00000000'00000000'00000000
            // MaxN= 0b11111111'11111111'11111111'11111111

            // Managed Address: An address that the allocator manages, when client code request memory this memory is returned,

            assert((UPTRINT)InPtr >= AddressSpaceBase);
            const UPTRINT Ptr = (UPTRINT)InPtr - AddressSpaceBase;
            OutBucketCollision = Ptr >> HashKeyShift;
            OutBucketIndex = uint32_t(OutBucketCollision & (MaxHashBuckets - 1));
            OutPoolIndex = uint32_t((Ptr >> PtrToPoolPageBitShift) & PoolMask);
        }

        [[nodiscard]] uint64_t GetMaxHashBuckets() const
        {
            return MaxHashBuckets;
        }

    private:
        /** Shift to apply to a pointer to get the reference from the indirect tables */
        uint64_t PtrToPoolPageBitShift = 0;

        /** Shift required to get required hash table key. */
        uint64_t HashKeyShift = 0;

        /** Used to mask off the bits that have been used to lookup the indirect table */
        uint64_t PoolMask = 0;

        // PageSize dependent constants
        uint64_t MaxHashBuckets = 0;

        // Base address for any virtual allocations. Can be non 0 on some platforms
        uint64_t AddressSpaceBase = 0;
    };

private:
    /**
     * A wrapper around a singly linked list of FBundleNode objects,
     * it counts how many nodes does the linked list has and exposes operations to push or pop the current head
     * of the list.
     */
    struct FBundle
    {
        /** Resets this singly linked list */
        void Reset()
        {
            Head = nullptr;
            Count = 0;
        }

        /** Push a new head into the linked list, it will also clear the NextBundle/Count union part of the node object */
        void PushHead(FBundleNode* Node)
        {
            Node->NextNodeInCurrentBundle = Head;
            Node->NextBundle = nullptr;
            Head = Node;
            ++Count;
        }

        /** Pops the head of the linked list */
        FBundleNode* PopHead()
        {
            FBundleNode* Result = Head;

            Count--;
            Head = Head->NextNodeInCurrentBundle;
            return Result;
        }

        FBundleNode* Head = nullptr; // Head of the singly linked list
        uint32_t     Count = 0; // Num of nodes chained in the linked list
    };

protected:
    /**
     * A list of pointers to memory blocks that were returned to the allocator by client code calling FMalloc::Free,
     * this cache holds two "bundles" of cache, a "partial" and a "full" bundle, both bundles have a limit of num of nodes
     * and total memory tracked through all the nodes in the bundle,
     * if one or both of the limits is reached, the bundle is considered full, when both bundles are full the cache is
     * considered full and no more elements can be pushed into it.
     */
    struct FFreeBlockList
	{
        /**
         * Tries to push a pointer to managed memory into this cache
         * @param InPtr A pointer to a chunk of memory managed by the allocator
         * @param InPoolIndex The index of this pool in the pool by bin size table
         * @param InBinSize The size of the bin used to satisfy malloc request
         * @return True if the ptr was pushed into this cache, false otherwise
         */
        [[nodiscard]] bool PushToFront(void* InPtr, uint32_t InPoolIndex, uint32_t InBinSize)
		{
			assert(InPtr);

			if ((PartialBundle.Count >= (uint32_t)GMallocBinnedBundleCount) |
			    (PartialBundle.Count * InBinSize >= (uint32_t)GMallocBinnedBundleSize))
			{
				if (FullBundle.Head)
				{
					return false;
				}
				FullBundle = PartialBundle;
				PartialBundle.Reset();
			}
			PartialBundle.PushHead((FBundleNode*)InPtr);
			return true;
		}

        /**
         * Check if this cache is full
         * @param InPoolIndex The index of this pool in the pool by bin size table
         * @param InBinSize The size of the bin used to satisfy malloc request
         * @return True if the bundle is not full, false if the full bundle exists and the partial bundle is already full
         */
        [[nodiscard]] bool CanPushToFront(uint32_t InPoolIndex, uint32_t InBinSize) const
		{
			return
                !((!!FullBundle.Head) &
			    ((PartialBundle.Count >= (uint32_t)GMallocBinnedBundleCount) |
			     (PartialBundle.Count * InBinSize >= (uint32_t)GMallocBinnedBundleSize)));
		}

        /**
         * Returns the first element from the cache
         * @param InPoolIndex The index of this pool in the pool by bin size table
         * @return A pointer to a bin that can be used to satisfy a FMalloc::Malloc request
         */
        void* PopFromFront(uint32_t InPoolIndex)
		{
			if ((!PartialBundle.Head) & (!!FullBundle.Head))
			{
				PartialBundle = FullBundle;
				FullBundle.Reset();
			}
			return PartialBundle.Head ? PartialBundle.PopHead() : nullptr;
		}

        /**
         * Tries to recycle the FullBundle, if that fails, the FullBundle linked list it's returned for freeing
         * @tparam T A GlobalRecycler type that shares a list of re-usable memory for multiple threads to re-use,
         * it uses a lock-free and cache friendly algorithm.
         * @param InPoolIndex The index of this pool in the pool by bin size table
         * @param InGlobalRecycler The global recycler object
         * @return A linked list of cached memory (the full bundle) if the ptrs cannot be recycled by the global recycler
         */
        template <class T>
		FBundleNode* RecycleFull(uint32_t InPoolIndex, T& InGlobalRecycler)
		{
			FBundleNode* Result = nullptr;
			if (FullBundle.Head)
			{
				FullBundle.Head->Count = FullBundle.Count; // Cache the num of nodes in the linked list in the first node of the chain
				if (!InGlobalRecycler.PushBundle(InPoolIndex, FullBundle.Head))
				{
					Result = FullBundle.Head;
					Result->NextBundle = nullptr; // Reset the union
				}
				FullBundle.Reset();
			}
			return Result;
		}

        /**
         * Obtains a new partial bundle from the global recycler, does nothing if this cache already has a partial node
         * @tparam T A GlobalRecycler type that shares a list of re-usable memory for multiple threads to re-use,
         * it uses a lock-free and cache friendly algorithm.
         * @param InPoolIndex The index of this pool in the pool by bin size table
         * @param InGlobalRecycler The global recycler object
         * @return True if a partial bundle already existed or if a new one was obtained successfully from the global recycler
         */
        template <class T>
		bool ObtainPartial(uint32_t InPoolIndex, T& InGlobalRecycler)
		{
			if (!PartialBundle.Head)
			{
				PartialBundle.Count = 0;
				PartialBundle.Head = InGlobalRecycler.PopBundle(InPoolIndex); // Obtain a full bundle from the GlobalRecycler
				if (PartialBundle.Head)
				{
					PartialBundle.Count = PartialBundle.Head->Count; // Extract the num of nodes in the linked list
					PartialBundle.Head->NextBundle = nullptr; // Clear the union
					return true;
				}
				return false;
			}
			return true;
		}

        /**
         * Pops all the bundles from this cache and links them together
         * @param InPoolIndex The pool index (in a pool page) that tracks the availability of this range of memory
         * @return A linked list of bundles `PartialBundle -> FullBundle` or `FullBundle`
         */
        FBundleNode* PopBundles(uint32_t InPoolIndex)
		{
			FBundleNode* Partial = PartialBundle.Head;
			if (Partial)
			{
				PartialBundle.Reset();
				Partial->NextBundle = nullptr; // Clear the union
			}

			FBundleNode* Full = FullBundle.Head;
			if (Full)
			{
				FullBundle.Reset();
				Full->NextBundle = nullptr; // Clear the union
			}

			FBundleNode* Result = Partial;
			if (Result)
			{
				Result->NextBundle = Full;
			}
			else
			{
				Result = Full;
			}

			return Result;
		}

	private:
		FBundle PartialBundle; // Bundle in this cache
		FBundle FullBundle; // Previous partial until it got full-ed
	};

    static void OutOfMemory(uint64_t Size, uint32_t Alignment = 0)
	{
		// This is expected not to return
		// FPlatformMemory::OnOutOfMemory(Size, Alignment);
        assert(false);
	}

    FPtrToPoolMapping PtrToPoolMapping; // Used to map a bin ptr to their respective pool info
	uint64_t NumPoolsPerPage = 0; // Number of AllocType::FPoolInfo per allocator page (64kg)
	std::recursive_mutex ExternalAllocMutex; // Recursive mutex to protect bins represented as FFreeBlock objects (which are available for any thread to use)

	std::atomic<uint64_t> MemoryTrimEpoch{ 0 }; // Last time that we tried to flush as mush memory as possible from all local thread caches (and return it to OS)

	static uint32_t OsAllocationGranularity; // The minimum memory allocation size allowed by the operating system (4 kb == 2**12 bytes on windows), used for large allocations (which are not binned) and for metadata
    static uint32_t BinnedTlsSlot; // The ThreadLocalStorage slot index used by this allocator
};

/**
* Unreal creates this templated class to share types for MallocBinned1, MallocBinned2 and MallocBinned3
*/
template <class AllocType, int32_t NumSmallPools, int32_t MaxSmallPoolSize>
class TMallocBinnedCommon : public FMallocBinnedCommonBase
{
	friend class FMallocBinnedCommonUtils;

	static constexpr int32_t NUM_SMALL_POOLS     = NumSmallPools; // All different "small" bin sizes (in bytes) supported by the allocator
	static constexpr int32_t MAX_SMALL_POOL_SIZE = MaxSmallPoolSize; // Biggest size (in bytes) from the set of "small" bin sizes

	/**
	 * Doubly linked list node, Represents a hash bucket of the hash table
	 * used for retrieving allocation book keeping information.
	 * The number of buckets created is dependent on page size and physical installed memory
	 * (Unreal refers to this last as virtual address high\low hints)
	 * each bucket maps a given range of memory addresses
	 */
	struct FPoolHashBucket
	{
		UPTRINT			 				BucketIndex; // The ptr to a managed chunk of memory reinterpreted as a size_t number, stored to fix collisions when we have multiple bucket nodes in the same bucket
		typename AllocType::FPoolInfo* 	FirstPool; // A sequential array of pool info objects, we refer to this as a pool page, the num of pools is OsAllocationGranularity/sizeof(FPoolInfo) which in Windows is 2**16/32 == 2048 == 2**11
		FPoolHashBucket* 				Prev; // Prev node of the doubly linked list, itself if this is the only node in the list, when the linked list has multiple elements it means that multiple keys collided into the same bucket
		FPoolHashBucket* 				Next; // Next node of the doubly linked list, itself if this is the only node in the list, when the linked list has multiple elements it means that multiple keys collided into the same bucket

		FPoolHashBucket()
		{
			BucketIndex = 0; // Used to handle keys that collided into the same bucket
			FirstPool = nullptr; // This array will be initialized dinamically when required
			Prev = this; // Itself for a list of 1 node
			Next = this; // Itself for a list of 1 node
		}

		void Link(FPoolHashBucket* After)
		{
			After->Prev = Prev;
			After->Next = this;
			Prev->Next = After;
			this->Prev = After;
		}

		void Unlink()
		{
			Next->Prev = Prev;
			Prev->Next = Next;
			Prev = this;
			Next = this;
		}
	};

protected:

	struct Internal
	{
		using PoolInfo = typename AllocType::FPoolInfo;

		/**
		* Gets the PoolInfo for a large block memory address. If no valid info exists one is created.
		* In windows each pool tracks 2**16 bytes (OsAllocationGranularity)
		*/
		static PoolInfo* GetOrCreatePoolInfo(AllocType& Allocator, void* InPtr, typename PoolInfo::ECanary Kind)
		{
			/**
			* Creates an array of PoolInfo structures for tracking allocations.
			*/
			auto CreatePoolArray = [&Allocator](uint64_t NumPools)
				{
					// NumPools is OsAllocationGranularity / sizeof(PoolInfo) for small allocations
					// each PoolInfo is used to track a big range of memory addresses (OsAllocationGranularity)
					// a pool info tracks memory that can be used to satisfy requests from any thread
					// using a linked list of FFreeBlock oobjects
					const uint64_t PoolArraySize = NumPools * sizeof(PoolInfo);

					void* Result = Allocator.AllocateMetaDataMemory(PoolArraySize);
					// UE_MBC_UPDATE_STATS(PoolInfoMemory += PoolArraySize);

					if (!Result)
					{
						Allocator.ExternalAllocMutex.unlock(); // Unlock the mutex now as OutOfMemory won't return
						OutOfMemory(PoolArraySize); // OutOfMemory is fatal and does not return
					}

					DefaultConstructItems<PoolInfo>(Result, NumPools); // NumPools == 2048
					return reinterpret_cast<PoolInfo*>(Result);
				};

			uint32_t  BucketIndex; // Buckets are laid out in memory as a tighly packed sequence of FPoolHashBucket, a buckef can have multiple nodes when there's collision
			UPTRINT   BucketIndexCollision; // A number used to distinguish the index of this node in a given bucket, useful when there's collision
			uint32_t  PoolIndex; // For a given node in a bucket, the index of the pool in the pool page
			Allocator.PtrToPoolMapping.GetHashBucketAndPoolIndices(InPtr, BucketIndex, BucketIndexCollision, PoolIndex);

			// The first node of a given bucket
			FPoolHashBucket* FirstBucket = &Allocator.HashBuckets[BucketIndex];
			FPoolHashBucket* Collision = FirstBucket;
			do
			{
				// Create a PoolPage if not existent yet
				if (!Collision->FirstPool)
				{
					Collision->BucketIndex = BucketIndexCollision; // Store a collision index number to distinguish different nodes in the same bucket
					Collision->FirstPool = CreatePoolArray(Allocator.NumPoolsPerPage); // Create the pool page
					Collision->FirstPool[PoolIndex].SetCanary(Kind, false, true);
					return &Collision->FirstPool[PoolIndex]; // Return the pool that will track the received key (bin ptr)
				}

				// Differentiate this node in the bucket's linked list
				if (Collision->BucketIndex == BucketIndexCollision)
				{
					Collision->FirstPool[PoolIndex].SetCanary(Kind, false, false);
					return &Collision->FirstPool[PoolIndex]; // Return the pool that will track the received key (bin ptr)
				}

				Collision = Collision->Next; // Check next node in the bucket
			} while (Collision != FirstBucket); // Reached initial element no more buckets in Allocator.HashBucket

			// Create a new hash bucket entry
			if (!Allocator.HashBucketFreeList)
			{
				// Create an extra bunch of buckets for usage in Allocator.HashBuckets
				Allocator.HashBucketFreeList = reinterpret_cast<FPoolHashBucket*>(Allocator.AllocateMetaDataMemory(AllocType::OsAllocationGranularity));
				// UE_MBC_UPDATE_STATS(HashMemory += AllocType::OsAllocationGranularity);

				// Link all elements in the recently allocated buckets into a doubly linked list
				for (UPTRINT i = 0, n = AllocType::OsAllocationGranularity / sizeof(FPoolHashBucket); i < n; ++i)
				{
					Allocator.HashBucketFreeList->Link(new (Allocator.HashBucketFreeList + i) FPoolHashBucket());
				}
			}

			FPoolHashBucket* NextFree = Allocator.HashBucketFreeList->Next;
			FPoolHashBucket* NewBucket = Allocator.HashBucketFreeList;

			// Remove the head from the doubly linked list
			NewBucket->Unlink();

			if (NextFree == NewBucket)
			{
				NextFree = nullptr; // No more elements in the doubly linked list, nullify so we create a new bunch of buckets next time this is required
			}
			Allocator.HashBucketFreeList = NextFree;

			if (!NewBucket->FirstPool)
			{
				NewBucket->FirstPool = CreatePoolArray(Allocator.NumPoolsPerPage); // Create a new PoolPage
				NewBucket->FirstPool[PoolIndex].SetCanary(Kind, false, true);
			}
			else
			{
				NewBucket->FirstPool[PoolIndex].SetCanary(Kind, false, false);
			}

			NewBucket->BucketIndex = BucketIndexCollision; // Set the node collision identifier

			// Link a new node into the bucket represented by FirstBucket
			FirstBucket->Link(NewBucket);

			// Return the pool that will track the passed key (key == ptr to managed memory == ptr to a bin)
			return &NewBucket->FirstPool[PoolIndex];
		}

		/**
		 * Finds the PoolInfo that traks the availability status of the bin pointed by InPtr
		 */
		static PoolInfo* FindPoolInfo(AllocType& Allocator, void* InPtr)
		{
			uint32_t BucketIndex; // Index of the bucket in the buckets array
			UPTRINT  BucketIndexCollision; // Identifies different hash nodes that collide in the same bucket
			uint32_t PoolIndex; // The index of the pool info in the pool page array
			Allocator.PtrToPoolMapping.GetHashBucketAndPoolIndices(InPtr, BucketIndex, BucketIndexCollision, PoolIndex);

			// The first hash node in the bucket that owns the memory pointed by InPtr
			FPoolHashBucket* FirstBucket = &Allocator.HashBuckets[BucketIndex];
			FPoolHashBucket* Collision = FirstBucket;
			do
			{
				// Identify the which of the hash nodes in the bucket own the memory pointed by InPtr
				if (Collision->BucketIndex == BucketIndexCollision)
				{
					return &Collision->FirstPool[PoolIndex];
				}

				Collision = Collision->Next;
			} while (Collision != FirstBucket);

			return nullptr;
		}
	};

	/**
	* A thread local cache of FreeBlock's that we have returned to the allocator, in this context the managed memory
	* is reinterpreted as a FBundleNode which is a pointer to a bin, when the pointer is not cached the memory is
	* is reinterpreted as a FFreeBlock (A FFreeBlock is sequential array of one or bins of the same size that are uncached).
	*/
	struct FPerThreadFreeBlockLists
	{
		static FPerThreadFreeBlockLists* Get() // TSAN_SAFE
		{
#if GMallocBinnedPerThreadCaches
			// Romu: Get the bins that were returned to this thread local cache,
			// when client code returns memory to the allocator (via Free), the returned bin is
			// held by this thread local container, afterward if the same thread request a bin of similar size
			// the bin will be fetched from this cache
			FPerThreadFreeBlockLists* ThreadSingleton =
					FPlatformTLS::IsValidTlsSlot(BinnedTlsSlot) ?
						static_cast<FPerThreadFreeBlockLists*>(FPlatformTLS::GetTlsValue(BinnedTlsSlot)):
						nullptr;

			// Unreal Says:
			// If the current thread doesn't have the Lock, we can't return the TLS cache for being used on the current thread as we risk racing with another thread doing trimming.
			// This can only happen in such a scenario.
			//
			//  FMemory::MarkTLSCachesAsUnusedOnCurrentThread(); <----- Romu: this potentially starts a trim
			//  Node->Event->Wait(); <----- UNSAFE to use the TLS cache by its owner thread but can happen when the wait implementation allocates or frees something.
			//  FMemory::MarkTLSCachesAsUsedOnCurrentThread();
			if (ThreadSingleton && ThreadSingleton->bLockedByOwnerThread)
			{
				return ThreadSingleton;
			}
#endif

			return nullptr;
		}

		static void SetTLS()
		{
			assert(FPlatformTLS::IsValidTlsSlot(BinnedTlsSlot));
			FPerThreadFreeBlockLists* ThreadSingleton = static_cast<FPerThreadFreeBlockLists*>(FPlatformTLS::GetTlsValue(BinnedTlsSlot)); // NOLINT(*-use-auto)
			if (!ThreadSingleton)
			{
				// Initialize the object that will handle the local thread cache
				const int64_t TLSSize = Align(sizeof(FPerThreadFreeBlockLists), AllocType::OsAllocationGranularity); // AllocGranularity here is 2*12 == 4096

				ThreadSingleton = new (AllocType::AllocateMetaDataMemory(TLSSize)) FPerThreadFreeBlockLists();
				// UE_MBC_UPDATE_STATS(TLSMemory.fetch_add(TLSSize, std::memory_order_relaxed)); TODO

				assert(ThreadSingleton);
				ThreadSingleton->bLockedByOwnerThread = true;
				// Romu: Why is the lock being acquired after modifying the critical section? 
				// code is safe as other cores won't be able to see the newly instanced FPerThreadFreeBlockLists as
				// RegisterThreadFreeBlockLists has not been called yet, which is the function that exposes this object to other threads (for trimming operations)
				// and the object ThreadSingleton carries a dependency into RegisterThreadFreeBlockLists(ThreadSingleton) so they cannot be re-ordered
				
				// Romu [Incorrect]: Lock below is safe here after the above line (that modified the "critical region")
				// because it's implemented using an Acquire semantic which means that instructions above
				// won't be reordered after the instruction below (by the processor or compiler), this is safe on MCA (multi-copy atomic)
				// architectures like x86_64 (Which guarantees that when a write is visible to one thread other than its originating thread,
				// it is visible to all other threads), in other words, when a write reaches main memory and becomes visible to another thread
				// it also means that the write is visible to all other threads
				// however this code feels kind of risky on non-MCA systems like some specific ARM or PowerPC architectures
				// maybe this is safe though because the MemoryTrimEpoch is zero and this object will be accessed by other threads only when trimming
				// or not risky? try to validate somehow
				ThreadSingleton->Lock();
				FPlatformTLS::SetTlsValue(BinnedTlsSlot, ThreadSingleton);
				RegisterThreadFreeBlockLists(ThreadSingleton);
			}
		}

		static void UnlockTLS()
		{
			FPerThreadFreeBlockLists* ThreadSingleton = reinterpret_cast<FPerThreadFreeBlockLists*>(FPlatformTLS::GetTlsValue(BinnedTlsSlot));
			if (ThreadSingleton)
			{
				ThreadSingleton->bLockedByOwnerThread = false;
				ThreadSingleton->Unlock();
			}
		}

		static void LockTLS()
		{
			FPerThreadFreeBlockLists* ThreadSingleton = reinterpret_cast<FPerThreadFreeBlockLists*>(FPlatformTLS::GetTlsValue(BinnedTlsSlot));
			if (ThreadSingleton)
			{
				ThreadSingleton->Lock();
				ThreadSingleton->bLockedByOwnerThread = true;
			}
		}

		static void ClearTLS()
		{
			assert(FPlatformTLS::IsValidTlsSlot(BinnedTlsSlot));
			FPerThreadFreeBlockLists* ThreadSingleton = reinterpret_cast<FPerThreadFreeBlockLists*>(FPlatformTLS::GetTlsValue(BinnedTlsSlot));
			if (ThreadSingleton)
			{
				const int64_t TLSSize = Align(sizeof(FPerThreadFreeBlockLists), AllocType::OsAllocationGranularity);
				// UE_MBC_UPDATE_STATS(TLSMemory.fetch_sub(TLSSize, std::memory_order_relaxed)); TODO

				UnregisterThreadFreeBlockLists(ThreadSingleton);
				ThreadSingleton->bLockedByOwnerThread = false;
				ThreadSingleton->Unlock();
				ThreadSingleton->~FPerThreadFreeBlockLists(); // romu: Destructor after unlock, otherwise the mutex would be nullified before unlocking?

				AllocType::FreeMetaDataMemory(ThreadSingleton, TLSSize);
			}
			FPlatformTLS::SetTlsValue(BinnedTlsSlot, nullptr);
		}

		void* Malloc(uint32_t InPoolIndex)
		{
			return FreeLists[InPoolIndex].PopFromFront(InPoolIndex);
		}

		bool Free(void* InPtr, uint32_t InPoolIndex, uint32_t InBinSize)
		{
			return FreeLists[InPoolIndex].PushToFront(InPtr, InPoolIndex, InBinSize);
		}

		// return true if a pointer can be pushed
		[[nodiscard]] bool CanFree(uint32_t InPoolIndex, uint32_t InBinSize) const
		{
			return FreeLists[InPoolIndex].CanPushToFront(InPoolIndex, InBinSize);
		}

		// returns a bundle that needs to be freed if it can't be recycled
		template <class T>
		FBundleNode* RecycleFullBundle(uint32_t InPoolIndex, T& InGlobalRecycler)
		{
			return FreeLists[InPoolIndex].RecycleFull(InPoolIndex, InGlobalRecycler);
		}

		// returns true if we have anything to pop
		template <class T>
		bool ObtainRecycledPartial(uint32_t InPoolIndex, T& InGlobalRecycler)
		{
			return FreeLists[InPoolIndex].ObtainPartial(InPoolIndex, InGlobalRecycler);
		}

		FBundleNode* PopBundles(uint32_t InPoolIndex)
		{
			return FreeLists[InPoolIndex].PopBundles(InPoolIndex);
		}

		void Lock()
		{
			Mutex.lock();
		}

		bool TryLock()
		{
			return Mutex.try_lock();
		}

		void Unlock()
		{
			Mutex.unlock();
		}

		//
		/**
		 * Update epoch representing last time that local thread memory got flushed
		 * UE says: should only be called from inside the Lock.
		 * @param NewEpoch The FMallocBinnedCommonBase::MemoryTrimEpoch
		 * @return True if the thread local cache can be flushed, this is only possible if the NewEpoch is bigger then
		 * the last trim epoch of the tread local cache
		 */
		bool UpdateEpoch(uint64_t NewEpoch)
		{
			if (MemoryTrimEpoch >= NewEpoch)
			{
				return false;
			}

			MemoryTrimEpoch = NewEpoch;
			return true;
		}

#if UE_MBC_ALLOCATOR_STATS
	public:
		int64_t AllocatedMemory = 0;
#endif

	private:
		std::mutex Mutex;
		uint64_t MemoryTrimEpoch = 0; // Last epoch that thread local cache was flushed
		FFreeBlockList FreeLists[NUM_SMALL_POOLS];
		bool bLockedByOwnerThread = false;
	};

	static std::recursive_mutex& GetFreeBlockListsRegistrationMutex()
	{
		static std::recursive_mutex FreeBlockListsRegistrationMutex;
		return FreeBlockListsRegistrationMutex;
	}

	static std::vector<FPerThreadFreeBlockLists*>& GetRegisteredFreeBlockLists()
	{
		static std::vector<FPerThreadFreeBlockLists*> RegisteredFreeBlockLists;
		return RegisteredFreeBlockLists;
	}

	static void RegisterThreadFreeBlockLists(FPerThreadFreeBlockLists* FreeBlockLists)
	{
		// NOALLOC_SCOPE_CYCLE_COUNTER(STAT_FMallocBinned_RegisterThreadFreeBlockLists);
		std::scoped_lock Lock(GetFreeBlockListsRegistrationMutex());
		GetRegisteredFreeBlockLists().push_back(FreeBlockLists);
	}

	static void UnregisterThreadFreeBlockLists(FPerThreadFreeBlockLists* FreeBlockLists)
	{
		//NOALLOC_SCOPE_CYCLE_COUNTER(STAT_FMallocBinned_UnregisterThreadFreeBlockLists);
		std::scoped_lock Lock(GetFreeBlockListsRegistrationMutex());

		std::vector<FPerThreadFreeBlockLists*>& FreeBlocks = GetRegisteredFreeBlockLists();
		auto BlockPosition = std::find(FreeBlocks.begin(), FreeBlocks.end(), FreeBlockLists);
		FreeBlocks.erase(BlockPosition);
		// UE_MBC_UPDATE_STATS(ConsolidatedMemory.fetch_add(FreeBlockLists->AllocatedMemory, std::memory_order_relaxed)); // TODO
	}

	void AllocateHashBuckets()
	{
		const uint64_t MaxHashBuckets = PtrToPoolMapping.GetMaxHashBuckets();
		const uint64_t HashAllocSize = Align(MaxHashBuckets * sizeof(FPoolHashBucket), OsAllocationGranularity); // When 128GB of physical memory 1024 * 32 = 32768 bytes and alignment is 4096
		HashBuckets = reinterpret_cast<FPoolHashBucket*>(AllocType::AllocateMetaDataMemory(HashAllocSize));
		// UE_MBC_UPDATE_STATS(HashMemory += HashAllocSize); // TODO
		assert(HashBuckets);

		DefaultConstructItems<FPoolHashBucket>(HashBuckets, MaxHashBuckets);
	}

	// Malloc interface

	void SetupTLSCachesOnCurrentThread() override
	{
		//NOALLOC_SCOPE_CYCLE_COUNTER(STAT_FMallocBinned_SetupTLSCachesOnCurrentThread);

		if (/*!UE_MBC_ALLOW_RUNTIME_TWEAKING &&*/ !GMallocBinnedPerThreadCaches)
		{
			return;
		}

		if (!FPlatformTLS::IsValidTlsSlot(BinnedTlsSlot))
		{
			BinnedTlsSlot = FPlatformTLS::AllocTlsSlot();
		}

		assert(FPlatformTLS::IsValidTlsSlot(BinnedTlsSlot));
		FPerThreadFreeBlockLists::SetTLS();
	}

	void ClearAndDisableTLSCachesOnCurrentThread() override
	{
		if (/*!UE_MBC_ALLOW_RUNTIME_TWEAKING &&*/ !GMallocBinnedPerThreadCaches)
		{
			return;
		}

		reinterpret_cast<AllocType*>(this)->FlushCurrentThreadCacheInternal();
		FPerThreadFreeBlockLists::ClearTLS();
	}

	void MarkTLSCachesAsUsedOnCurrentThread() override
	{
		//NOALLOC_SCOPE_CYCLE_COUNTER(STAT_FMallocBinned_MarkTLSCachesAsUsedOnCurrentThread);

		if (/*!UE_MBC_ALLOW_RUNTIME_TWEAKING &&*/ !GMallocBinnedPerThreadCaches)
		{
			return;
		}

		FPerThreadFreeBlockLists::LockTLS();
	}

	void MarkTLSCachesAsUnusedOnCurrentThread() override
	{
		//NOALLOC_SCOPE_CYCLE_COUNTER(STAT_FMallocBinned_MarkTLSCachesAsUnusedOnCurrentThread);

		if (/*!UE_MBC_ALLOW_RUNTIME_TWEAKING &&*/ !GMallocBinnedPerThreadCaches)
		{
			return;
		}

		// Will only flush if memory trimming epoch has been bumped while the thread was active.
		const bool bNewEpochOnly = true;
		reinterpret_cast<AllocType*>(this)->FlushCurrentThreadCacheInternal(bNewEpochOnly);
		FPerThreadFreeBlockLists::UnlockTLS();
	}

	size_t QuantizeSizeCommon(size_t ByteCount, uint32_t Alignment, const AllocType& Alloc) const
	{
		static_assert(DEFAULT_ALIGNMENT <= UE_MBC_MIN_SMALL_POOL_ALIGNMENT, "DEFAULT_ALIGNMENT is assumed to be zero"); // used below
		assert(FMath::IsPowerOfTwo(Alignment));

		size_t SizeOut;
		if ((ByteCount <= MAX_SMALL_POOL_SIZE) & (Alignment <= UE_MBC_MIN_SMALL_POOL_ALIGNMENT)) // one branch, not two
		{
			SizeOut = Alloc.PoolIndexToBinSize(BoundSizeToPoolIndex(ByteCount, Alloc.MemSizeToPoolIndex));
			assert(SizeOut >= ByteCount);
			return SizeOut;
		}

		// TODO: Handle big allocations
		return 0;
	}

	[[nodiscard]] uint32_t BoundSizeToPoolIndex(size_t Size, const uint8_t(&MemSizeToPoolIndex)[1 + (MAX_SMALL_POOL_SIZE >> UE_MBC_MIN_SMALL_POOL_ALIGNMENT_SHIFT)]) const
	{
		// MAX_SMALL_POOL_SIZE >> UE_MBC_MIN_SMALL_POOL_ALIGNMENT_SHIFT
		// How many times is 2 ^ UE_MBC_MIN_SMALL_POOL_ALIGNMENT_SHIFT == 16 is contained
		// into MAX_SMALL_POOL_SIZE, which is equivalent to MAX_SMALL_POOL_SIZE / (2 ^ UE_MBC_MIN_SMALL_POOL_ALIGNMENT_SHIFT)
		// and also is the number of elements in the array MemSizeToPoolIndex[]

		// For any Size it returns the index:
		// 0		-> 0
		// [1,  16] -> 1
		// [17, 32] -> 2
		// [33, 48] -> 3
		// etc...
		// Meaning that any allocation between 1 and 16 goes to the first entry in the MemSizeToPoolIndex table,
		// between 17 and 32 goes to the second and so on, each index here represents a range of sizes
		const uint64_t Index = ((Size + UE_MBC_MIN_SMALL_POOL_ALIGNMENT - 1) >> UE_MBC_MIN_SMALL_POOL_ALIGNMENT_SHIFT);
		assert(Index <= (MAX_SMALL_POOL_SIZE >> UE_MBC_MIN_SMALL_POOL_ALIGNMENT_SHIFT)); // and it should be in the table

		// Now convert the size (encoded in the index) to a specific PoolIndex in one of the hash buckets
		const uint32_t PoolIndex = uint32_t(MemSizeToPoolIndex[Index]);
		assert(PoolIndex < NUM_SMALL_POOLS);
		return PoolIndex;
	}

	[[nodiscard]] bool PromoteToLargerBin(size_t& Size, uint32_t& Alignment, const AllocType& Alloc) const
	{
		// Try to promote our allocation request to a larger bin with a matching natural alignment
		// if requested alignment is larger than UE_MBC_MIN_SMALL_POOL_ALIGNMENT but smaller than UE_MBC_MAX_SMALL_POOL_ALIGNMENT
		// so we don't do a page allocation with a lot of memory waste
		Alignment = FMath::Max<uint32_t>(Alignment, UE_MBC_MIN_SMALL_POOL_ALIGNMENT); // Cannot be smaller than min alignment
		const size_t AlignedSize = Align(Size, Alignment); // Alignment is expected to be a power of two, otherwise math will fail
		if ((AlignedSize <= MAX_SMALL_POOL_SIZE) && // Size cannot be bigger than max supported size
			(Alignment <= UE_MBC_MAX_SMALL_POOL_ALIGNMENT)) // Cannot be bigger than max alignment
		{
			uint32_t PoolIndex = BoundSizeToPoolIndex(AlignedSize, Alloc.MemSizeToPoolIndex); // From what pool index start looking
			do
			{
				// If the block size is aligned to the power of two alignment, finish the search
				const uint32_t BlockSize = Alloc.PoolIndexToBinSize(PoolIndex);
				if (IsAligned(BlockSize, Alignment))
				{
					// We found a matching pool for our alignment and size requirements, so modify the size request to match
					Size = size_t(BlockSize); // Update size to be block size (which is a power of two)
					Alignment = UE_MBC_MIN_SMALL_POOL_ALIGNMENT; // Update alignment to be 16
					return true;
				}

				PoolIndex++;
			} while (PoolIndex < NUM_SMALL_POOLS);
		}

		return false;
	}

	[[nodiscard]] bool GetAllocationSizeExternal(void* Ptr, SIZE_T& SizeOut)
	{
		// Call the GetSmallAllocationSize from the child class
		if (reinterpret_cast<AllocType*>(this)->GetSmallAllocationSize(Ptr, SizeOut))
		{
			return true;
		}

		if (!Ptr)
		{
			return false;
		}

		typename AllocType::FPoolInfo* Pool;
		{
			// Protext against writes while reading
			std::scoped_lock Lock(ExternalAllocMutex);
			Pool = Internal::FindPoolInfo(*this, Ptr);
		}

		if (!Pool)
		{
			TINY_LOG(
				LogMemory,
				ELogVerbosity::Fatal,
				"FMallocBinned Attempt to GetAllocationSizeExternal an unrecognized pointer %p",
				Ptr);
			return false; // Should not be called, added to avoid intelli-dumby-sess warnings
		}

		SizeOut = Pool->GetOsAllocatedBytes();
		assert(Pool->GetOSRequestedBytes() <= SizeOut);
		return true;
	}

private:
	FPoolHashBucket* HashBuckets = nullptr;				// Hash buckets for external allocations, reserved in constructor based on the platform constants like page size and virtual address high\low hints
	FPoolHashBucket* HashBucketFreeList = nullptr;		// Hash buckets for allocations that were allocated outside of the platform constants virtual address high\low hints
};
