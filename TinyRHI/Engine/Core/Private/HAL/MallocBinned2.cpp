#include "HAL/MallocBinned2.h"

#include "HAL/MallocBinnedCommonUtils.h"
#include "Logging/Log.h"
#include "CoreLogs.h"

namespace
{
	uint32_t GMB2PageSize = 0;
}

uint16_t FMallocBinned2::SmallBinSizes[UE_MB2_SMALL_POOL_COUNT];
uint8_t FMallocBinned2::MemSizeToPoolIndex[1 + (UE_MB2_MAX_SMALL_POOL_SIZE >> UE_MBC_MIN_SMALL_POOL_ALIGNMENT_SHIFT)];
FMallocBinned2* FMallocBinned2::MallocBinned2 = nullptr;

/**
 * A bin is a piece of memory of fixed size that is returned to client code to fulfill a `FMalloc::Malloc` request,
 * the possible sizes of a bin are listed below.
 *
 * MallocBinned2 lazily creates blocks of 64KB (Win allocation granularity)
 * for each one of these bins depending on the malloc request. for example, given the following sequence of requests:
 *
 * ```
 * FMalloc::Malloc(1)	->	FMalloc::Malloc(2)	->	FMalloc::Malloc(8)	->	FMalloc::Malloc(20)	->	FMalloc::Malloc(16)
 * + Creates FreeBlockA		+ Takes a bin from		+ Takes a bin from		+ Creates FreeBlockB	+ Takes a bin from
 * of size 64KB				FreeBlockA				FreeBlockA				of size 64KB			FreeBlockA
 * + Partitioned by															+ Partitioned by
 * bins of 16 bytes															bins of 32 bytes
 * Then takes a bin															Then takes a bin
 * from	FreeBlockA															from FreeBlockB
 * ```
 *
 * The slack memory of a block (aka page) is the unused memory caused by the selected partition of the block,
 * for example:
 * - For 16 byte bins 65536 / 16 = 4096 and 65536 % 16 = 0, meaning that the block has no slack
 * - For 48 byte bins 65536 / 48 = 1365.33333 and 65536 % 48 = 16, meaning that the block has 16 bytes of slack
 *
 * The slack memory is interpreted to be in the start of a block, additionally first 16 bytes of
 * each block are reserved for a block header, ideally overlapping (slack and header), if there's no
 * slack or slack is smaller than 16 bytes, then the first bin of the block is taken to put the header.
 *
 * In a freshly created block, bins are returned to client requests from lower to higher addresses,
 * once client code `FMalloc::Free` a block, the bin is re-interpreted as a BundleNode in order to be owned by a
 * thread local cache (in the thread doing the free operation), see FPerThreadFreeBlockLists, this cache can
 * fulfill subsequent malloc requests that originate in the same thread. If the thread local cache is
 * full, previously cached BundleNodes will be flushed into a thread shared cache (TGlobalRecycler) that is implemented
 * using a cache friendly and thread safe non locking algorithm, if the thread shared cache is full, previously cached
 * FBundleNode will be re-interpreted individually as a FFreeBlock and linked to the FPoolInfo book-keeping the address
 * of the bin, see FPoolInfo->FirstFreeBlock (this can potentially affect spatial locality given certain Malloc/Free patterns).
 *
 * When freeing memory and after flushing thread-local and thread-shared caches is possible that a block gets back all their bins,
 * in this case the block is returned to the page allocator, which can potentially return the block to the operating system,
 *
 * Finally, consider that each managed location of memory is inherently book-keep-ed a FPoolInfo object as follow:
 * - A number X of FHashBuckets are created depending on the installed physical memory,
 * this is a hash table that will track the availability of blocks in a range W of virtual memory
 *		- Available means memory that is not owned by any thread cache nor the client code
 * - Each bucket lazily contains a block of FPoolInfo objects e.g. 65536 / sizeof(FPoolInfo)
 * - Each pool book keeps the available status of 65536 bytes of managed memory
 * - A certain bucket will have collision when managed memory is in different ranges W
 *
 * Managed memory address can be decomposed as sequence of binary digits `CHPB`, where:
 * B: Sequence of 16 bits (2**16 == 65536), represents a byte in (B)lock of managed memory
 * P: Sequence of 11 bits (2**16 / sizeof(FPoolInfo) == 2**16 / 32 == 2048 == 2**11), represents an index in an array of (P)ool objects
 * H: Sequence of M bits, calculated depending on the available physical memory, represents an index in an array of (B)ucket objects in the hash table
 * C: Sequence of N bits, calculated as 64bits - NumOfBits(B, P, H), identifies a given (C)ollision in a hash table bucket
 *	  for example, 0HPB and 1HPB are two managed addresses that collide into the first bucket of the hash table
 *
 * Unreal Says: Bin sizes are based around getting the maximum amount of allocations per pool,
 * with as little alignment waste as possible. Bin sizes should
 * be close to even divisors of the system page size, and well distributed.
 * They must be 16-byte aligned as well.
 */
constexpr uint16_t SmallBinSizesInternal[] =
{
	//	Bin			|	Page (64KiB) partitions	|	Slack leftover per page (64KiB)	|	First bin is header
		16, 		//	4096					|	0								|	true
		32, 		//	2048					|	0								|	true
		48, 		//	1365					|	16								|	false
		64, 		//	1024					|	0								|	true
		80, 		//	819						|	16								|	false
		96, 		//	682						|	64								|	false
		112,		//	585						|	16								|	false
		128,		//	512						|	0								|	true
		144,		//	455						|	16								|	false
		160,		//	409						|	96								|	false
		176,		//	372						|	64								|	false
		192,		//	341						|	64								|	false
		208,		//	315						|	16								|	false
		256,		//	256						|	0								|	true
		288,		//	227						|	160								|	false
		320,		//	204						|	256								|	false
		384,		//	170						|	256								|	false
		448,		//	146						|	128								|	false
		512,		//	128						|	0								|	true
		560,		//	117						|	16								|	false
		624,		//	105						|	16								|	false
		720,		//	91						|	16								|	false
		816,		//	80						|	256								|	false
		912,		//	71						|	784								|	false
		1024-16,	//	65						|	16								|	false
		1168,		//	56						|	128								|	false
		1392,		//	47						|	112								|	false
		1520,		//	43						|	176								|	false
		1680,		//	39						|	16								|	false
		1872,		//	35						|	16								|	false
		2048-16,	//	32						|	512								|	false
		2256,		//	29						|	112								|	false
		2608,		//	25						|	336								|	false
		2976,		//	22						|	64								|	false
		3264,		//	20						|	256								|	false
		3632,		//	20						|	896								|	false
		4096-16,	//	16						|	256								|	false
		4368,		//	15						|	16								|	false
		4672,		//	14						|	128								|	false
		5040,		//	13						|	16								|	false
		5456,		//	12						|	64								|	false
		5952,		//	11						|	64								|	false
		6544,		//	10						|	96								|	false
		7280,		//	9						|	16								|	false
		8192-16,	//	8						|	128								|	false
		9360,		//	7						|	16								|	false
		10912,		//	6						|	64								|	false
		13104,		//	5						|	16								|	false
};

struct FMallocBinned2::Private
{
	// Global thread shared cache
	static MallocBinnedPrivate::TGlobalRecycler<UE_MB2_SMALL_POOL_COUNT> GGlobalRecycler;

	/**
	 * Return the cached memory to the block of free blocks, a cached piece of memory is re-interpreted as a bundle,
	 * the bundle can be cached by the thread local cache or thread shared cache.
	 * @param Allocator Reference to the allocator
	 * @param BundlesToRecycle The bundle that we want to return to the free block list in the pool
	 * @param InBinSize The size of this bin (which is the same memory returned to client code by Malloc and here is re-interpreted as a Bundle)
	 * @param InPoolIndex The index of the PoolInfo in the `HashBucket.FirstPool` array tracking this piece of memory
	 */
	static void FreeBundles(FMallocBinned2& Allocator, FBundleNode* BundlesToRecycle, uint32_t InBinSize, uint32_t InPoolIndex)
	{
		FPoolTable& PoolTable = Allocator.SmallPoolTables[InPoolIndex];
		std::scoped_lock Lock{ PoolTable.Mutex };

		// Iterates a chain of:
		// - `AllNodesIn(PartialBundle) -> AllNodesIn(FullBundle)` (when trimming)
		// - `AllNodesIn(FullBundle)` (when FMallocBinned2::FreeExternal)
		// - A single node if the thread local caches are disabled (see GMallocBinnedPerThreadCaches).
		FBundleNode* Bundle = BundlesToRecycle;
		while (Bundle)
		{
			// Get next bundle now as Node will be reinterpreted as a FreeBlock which could cause
			// FBundleNode::NextBundle to be lost when reinterpreted Ptr has a FreeBlock::NextFreeBlock
			FBundleNode* NextBundle = Bundle->NextBundle; // This is not null when trimming a full local thread cache

			// Iterate all nodes inside the bundle
			FBundleNode* Node = Bundle;
			do
			{
				// Get the next node in the current bundle now as Node will be re-interpreted as a FreeBlock and modified
				FBundleNode* NextNode = Node->NextNodeInCurrentBundle;

				// Check the pool tracking availability of this address to a bin (a.k.a a node)
				FPoolInfo* NodePool = Internal::FindPoolInfo(Allocator, Node);
				if (!NodePool)
				{
					TINY_LOG(
						LogMemory,
						ELogVerbosity::Fatal,
						"FMallocBinned2 Attempt to free an unrecognized small block %p",
						Node);
					return; // Added for the static analyzer
				}
				NodePool->CheckCanary(FPoolInfo::ECanary::FirstFreeBlockIsPtr);

				// If previously this pool was exhausted, move to available list.
				if (!NodePool->FirstFreeBlock)
				{
					PoolTable.ActivePools.LinkToFront(NodePool);
				}
				else
				{
					// If we are freeing memory in this pool it must have the current canary and not the pre-fork one. All caches should have been cleared when forking.
					assert(
						// NodePool->FirstFreeBlock->CanaryAndForkState == EBlockCanary::Zero || TODO not sure about this zero, possibly can be removed, maybe for big allocations?
						NodePool->FirstFreeBlock->CanaryAndForkState == Allocator.CurrentCanary);
				}

				// Free a pooled allocation, note how this is a block containing only a single bin,
				// so spatial locality is not guaranteed for the allocation succeeding a request that was
				// fulfilled using this free block, e.g.:
				// AllocationA (Fulfilled using a lone free block) -> AllocationB (Fulfilled using the original FirstFreeBlock
				// of the pool, which is a sequence of multiple bins)
				FFreeBlock* Free = reinterpret_cast<FFreeBlock*>(Node);
				Free->NumFreeBins = 1;
				Free->NextFreeBlock = NodePool->FirstFreeBlock;
				Free->BinSize = InBinSize;
				Free->CanaryAndForkState = Allocator.CurrentCanary; // NOLINT(*-static-accessed-through-instance)
				Free->PoolIndex = InPoolIndex;
				NodePool->FirstFreeBlock = Free; // Update the head to be this lone bin

				// UE_MBC_UPDATE_STATS(--Table.TotalUsedBins);

				// Free this pool, return memory to the paged allocator or to the OS if paged allocator is already full
				assert(NodePool->Taken >= 1);
				if (--NodePool->Taken == 0)
				{
					NodePool->SetCanary(FPoolInfo::ECanary::Unassigned, true, false);
					FFreeBlock* BasePtrOfNode = GetPoolHeaderFromPointer(Node);

					// Free the OS memory.
					NodePool->Unlink();
					{
						std::scoped_lock InnerLock(Allocator.ExternalAllocMutex);
						Allocator.CachedOSPageAllocator.Free(BasePtrOfNode, GMB2PageSize);
					}

// #if UE_MB2_ALLOCATOR_STATS
// 					int NumBinsInBlock = GMB2PageSize / InBinSize;
// 					if (NumBinsInBlock * InBinSize + sizeof(FFreeBlock) > GMB2PageSize)
// 					{
// 						NumBinsInBlock--;
// 					}
//
// 					Table.TotalAllocatedBins -= NumBinsInBlock;
// 					Table.TotalAllocatedMem -= GMB2PageSize;
// 					AllocatedOSSmallPoolMemory.fetch_sub((int64)GMB2PageSize, std::memory_order_relaxed);
// #endif
				}

				Node = NextNode;
			} while (Node);

			Bundle = NextBundle;
		}
	}
};

MallocBinnedPrivate::TGlobalRecycler<UE_MB2_SMALL_POOL_COUNT> FMallocBinned2::Private::GGlobalRecycler;

/**
 * Check if size is a multiple of MIN_SMALL_POOL_Alignment and if is smaller than 16*2**32 ~= 64GB bytes
 * @param Size Size to check
 * @return True if size is supported, false otherwise
 */
static bool IsSupportedSize(size_t Size)
{
	// Check if size is a multiple of MIN_SMALL_POOL_Alignment
	bool bResult = IsAligned(Size, UE_MBC_MIN_SMALL_POOL_ALIGNMENT);

	// Requested size cannot be bigger than 16 * 4'294'967'296 bytes or ~64GB,
	// This is mostly because FPoolInfo::AllocSize is a uint32_t
	bResult = bResult &&
		(Size >> UE_MBC_MIN_SMALL_POOL_ALIGNMENT_SHIFT) <= size_t(std::numeric_limits<uint32_t>::max());
	return bResult;
}

FMallocBinned2::FPoolInfo::FPoolInfo()
	: Taken(0)
	, Canary(ECanary::Unassigned)
	, AllocSize(0)
	, FirstFreeBlock(nullptr)
	, Next(nullptr)
	, PtrToPrevNext(nullptr)
{

}

void FMallocBinned2::FPoolInfo::CheckCanary(ECanary ShouldBe) const
{
	if (Canary != ShouldBe)
	{
		TINY_LOG(LogMemory, ELogVerbosity::Fatal, "MallocBinned2 Corruption Canary was 0x%x, should be 0x%x", int32_t(Canary), int32_t(ShouldBe));
	}
}

void FMallocBinned2::FPoolInfo::SetCanary(ECanary ShouldBe, bool bPreexisting, bool bGuaranteedToBeNew)
{
	// This is true when the pool is being freed, After a FMalloc::Free or a Trim event,
	// preexisting means that the pool existed a long time before the call to this->SetCanary,
	// so this pool tracks memory that was previously modified by client code
	if (bPreexisting)
	{
		// The pool is brand new, which makes no sense for a pre-existing pool
		if (bGuaranteedToBeNew)
		{
			TINY_LOG(
				LogMemory,
				ELogVerbosity::Fatal,
				"MallocBinned2 Corruption Canary was 0x%x, should be 0x%x. This block is both preexisting and guaranteed to be new; which makes no sense.",
				static_cast<uint32_t>(Canary),
				static_cast<uint32_t>(ShouldBe));
		}

		// This pool is about to become unassigned
		if (ShouldBe == ECanary::Unassigned)
		{
			if (Canary != ECanary::FirstFreeBlockIsPtr && Canary != ECanary::FirstFreeBlockIsOSAllocSize)
			{
				// A pre-existing pool should be already assigned
				TINY_LOG(
					LogMemory,
					ELogVerbosity::Fatal,
					"MallocBinned2 Corruption Canary was 0x%x, will be 0x%x. This block should be preexisting and in use.",
					static_cast<uint32_t>(Canary),
					static_cast<uint32_t>(ShouldBe));
			}
		}
		else if (ShouldBe != Canary)
		{
			// A pre-existing pool should already have a canary and
			// cannot be changed if is not currently Unassigned (as per above condition)
			TINY_LOG(
				LogMemory,
				ELogVerbosity::Fatal,
				"MallocBinned2 Corruption Canary was 0x%x, should be 0x%x because this block should be preexisting.",
				static_cast<uint32_t>(Canary),
				static_cast<uint32_t>(ShouldBe));
		}
	}
	else
	{
		if (bGuaranteedToBeNew)
		{
			// Pool not pre-existing and guaranteed to be new, canary should be unassigned
			if (Canary != ECanary::Unassigned)
			{
				TINY_LOG(
					LogMemory,
					ELogVerbosity::Fatal,
					"MallocBinned2 Corruption Canary was 0x%x, will be 0x%x. This block is guaranteed to be new yet is it already assigned.",
					static_cast<uint32_t>(Canary),
					static_cast<uint32_t>(ShouldBe));
			}
		}
		else if (Canary != ShouldBe && Canary != ECanary::Unassigned)
		{
			// Cannot change the Canary to another status, unless canary is unassigned
			TINY_LOG(
				LogMemory,
				ELogVerbosity::Fatal,
				"MallocBinned2 Corruption Canary was 0x%x, will be 0x%x does not have an expected value.",
				static_cast<uint32_t>(Canary),
				static_cast<uint32_t>(ShouldBe));
		}

		Canary = ShouldBe;
	}
}

bool FMallocBinned2::FPoolInfo::HasFreeBin() const
{
	CheckCanary(ECanary::FirstFreeBlockIsPtr);
	return FirstFreeBlock && FirstFreeBlock->GetNumFreeBins() != 0;
}

void* FMallocBinned2::FPoolInfo::AllocateBin()
{
	assert(HasFreeBin());
	++Taken;
	void* Result = FirstFreeBlock->AllocateBin();
	ExhaustPoolIfNecessary();
	return Result;
}

void FMallocBinned2::FPoolInfo::Link(FPoolInfo*& PrevNext)
{
	// If null this is the first node added to the linked list,
	if (PrevNext)
	{
		// Given the linked list `A -> Other` and the node `this`
		// - Assume `A.Next` is a pointer to `Other`
		// - Assume `PrevNext == A.Next`
		// - Note that A.Next == PrevNext == AddressOf(Other)
		// - Note that accesses to `PrevNext` via `->` operator is the same as accessing `Other`
		// - Line below is: `Other->PtrToPrevNext` will point to `AddressOf(this->Next)`
		PrevNext->PtrToPrevNext = &Next;
	}

	// Given the linked list `A -> Other` and the node `this`
	// - `this->Next` will point to `Other`
	Next            = PrevNext;

	// Given the linked list `A -> Other` and the node `this`
	// - `this->PtrToPrevNext` will point to AddressOf(A.Next) which is a location inside node `A` (or possibly the `Head` pointer)
	PtrToPrevNext   = &PrevNext;

	// Given the linked list `A -> Other` and the node `this`
	// - `A.Next` will point to `this`
	PrevNext        = this;
}

void FMallocBinned2::FPoolInfo::Unlink() // NOLINT(*-make-member-function-const)
{
	// If we have a `Next` pointer
	if (Next)
	{
		// Given the linked list `Head -> Prev -> this -> Other`
		// Update the `Other->PtrToPrevNext` to be `this->PtrToPrevNext == AddressOf(Prev.Next)`
		// i.e. Inform `Other` node where is the field `Next` in the new `Prev` node
		Next->PtrToPrevNext = PtrToPrevNext;
	}

	// Given the linked list `Head -> Prev -> this -> Other`
	// Update `Prev->Next` to be `Other == this->Next`
	*PtrToPrevNext = Next;
}

size_t FMallocBinned2::FPoolInfo::GetOSRequestedBytes() const
{
	return size_t(AllocSize) << UE_MBC_MIN_SMALL_POOL_ALIGNMENT_SHIFT;
}

size_t FMallocBinned2::FPoolInfo::GetOsAllocatedBytes() const
{
	CheckCanary(ECanary::FirstFreeBlockIsOSAllocSize);
	return reinterpret_cast<size_t>(FirstFreeBlock);
}

void FMallocBinned2::FPoolInfo::SetOSAllocationSizes(size_t InRequestedBytes, UPTRINT InAllocatedBytes)
{
	CheckCanary(ECanary::FirstFreeBlockIsOSAllocSize);
	assert(InRequestedBytes != 0);					// Shouldn't be pooling zero byte allocations
	assert(InAllocatedBytes >= InRequestedBytes);	// We must be allocating at least as much as we requested
	assert(IsSupportedSize(InRequestedBytes));		// We must be allocating a size we can store, note that the field AllocSize is uint32

	// How many times is 2^MIN_SMALL_POOL_ALIGNMENT contained in the requested bytes
	// InRequestedBytes / 2^MIN_SMALL_POOL_ALIGNMENT == InRequestedBytes / 16
	AllocSize      = uint32_t(InRequestedBytes >> UE_MBC_MIN_SMALL_POOL_ALIGNMENT_SHIFT);
	FirstFreeBlock = reinterpret_cast<FFreeBlock*>(InAllocatedBytes);
}

void FMallocBinned2::FPoolInfo::ExhaustPoolIfNecessary()
{
	if (FirstFreeBlock->GetNumFreeBins() == 0)
	{
		FirstFreeBlock = FirstFreeBlock->NextFreeBlock;
	}
	assert(!FirstFreeBlock || FirstFreeBlock->GetNumFreeBins() != 0);
}

void FMallocBinned2::FPoolList::Clear()
{
	Front = nullptr;
}

bool FMallocBinned2::FPoolList::IsEmpty() const
{
	return Front == nullptr;
}

FMallocBinned2::FPoolInfo& FMallocBinned2::FPoolList::GetFrontPool()
{
	assert(!IsEmpty());
	return *Front;
}

const FMallocBinned2::FPoolInfo& FMallocBinned2::FPoolList::GetFrontPool() const
{
	assert(!IsEmpty());
	return *Front;
}

void FMallocBinned2::FPoolList::LinkToFront(FPoolInfo* Pool)
{
	Pool->Unlink();
	Pool->Link(Front);
}

FMallocBinned2::FPoolInfo& FMallocBinned2::FPoolList::PushNewPoolToFront(
	FMallocBinned2& Allocator,
	FPoolTable& Table,
	uint32_t InPoolIndex)
{
	// LLM_PLATFORM_SCOPE(ELLMTag::FMalloc); // TODO

	void* FreePtr = nullptr;
	{
		std::scoped_lock Lock(Allocator.ExternalAllocMutex);
		FreePtr = Allocator.CachedOSPageAllocator.Allocate(
			GMB2PageSize,
			-1 /* FMemory::EAllocationHints::SmallPool  Not Used */);
	}

	if (!FreePtr)
	{
		OutOfMemory(GMB2PageSize);
	}

	FFreeBlock* Free = new (FreePtr) FFreeBlock(GMB2PageSize, Table.BinSize, InPoolIndex, Allocator.CurrentCanary);
	assert(IsAligned(Free, GMB2PageSize));

	// TODO
	// #if UE_MB2_ALLOCATOR_STATS
	// 	Table.TotalAllocatedBins += Free->NumFreeBins;
	// 	Table.TotalAllocatedMem += GMB2PageSize;
	// 	AllocatedOSSmallPoolMemory.fetch_add((int64)GMB2PageSize, std::memory_order_relaxed);
	// #endif

	std::scoped_lock Lock(Allocator.ExternalAllocMutex);

	// Create pool
	FPoolInfo* Result = Internal::GetOrCreatePoolInfo(Allocator, Free, FPoolInfo::ECanary::FirstFreeBlockIsPtr);
	Result->Link(Front);
	Result->Taken          = 0;
	Result->FirstFreeBlock = Free;

	return *Result;
}

void FMallocBinned2::FPoolList::ValidateActivePools() const
{
	for (const FPoolInfo* const* PoolPtr = &Front; *PoolPtr; PoolPtr = &(*PoolPtr)->Next)
	{
		const FPoolInfo* Pool = *PoolPtr;
		assert(Pool->PtrToPrevNext == PoolPtr); // PtrToPrevNext is the object pointing to this pool
		assert(Pool->FirstFreeBlock); // The node has a free block
		for (FFreeBlock* Free = Pool->FirstFreeBlock; Free; Free = Free->NextFreeBlock)
		{
			assert(Free->GetNumFreeBins() > 0);
		}
	}
}

void FMallocBinned2::FPoolList::ValidateExhaustedPools() const
{
	for (const FPoolInfo* const* PoolPtr = &Front; *PoolPtr; PoolPtr = &(*PoolPtr)->Next)
	{
		const FPoolInfo* Pool = *PoolPtr;
		assert(Pool->PtrToPrevNext == PoolPtr);
		assert(!Pool->FirstFreeBlock);
	}
}

FMallocBinned2::FFreeBlock* FMallocBinned2::GetPoolHeaderFromPointer(void* Ptr)
{
	// A page is 64kb, the header is always located at the start of the page, which is convenient here
	return reinterpret_cast<FFreeBlock*>(AlignDown(Ptr, UE_MB2_LARGE_ALLOC));
}

FMallocBinned2::FMallocBinned2()
{
	static bool bOnce = false;
	assert(!bOnce); // Unreal Says: This is now a singleton-like thing and you cannot make multiple copies
	bOnce = true;

	// Set the different supported bin sizes
	FMemory::Memcpy(SmallBinSizes, SmallBinSizesInternal);

	// WHen a piece of managed memory is available and not owned by any cache (thread local or thread shared), the memory
	// is interpreted as a FFreeBlock, if the memory is owned by a cache it's interpreted as a FBundleNode
	static_assert(sizeof(FFreeBlock) <= SmallBinSizesInternal[0], "sizeof(FFreeBlock)  must be fit in smallest allocation size handled by FMallocBinned2.");
	static_assert(sizeof(FBundleNode) <= SmallBinSizesInternal[0], "sizeof(FBundleNode) must fit in smallest allocation size handled by FMallocBinned2.");

	const FGenericPlatformMemoryConstants Constants = FPlatformMemory::GetConstants();
	GMB2PageSize = Constants.BinnedPageSize; // 2**16 = 65536
	OsAllocationGranularity = Constants.BinnedAllocationGranularity ? Constants.BinnedAllocationGranularity : GMB2PageSize; // 2**12 = 4096
	NumPoolsPerPage = GMB2PageSize / sizeof(FPoolInfo); // 2**16 / 32 = 2048 = 2**11
	PtrToPoolMapping.Init(GMB2PageSize, NumPoolsPerPage, Constants.AddressStart, Constants.AddressLimit);

	assert(FMath::IsPowerOfTwo(GMB2PageSize)); // OS page size must be a power of two
	assert(Constants.AddressLimit > GMB2PageSize); // Check to catch 32 bit overflow in AddressLimit, OS address limit must be greater than the page size
	assert(GMB2PageSize % UE_MB2_LARGE_ALLOC == 0); // OS page size must be a multiple of UE_MB2_LARGE_ALLOC

	static_assert(SmallBinSizesInternal[UE_MB2_SMALL_POOL_COUNT - 1] == UE_MB2_MAX_SMALL_POOL_SIZE, "UE_MB2_MAX_SMALL_POOL_SIZE must equal the largest bin size");
	static_assert(sizeof(FFreeBlock) <= SmallBinSizesInternal[0], "Pool header must be able to fit into the smallest bin");
	static_assert(std::size(SmallBinSizesInternal) == UE_MB2_SMALL_POOL_COUNT, "Number of bins in SmallBinSizesInternal must match UE_MB2_SMALL_POOL_COUNT");
	static_assert(std::size(SmallBinSizesInternal) <= 256, "Number of bins in SmallBinSizesInternal fit in one byte");
	static_assert(sizeof(FFreeBlock) <= UE_MBC_MIN_SMALL_POOL_ALIGNMENT, "Free block struct must be small enough to fit into the smallest bin.");

	// Init pool tables.
	for (uint32_t Index = 0; Index != UE_MB2_SMALL_POOL_COUNT; ++Index)
	{
		assert(Index == 0 || SmallBinSizes[Index - 1] < SmallBinSizes[Index]); // Small bin sizes must be strictly increasing
		assert(SmallBinSizes[Index] <= GMB2PageSize); // Small bin size must be small enough to fit into a page
		assert(SmallBinSizes[Index] % UE_MBC_MIN_SMALL_POOL_ALIGNMENT == 0); // Small bin size must be a multiple of UE_MBC_MINIMUM_ALIGNMENT

		SmallPoolTables[Index].BinSize = SmallBinSizes[Index];
	}

	// Set up pool mappings, divides the range [0, UE_MB2_MAX_SMALL_POOL_SIZE] in steps of 16 bytes,
	// and associates to each step the upper nearest supported bin size
	uint8_t* IndexEntry = MemSizeToPoolIndex;
	uint32_t PoolIndex  = 0;
	for (uint32_t Index = 0; Index != 1 + (UE_MB2_MAX_SMALL_POOL_SIZE >> UE_MBC_MIN_SMALL_POOL_ALIGNMENT_SHIFT); ++Index)
	{
		const uint32_t BinSize = Index << UE_MBC_MIN_SMALL_POOL_ALIGNMENT_SHIFT; // Inverse of int32 Index = int32((Size >> UE_MBC_MIN_SMALL_POOL_ALIGNMENT_SHIFT));
		while (SmallBinSizes[PoolIndex] < BinSize)
		{
			++PoolIndex;
			assert(PoolIndex != UE_MB2_SMALL_POOL_COUNT);
		}
		assert(PoolIndex < 256);
		*IndexEntry++ = static_cast<uint8_t>(PoolIndex);
	}

	AllocateHashBuckets();

	MallocBinned2 = this;
	// GFixedMallocLocationPtr = (FMalloc**)(&MallocBinned2);
}

void* FMallocBinned2::Malloc(size_t Size, uint32_t Alignment)
{
	return MallocInternal(Size, Alignment);
}

void* FMallocBinned2::Realloc(void* Ptr, size_t NewSize, uint32_t Alignment)
{
	return nullptr;
}

void FMallocBinned2::Free(void* Ptr)
{
	FreeInternal(Ptr);
}

size_t FMallocBinned2::QuantizeSize(size_t Count, uint32_t Alignment)
{
	return QuantizeSizeCommon(Count, Alignment, *this);
}

bool FMallocBinned2::GetAllocationSize(void* Ptr, size_t& SizeOut)
{
	if (GetSmallAllocationSize(Ptr, SizeOut))
	{
		return true;
	}

	// TODO: Implement large allocations
	return false;
}

bool FMallocBinned2::GetSmallAllocationSize(void* Ptr, size_t& SizeOut) const
{
	if (!IsOSAllocation(Ptr))
	{
		FFreeBlock* Header = GetPoolHeaderFromPointer(Ptr);
		assert(Header);
		CanaryTest(Header);
		SizeOut = Header->BinSize;
		return true;
	}

	return false;
}

void FMallocBinned2::Trim(bool bTrimThreadCaches)
{
if (GMallocBinnedPerThreadCaches && bTrimThreadCaches)
{
	FMallocBinnedCommonUtils::Trim(*this);

	// Unreal doesn't do this, adding here to allow tiny unreal to fully evict all caches
	for (uint8_t PoolIndex = 0; PoolIndex != UE_MB2_SMALL_POOL_COUNT; ++PoolIndex)
	{
		while (FBundleNode* BundleToRecycle = Private::GGlobalRecycler.PopBundle(PoolIndex))
		{
			BundleToRecycle->NextBundle = nullptr; // Clear union
			Private::FreeBundles(*this, BundleToRecycle, PoolIndexToBinSize(PoolIndex), PoolIndex);
		}
	}

#if !UE_USE_VERYLARGEPAGEALLOCATOR
		std::scoped_lock Lock(ExternalAllocMutex);

		// UE: This cache is recycled anyway, if you need to trim it based on being OOM, it's already too late.
		CachedOSPageAllocator.FreeAll(&ExternalAllocMutex);
#endif
	}
}

void FMallocBinned2::FlushCurrentThreadCacheInternal(bool bNewEpochOnly)
{
	// In unreal this gets called by MarkTLSCachesAsUnusedOnCurrentThread which is called when the thread
	// is about to start sleeping at LowLevelTasks::Private::EnterWait
	FMallocBinnedCommonUtils::FlushCurrentThreadCache(*this, bNewEpochOnly);
}

bool FMallocBinned2::IsInternallyThreadSafe() const
{
	return true;
}

const char* FMallocBinned2::GetDescriptiveName()
{
	return "Binned2";
}

bool FMallocBinned2::UseSmallAlloc(size_t Size, uint32_t Alignment)
{
	// One branch, not two
	return ((Size <= UE_MB2_MAX_SMALL_POOL_SIZE) &
		(Alignment <= UE_MBC_MIN_SMALL_POOL_ALIGNMENT));
	// Alignment will be ignored for requests in the range [0, 16], this is not a problem
	// for powers of two in such a range [2, 4, 8, 16], as the design of MB2 guarantees that
	// every start address of a bin is aligned on a boundary 16 (a multiple of 16), so each start address is aligned to 2, 4, 8 and 16 for free, e.g.:
	// 0x180010 % 0x2 == 0
	// 0x180020 % 0x4 == 0
	// 0x180030 % 0x8 == 0
	// 0x180040 % 0x10 == 0
	// Only allocate from the small pools if the size is small enough and the alignment isn't crazy large.
	// With large alignments, we'll waste a lot of memory allocating an entire page, but such alignments are highly unlikely in practice.
}

void* FMallocBinned2::MallocInternal(size_t Size, uint32_t Alignment)
{
	// Only allocate from the small pools if the size is small enough and the alignment isn't crazy large.
	// With large alignments, we'll waste a lot of memory allocating an entire page, but such alignments are highly unlikely in practice.
	const bool bUseSmallPool = UseSmallAlloc(Size, Alignment);
	if (bUseSmallPool)
	{
		// Try to fulfill the allocation request from the thread local cache
		if (FPerThreadFreeBlockLists* Lists = FPerThreadFreeBlockLists::Get())
		{
			// Gets from the partial bundle or from the full bundle if this exists (in that case full will be the new partial)
			const uint32_t PoolIndex = BoundSizeToPoolIndex(Size, MemSizeToPoolIndex);
			if (void* Result = Lists->Malloc(PoolIndex))
			{
#if UE_MB2_ALLOCATOR_STATS
				// TODO
				// const uint32_t BinSize = PoolIndexToBinSize(PoolIndex);
				// Lists->AllocatedMemory += BinSize;
#endif
				return Result;
			}
		}
	}

	// Call small or large malloc
	return MallocSelect(Size, Alignment, bUseSmallPool);
}

void* FMallocBinned2::MallocSelect(size_t Size, uint32_t Alignment, bool bUseSmallPool)
{
	if (!bUseSmallPool)
	{
		bUseSmallPool = PromoteToLargerBin(Size, Alignment, *this);
	}

	if (bUseSmallPool)
	{
		return MallocExternalSmall(Size, Alignment);
	}

	return MallocExternalLarge(Size, Alignment);
}

void* FMallocBinned2::MallocSelect(size_t Size, uint32_t Alignment)
{
	return MallocSelect(Size, Alignment, UseSmallAlloc(Size, Alignment));
}

void* FMallocBinned2::MallocExternalSmall(size_t Size, uint32_t Alignment)
{
	// Try to fulfill the allocation request from the thread shared cache
	const uint32_t PoolIndex = BoundSizeToPoolIndex(Size, MemSizeToPoolIndex);
	FPerThreadFreeBlockLists* Lists = FPerThreadFreeBlockLists::Get();
	if (Lists)
	{
		// Try to Get a new partial bundle from the thread shared cache
		if (Lists->ObtainRecycledPartial(PoolIndex, Private::GGlobalRecycler))
		{
			if (void* Result = Lists->Malloc(PoolIndex))
			{
#if UE_MB2_ALLOCATOR_STATS
				// TODO
				// const uint32_t BinSize = PoolIndexToBinSize(PoolIndex);
				// Lists->AllocatedMemory += BinSize;
#endif
				return Result;
			}
		}
	}

	// TODO
	// NOALLOC_SCOPE_CYCLE_COUNTER(STAT_FMallocBinned2_MallocExternalSmall);

	// Allocate from small object pool.
	// Romu> Get the table entry for the given bin size, then add a PoolInfo into the
	// list of pools tracked by that entry, or fetch an existing non exhausted pool
	FPoolTable& Table = SmallPoolTables[PoolIndex];

	std::scoped_lock Lock(Table.Mutex);
	FPoolInfo* Pool;
	if (!Table.ActivePools.IsEmpty())
	{
		// Get an existing PoolInfo from the table entry
		Pool = &Table.ActivePools.GetFrontPool();
	}
	else
	{
		// Push a new PoolInfo into the table entry from the HashBucket->FirstPool array (64KB)
		Pool = &Table.ActivePools.PushNewPoolToFront(*this, Table, PoolIndex);
	}

	void* Result = Pool->AllocateBin();
#if UE_MB2_ALLOCATOR_STATS
	// TODO
	++Table.TotalUsedBins;
	AllocatedSmallPoolMemory.fetch_add(Table.BinSize, std::memory_order_relaxed);
#endif

	// Prefill the thread local cache with some allocations so we are less likely to hit this slow path with the mutex
	if (GMallocBinnedAllocExtra)
	{
		if (Lists)
		{
			for (int32_t Index = 0; Index < GMallocBinnedAllocExtra && Pool->HasFreeBin(); Index++)
			{
				if (!Lists->Free(Result, PoolIndex, Table.BinSize))
				{
					break;
				}
				Result = Pool->AllocateBin();
				// UE_MBC_UPDATE_STATS(++Table.TotalUsedBins); // TODO
			}
		}
	}

	// If no more bins are available, move the PoolInfo into the Exhausted pools linked list
	if (!Pool->HasFreeBin())
	{
		Table.ExhaustedPools.LinkToFront(Pool);
	}

	return Result;
}

void* FMallocBinned2::MallocExternalLarge(size_t Size, uint32_t Alignment)
{
	static_assert(DEFAULT_ALIGNMENT <= UE_MBC_MIN_SMALL_POOL_ALIGNMENT, "DEFAULT_ALIGNMENT is assumed to be zero"); // Used below

	Alignment = FMath::Max<uint32_t>(Alignment, UE_MBC_MIN_SMALL_POOL_ALIGNMENT); // Ignore alignment between [0, 15]
	Size = Align(
		FMath::Max(static_cast<size_t>(1), Size), // Handle a size 0 as a request for 1 byte
			Alignment); // Make size a multiple of the requested alignment

	assert(FMath::IsPowerOfTwo(Alignment)); // Invalid Malloc alignment: '%u' is not a power of two
	assert(Alignment <= GMB2PageSize); // Invalid Malloc alignment: '%u' is greater than the page size '%u'
	assert(IsSupportedSize(Size)); // Invalid Malloc size: '%" SIZE_T_FMT "'

	// Align size to the virtual memory page (4096 == 2**12)
	const size_t AlignedSize = Align(Size, OsAllocationGranularity);

	// LLM_PLATFORM_SCOPE(ELLMTag::FMalloc);

	FPoolInfo* Pool;
	void*      Result;
	{
		// NOALLOC_SCOPE_CYCLE_COUNTER(STAT_FMallocBinned2_MallocExternalLarge);

		std::scoped_lock Lock(ExternalAllocMutex);

		// Use OS for non-pooled allocations.
		Result = CachedOSPageAllocator.Allocate(AlignedSize, 0, &ExternalAllocMutex);
		if (!Result)
		{
			ExternalAllocMutex.unlock();
			OutOfMemory(AlignedSize);  // OutOfMemory is fatal and does not return
		}

		Pool = Internal::GetOrCreatePoolInfo(*this, Result, FPoolInfo::ECanary::FirstFreeBlockIsOSAllocSize);
	}

	// Check if result address is a multiple of the requested alignment
	if (!IsAligned(Result, Alignment))
	{
		TINY_LOG(
			LogMemory,
			ELogVerbosity::Fatal,
			"FMallocBinned2 alignment was too large for OS. Alignment=%d   Ptr=%p", Alignment, Result);
	}

	// Check if result address is a multiple of the 2**16 boundary
	assert(IsAligned(Result, GMB2PageSize) && IsOSAllocation(Result));

// #if UE_MB2_ALLOCATOR_STATS
// 	AllocatedLargePoolMemory.fetch_add(Size, std::memory_order_relaxed);
// 	AllocatedLargePoolMemoryWAlignment.fetch_add(AlignedSize, std::memory_order_relaxed);
// #endif

	// Create pool and track the requested and allocated sizes in the pool object.
	assert(Size > 0 && Size <= AlignedSize && AlignedSize >= OsAllocationGranularity);
	Pool->SetOSAllocationSizes(Size, AlignedSize);

	return Result;
}

void* FMallocBinned2::ReallocInternal(void* Ptr, size_t NewSize, uint32_t Alignment)
{
	return nullptr;
}

void* FMallocBinned2::ReallocExternal(void* Ptr, size_t NewSize, uint32_t Alignment)
{
	return nullptr;
}

void FMallocBinned2::FreeInternal(void* Ptr)
{
	// Try to put the returned bin into a thread local cache
	if (FPerThreadFreeBlockLists* Lists = FPerThreadFreeBlockLists::Get())
	{
		// Get the header to check the bin size associated to the returning ptr
		FFreeBlock* BasePtr = GetPoolHeaderFromPointer(Ptr);
		assert(BasePtr); // Null pool header

		if (BasePtr->CanaryAndForkState == CurrentCanary && // CurrentCanary is EBlockCanary::Value for clients
			Lists->Free(Ptr, BasePtr->PoolIndex, BasePtr->BinSize)) // Won't return if the thread local cache is full
		{
			// UE_MBC_UPDATE_STATS(Lists->AllocatedMemory -= BinSize);
			return;
		}
	}

	FreeExternal(Ptr);
}

void FMallocBinned2::FreeExternal(void* Ptr)
{
	// Is this aligned to 2**16 == ~64kb (first 16 bits 0), smalls allocation never return the
	// byte 0 from a free block as that's reserved for a block header, large allocations on the other hand
	// return the ptr to the start of the block, large block can be viewed as pointers to memory directly requested from
	// the operating system without much extra overhead
	if (!IsOSAllocation(Ptr))
	{
		assert(Ptr); // null is 64k aligned so we should not be here
		FFreeBlock* BasePtr = GetPoolHeaderFromPointer(Ptr);
		CanaryTest(BasePtr);

		uint8_t PoolIndex = BasePtr->PoolIndex;
		uint16_t BinSize = BasePtr->BinSize;

		// Get bundle that will be recycled into the thread shared cache
		FBundleNode* BundlesToRecycle = nullptr;
		if (FPerThreadFreeBlockLists* Lists = FPerThreadFreeBlockLists::Get())
		{
			// At this point we know that the thread local cache is full otherwise FMallocBinned2::FreeInternal
			// (FreeInline in unreal) would have early returned. Flush the FullBundle from the thread local cache into
			// the thread shared cache so we make space in the thread local cache for the passed Ptr (which points to a
			// bin), if the FullBundle cannot be recycled by the thread shared cache it gets returned by
			// `Lists->RecycleFullBundle`
			BundlesToRecycle = Lists->RecycleFullBundle(PoolIndex, Private::GGlobalRecycler);
			const bool bPushed = Lists->Free(Ptr, PoolIndex, BinSize); // Push the ptr into the thread local cache
			assert(bPushed); // As we just freed the full bundle this cache is expected to have room to push
			// UE_MBC_UPDATE_STATS(Lists->AllocatedMemory -= BinSize);
		}
		else
		{
			BundlesToRecycle = static_cast<FBundleNode*>(Ptr);
			BundlesToRecycle->NextNodeInCurrentBundle = nullptr;
		}

		// Return the bins in bundle to the respective PoolInfo tracking availability of the bins (By chaining to the
		// PoolInfo::FirstFreeBlock linked list) Afterward, if none of the bins in the PoolInfo are taken by client
		// code, nor a cache, we return the entire FreeBlock memory to the paged allocator which could subsequently try
		// to return the memory to the operating system
		if (BundlesToRecycle)
		{
			BundlesToRecycle->NextBundle = nullptr;
			Private::FreeBundles(*this, BundlesToRecycle, BinSize, PoolIndex);
#if UE_MB2_ALLOCATOR_STATS
			if (!Lists)
			{
				// Lists track their own stat track them instead in the global stat if we don't have lists
				AllocatedSmallPoolMemory.fetch_sub((int64) BinSize, std::memory_order_relaxed);
			}
#endif
		}
	}
	else if (Ptr)
	{
		std::lock_guard Lock(ExternalAllocMutex);
		FPoolInfo* Pool = Internal::FindPoolInfo(*this, Ptr);
		if (!Pool)
		{
			TINY_LOG(LogMemory, ELogVerbosity::Fatal, "FMallocBinned2 Attempt to free an unrecognized pointer %p", Ptr);
			return;
		}

		const size_t PoolOsBytes = Pool->GetOsAllocatedBytes();
		const size_t PoolOSRequestedBytes = Pool->GetOSRequestedBytes();

#if UE_MB2_ALLOCATOR_STATS
		AllocatedLargePoolMemory.fetch_sub((int64) PoolOSRequestedBytes, std::memory_order_relaxed);
		AllocatedLargePoolMemoryWAlignment.fetch_sub((int64) PoolOsBytes, std::memory_order_relaxed);
#endif

		assert(PoolOSRequestedBytes <=
			   PoolOsBytes); // FMallocBinned2::FreeExternal %d %d int32(PoolOSRequestedBytes), int32(PoolOsBytes));
		Pool->SetCanary(FPoolInfo::ECanary::Unassigned, true, false);

		// Free an OS allocation.
		CachedOSPageAllocator.Free(Ptr, PoolOsBytes, &ExternalAllocMutex,
								   /*bThreadIsTimeCritical*/ FPerThreadFreeBlockLists::Get() !=
										   nullptr /*&& GBinned2MoveOSFreesOffTimeCriticalThreads != 0*/);
	}
}
void FMallocBinned2::CanaryFail(const FFreeBlock* Block) const
{
	// Unreal here also conditionally compiles checks for
	// pre fork pr post fork checks
	TINY_LOG(
		LogMemory,
		ELogVerbosity::Fatal,
		"FMallocBinned2 Attempt to realloc an unrecognized block %p canary == 0x%x != 0x%x",
		reinterpret_cast<const void*>(Block),
		static_cast<uint32_t>(Block->CanaryAndForkState),
		static_cast<uint32_t>(CurrentCanary));
}

void FMallocBinned2::CanaryTest(const FFreeBlock* Block) const
{
	if (Block->CanaryAndForkState != CurrentCanary)
	{
		CanaryFail(Block);
	}
}

void* FMallocBinned2::AllocateMetaDataMemory(size_t Size)
{
	// LLM_PLATFORM_SCOPE(ELLMTag::FMalloc);
	Size = Align(Size, OsAllocationGranularity); // OsAllocationGranularity == 4096
	return FPlatformMemory::BinnedAllocFromOS(Size);
}

void FMallocBinned2::FreeMetaDataMemory(void* Ptr, size_t Size)
{
	if (Ptr)
	{
		Size = Align(Size, OsAllocationGranularity);
		FPlatformMemory::BinnedFreeToOS(Ptr, Size);
	}
}

uint32_t FMallocBinned2::PoolIndexToBinSize(uint32_t PoolIndex) const
{
	return SmallBinSizes[PoolIndex];
}

void FMallocBinned2::FreeBundles(FBundleNode* Bundles, uint32_t PoolIndex)
{
	uint16_t BinSize = PoolIndexToBinSize(PoolIndex);
	Private::FreeBundles(*this, Bundles, BinSize, PoolIndex);
}
