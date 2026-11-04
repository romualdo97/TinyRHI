#include "Containers/LockFreeList.h"
#include "HAL/TinyUnrealMemory.h"
#include "HAL/PlatformProcess.h"

void LockFreeTagCounterHasOverflowed()
{
	TINY_LOG(LogLockFreeList, ELogVerbosity::Log, "LockFree Tag has overflowed...(not a problem).");
	FPlatformProcess::SleepNoStats(.001f);
}

void LockFreeLinksExhausted(uint32_t TotalNum)
{
	TINY_LOG(LogLockFreeList, ELogVerbosity::Fatal, "Consumed %d lock free links; there are no more.", TotalNum);
}

void* LockFreeAllocLinks(size_t AllocSize)
{
	return FMemory::Malloc(AllocSize);
}

void LockFreeFreeLinks(size_t AllocSize, void* Ptr)
{
	FMemory::Free(Ptr);
}

FLockFreeLinkPolicy::TLinkPtr FLockFreeLinkPolicy::AllocLockFreeLink()
{
	// TODO: Implement
	return 0;
}

void FLockFreeLinkPolicy::FreeLockFreeLink(uint32_t Item)
{
	// TODO: Implement
}

FLockFreeLinkPolicy::TLinkAllocator FLockFreeLinkPolicy::LinkAllocator;
