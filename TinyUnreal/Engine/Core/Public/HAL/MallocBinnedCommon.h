#pragma once
#include <cassert>
#include <cstdint>
#include "Microsoft/MicrosoftPlatformMath.h"
#include "MemoryBase.h"

#define AGGRESSIVE_MEMORY_SAVING 1
#if AGGRESSIVE_MEMORY_SAVING
#	define UE_DEFAULT_GMallocBinnedBundleSize			8192
#else
#	define UE_DEFAULT_GMallocBinnedBundleSize			65536
#endif

#if !defined(UE_DEFAULT_GMallocBinnedPerThreadCaches)
#	define UE_DEFAULT_GMallocBinnedPerThreadCaches		1
#endif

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
#define UE_MBC_MAX_SMALL_POOL_ALIGNMENT					256

typedef size_t UPTRINT;

/**
 * Base class from which different binned implementations will extend from, Tiny unreal
 * only support MallocBinned2 currently, but unreal has Binned1, Binned2, Binned3 and BinnedGPU.
 */
class MallocBinnedCommonBase : FMalloc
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

            // Mask that will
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
        /**
         * Resets this singly linked list
         */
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
            Count++;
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
         * @param InPoolIndex The pool index (in a pool page) that tracks the availability of this range of memory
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
         * @param InPoolIndex The pool index (in a pool page) that tracks the availability of this range of memory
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
         * @param InPoolIndex The pool index (in a pool page) that tracks the availability of this range of memory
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

		//
        /**
         * Tries to recycle the full bundle, if that fails, the full bundle linked list it's returned for freeing
         * @tparam T A GlobalRecycler type that shares a list of re-usable memory for multiple threads to re-use,
         * it uses a lock-free and cache friendly algorithm.
         * @param InPoolIndex The pool index (in a pool page) that tracks the availability of this range of memory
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
         * @param InPoolIndex The pool index (in a pool page) that tracks the availability of this range of memory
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
         * Pops all the bundles from this cache
         * @param InPoolIndex The pool index (in a pool page) that tracks the availability of this range of memory
         * @return A linked list of bundles PartialBundle -> FullBundle or FullBundle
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
};
