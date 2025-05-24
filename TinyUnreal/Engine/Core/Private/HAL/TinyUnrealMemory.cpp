#include "HAL/TinyUnrealMemory.h"
#include "HAL/PlatformMemory.h"
#include "HAL/MemoryBase.h"

void* FMemory::Malloc(size_t ByteCount, uint32_t AddressAlignment)
{
    return nullptr;
}

void* FMemory::Realloc(void* Original, uint32_t ByteCount, uint32_t AddressAlignment)
{
    return nullptr;
}

void FMemory::Free(void* Original)
{
}

size_t FMemory::GetAllocSize(void* Original)
{
    return 0;
}

size_t FMemory::QuantizeSize(size_t ByteCount, uint32_t AddressAlignment)
{
    return 0;
}

void FMemory::Trim(bool bTrimThreadCaches)
{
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
