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
	// Unreal names the argument `Head` as `PrevNext` which is confusing as hell
	if (PrevNext)
	{
		// Given the linked list `Head -> Other` and the node `this`
		// - `Other->PtrToPrevNext` will point to `AddressOf(this->Next)`
		PrevNext->PtrToPrevNext = &Next;
	}

	// Given the linked list `Head -> Other` and the node `this`
	// - `this->Next` will point to `Other`
	Next            = PrevNext;

	// Given the linked list `Head -> Other` and the node `this`
	// - `this->PtrToPrevNext` will point to AddressOf(Head)
	PtrToPrevNext   = &PrevNext;

	// Given the linked list `Head -> Other` and the node `this`
	// - `Head` will point to `this`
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
