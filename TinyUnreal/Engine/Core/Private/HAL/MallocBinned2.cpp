#include "HAL/MallocBinned2.h"

#include "CoreLogs.h"
#include "Logging/Log.h"

namespace
{
	uint32_t GMB2PageSize = 0;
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
		TINY_LOG(LogMemory, ELogVerbosity::Error, "MallocBinned2 Corruption Canary was 0x%x, should be 0x%x", int32_t(Canary), int32_t(ShouldBe));
		assert(false);
	}
}

void FMallocBinned2::FPoolInfo::SetCanary(ECanary ShouldBe, bool bPreexisting, bool bGuaranteedToBeNew)
{
	// TODO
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

void FMallocBinned2::FPoolInfo::Unlink()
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
	assert(InRequestedBytes != 0);                // Shouldn't be pooling zero byte allocations
	assert(InAllocatedBytes >= InRequestedBytes); // We must be allocating at least as much as we requested
	// assert(IsSupportedSize(InRequestedBytes)); // TODO We must be allocating a size we can store

	// How many times is 2^MIN_SMALL_POOL_ALIGNMENT contained in the requested bytes
	// InRequestedBytes / 2^MIN_SMALL_POOL_ALIGNMENT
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
	// { TODO
	// 	std::scoped_lock Lock(Allocator.ExternalAllocMutex);
	// 	FreePtr = Allocator.CachedOSPageAllocator.Allocate(GMB2PageSize, FMemory::AllocationHints::SmallPool);
	// }
	// if (!FreePtr)
	// {
	// 	OutOfMemory(GMB2PageSize);
	// }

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
	return nullptr;
}

FMallocBinned2::FMallocBinned2()
{
}

FMallocBinned2::~FMallocBinned2()
{
}

void* FMallocBinned2::Malloc(SIZE_T Size, uint32_t Alignment)
{
	return nullptr;
}

void* FMallocBinned2::Realloc(void* Ptr, size_t NewSize, uint32_t Alignment)
{
	return nullptr;
}

void FMallocBinned2::Free(void* Ptr)
{
}

size_t FMallocBinned2::QuantizeSize(size_t Count, uint32_t Alignment)
{
	return TMallocBinnedCommon<FMallocBinned2, UE_MB2_MAX_SMALL_POOL_SIZE, UE_MB2_SMALL_POOL_COUNT>::QuantizeSize(Count, Alignment);
}

bool FMallocBinned2::GetAllocationSize(void* Original, size_t& SizeOut)
{
	return TMallocBinnedCommon<FMallocBinned2, UE_MB2_MAX_SMALL_POOL_SIZE, UE_MB2_SMALL_POOL_COUNT>::GetAllocationSize(Original, SizeOut);
}

void FMallocBinned2::Trim(bool bTrimThreadCaches)
{
	TMallocBinnedCommon<FMallocBinned2, UE_MB2_MAX_SMALL_POOL_SIZE, UE_MB2_SMALL_POOL_COUNT>::Trim(bTrimThreadCaches);
}

bool FMallocBinned2::IsInternallyThreadSafe() const
{
	return TMallocBinnedCommon<FMallocBinned2, UE_MB2_MAX_SMALL_POOL_SIZE, UE_MB2_SMALL_POOL_COUNT>::IsInternallyThreadSafe();
}

bool FMallocBinned2::UseSmallAlloc(size_t Size, uint32_t Alignment)
{
	return false;
}

void* FMallocBinned2::MallocInternal(size_t Size, uint32_t Alignment)
{
	return nullptr;
}

void* FMallocBinned2::MallocSelect(size_t Size, uint32_t Alignment, bool bUseSmallPool)
{
	return nullptr;
}

void* FMallocBinned2::MallocSelect(size_t Size, uint32_t Alignment)
{
	return nullptr;
}

void* FMallocBinned2::MallocExternalSmall(size_t Size, uint32_t Alignment)
{
	return nullptr;
}

void* FMallocBinned2::MallocExternalLarge(size_t Size, uint32_t Alignment)
{
	return nullptr;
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
}

void FMallocBinned2::FreeExternal(void* Ptr)
{
}

void FMallocBinned2::CanaryFail(const FFreeBlock* Block) const
{
}

void FMallocBinned2::CanaryTest(const FFreeBlock* Block) const
{
}

void* FMallocBinned2::AllocateMetaDataMemory(size_t Size)
{
	return nullptr;
}

void FMallocBinned2::FreeMetaDataMemory(void* Ptr, size_t Size)
{
}

uint32_t FMallocBinned2::PoolIndexToBinSize(uint32_t PoolIndex) const
{
	return 0;
}

void FMallocBinned2::FreeBundles(FBundleNode* Bundles, uint32_t PoolIndex)
{
}

void FMallocBinned2::FlushCurrentThreadCacheInternal(bool bNewEpochOnly)
{
}
