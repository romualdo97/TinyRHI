#include "HAL/TinyUnrealMemory.h"
#include "HAL/PlatformMemory.h"
#include "HAL/MemoryBase.h"

void FMemory::SetupTLSCachesOnCurrentThread()
{
	GetMalloc()->SetupTLSCachesOnCurrentThread();
}

void FMemory::ClearAndDisableTLSCachesOnCurrentThread()
{
	GetMalloc()->ClearAndDisableTLSCachesOnCurrentThread();
}

void* FMemory::Malloc(size_t ByteCount, uint32_t AddressAlignment)
{
    return GetMalloc()->Malloc(ByteCount, AddressAlignment);
}

void* FMemory::Realloc(void* Original, uint32_t ByteCount, uint32_t AddressAlignment)
{
	return GetMalloc()->Realloc(Original, ByteCount, AddressAlignment);
}

void FMemory::Free(void* Original)
{
	return GetMalloc()->Free(Original);
}

size_t FMemory::GetAllocSize(void* Original)
{
	// TODO
    return 0;
}

size_t FMemory::QuantizeSize(size_t ByteCount, uint32_t AddressAlignment)
{
	// TODO
    return 0;
}

void FMemory::Trim(bool bTrimThreadCaches)
{
	GetMalloc()->Trim(bTrimThreadCaches);
}

FMalloc* FMemory::GetMalloc()
{
    return FPlatformMemory::BaseAllocator();
}

void* FUseSystemMallocForNew::operator new(size_t Size)
{
    return FMemory::SystemMalloc(Size);
}

void FUseSystemMallocForNew::operator delete(void* Ptr)
{
    return FMemory::SystemFree(Ptr);
}

void* FUseSystemMallocForNew::operator new [](size_t Size)
{
    return FMemory::SystemMalloc(Size);
}

void FUseSystemMallocForNew::operator delete [](void* Ptr)
{
    FMemory::SystemFree(Ptr);
}
