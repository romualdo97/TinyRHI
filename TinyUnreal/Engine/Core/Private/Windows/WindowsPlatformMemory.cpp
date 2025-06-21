#include <cassert>
#include <windows.h>
#include "Windows/WindowsPlatformMemory.h"
#include "HAL/PlatformMath.h"

FMalloc* FWindowsPlatformMemory::BaseAllocator()
{
    return nullptr;
}

const FPlatformMemoryConstants& FWindowsPlatformMemory::GetConstants()
{
    static FPlatformMemoryConstants	MemoryConstants;

    // No initialized?
    if (MemoryConstants.TotalPhysical == 0)
    {
        // Gather platform memory constants.
        MEMORYSTATUSEX MemoryStatusEx;
        memset(&MemoryStatusEx, 0, sizeof(MemoryStatusEx));
        MemoryStatusEx.dwLength = sizeof(MemoryStatusEx);
        ::GlobalMemoryStatusEx(&MemoryStatusEx);

        SYSTEM_INFO SystemInfo;
        memset(&SystemInfo, 0, sizeof(SystemInfo));
        ::GetSystemInfo(&SystemInfo);

        MemoryConstants.TotalPhysical = MemoryStatusEx.ullTotalPhys;
        // On Windows, ullTotalVirtual is artificial and represent the SKU limitation (128TB on Win10Pro) instead of the commit limit of the system we're after.
        // ullTotalPageFile represents PhysicalMemory + Disk Swap Space, which is the value we care about
        MemoryConstants.TotalVirtual = MemoryStatusEx.ullTotalPageFile;
        MemoryConstants.BinnedPageSize = SystemInfo.dwAllocationGranularity; // Use this so we get larger 64KiB pages, instead of 4KiB
        MemoryConstants.BinnedAllocationGranularity = SystemInfo.dwPageSize; // Use 4KiB pages for more efficient use of memory - 64KiB pages don't really exist on this CPU
        MemoryConstants.OsAllocationGranularity = SystemInfo.dwAllocationGranularity; // VirtualAlloc cannot allocate memory less than that
        MemoryConstants.PageSize = SystemInfo.dwPageSize;

        MemoryConstants.AddressLimit = FPlatformMath::RoundUpToPowerOfTwo64(MemoryConstants.TotalPhysical);

        // Add 999MB so it corresponds to the installed memory
        MemoryConstants.TotalPhysicalGB = (uint32_t)((MemoryConstants.TotalPhysical + 1024 * 1024 * 1024 - 1) / 1024 / 1024 / 1024);
    }

    return MemoryConstants;
}

void* FWindowsPlatformMemory::BinnedAllocFromOS(size_t Size)
{
    void* Ptr = ::VirtualAlloc(nullptr, Size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    // Unreal inform the Low Level Memory tracker here
    // LLM_IF_ENABLED(FLowLevelMemTracker::Get().OnLowLevelAlloc(ELLMTracker::Platform, Ptr, Size));
    return Ptr;
}

void FWindowsPlatformMemory::BinnedFreeToOS(void* Ptr, size_t Size)
{
    // Unreal inform the Low Level Memory tracker here
    // LLM_IF_ENABLED(FLowLevelMemTracker::Get().OnLowLevelFree(ELLMTracker::Platform, Ptr));

    // Windows maintains the size of allocation internally, so Size is unused
    assert(::VirtualFree(Ptr, Size, MEM_RELEASE));
}
