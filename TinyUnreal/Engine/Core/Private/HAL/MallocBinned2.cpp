#include "HAL/MallocBinned2.h"

#include "CoreLogs.h"
#include "Logging/Log.h"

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
