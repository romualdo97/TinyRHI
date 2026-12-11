#include <cassert>
#include "Windows/MinWindows.h"
#include "Windows/WindowsPlatformMemory.h"

#include "HAL/MallocBinned2.h"
#include "HAL/PlatformMath.h"

FMalloc* FWindowsPlatformMemory::CreateAllocator()
{
	if (AllocatorToUse == EMemoryAllocatorToUse::Binned2)
	{
		// We only have the malloc binned 2 so far, note how this is instanced using the system allocator
		return new FMallocBinned2();
	}

	return nullptr;
}

FMalloc* FWindowsPlatformMemory::BaseAllocator()
{
	// Unreal doesn't implement this function like here, which makes this code not thread safe in Unreal, however
	// they guarantee the thread safety at the FMemory::Malloc > FMemory::MallocExternal > FMemory::GCreateMalloc function
	// Here Unreal does:
	// Instance = nullptr; if (Instance) { return Instance |; BigChunkOfCode; return Instance;
	// Only initialization is thread safe, unreal code can suffer race conditions here, for TinyUnreal we make this
	// local static initialization thread safe for simplicity
	// https://learn.microsoft.com/en-us/cpp/build/reference/zc-threadsafeinit-thread-safe-local-static-initialization?view=msvc-170
	// https://godbolt.org/z/qvrbosevz
	static FMalloc* Instance = CreateAllocator();
    return Instance;
}

const FPlatformMemoryConstants& FWindowsPlatformMemory::GetConstants()
{
    static FPlatformMemoryConstants	MemoryConstants;

    // No initialized?
    if (MemoryConstants.TotalPhysical == 0)
    {
        // Gather platform memory constants. https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/ns-sysinfoapi-memorystatusex
        MEMORYSTATUSEX MemoryStatusEx;
        FMemory::Memset(&MemoryStatusEx, 0, sizeof(MemoryStatusEx));
        MemoryStatusEx.dwLength = sizeof(MemoryStatusEx);
        ::GlobalMemoryStatusEx(&MemoryStatusEx);

    	// https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/ns-sysinfoapi-system_info
        SYSTEM_INFO SystemInfo;
        FMemory::Memset(&SystemInfo, 0, sizeof(SystemInfo));
        ::GetSystemInfo(&SystemInfo);
    	
    	// VirtualAlloc: https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualalloc
    	
        MemoryConstants.TotalPhysical = MemoryStatusEx.ullTotalPhys;
        // On Windows, ullTotalVirtual is artificial and represent the SKU limitation (128TB on Win10Pro) instead of the commit limit of the system we're after.
        // ullTotalPageFile represents PhysicalMemory + Disk Swap Space, which is the value we care about
        MemoryConstants.TotalVirtual = MemoryStatusEx.ullTotalPageFile;
        MemoryConstants.BinnedPageSize = SystemInfo.dwAllocationGranularity; // Use this so we get larger 64KiB pages, instead of 4KiB
        MemoryConstants.BinnedAllocationGranularity = SystemInfo.dwPageSize; // Use 4KiB pages for more efficient use of memory - 64KiB pages don't really exist on this CPU
        MemoryConstants.OsAllocationGranularity = SystemInfo.dwAllocationGranularity; // VirtualAlloc cannot allocate memory less than that
        MemoryConstants.PageSize = SystemInfo.dwPageSize;

        MemoryConstants.AddressLimit = FPlatformMath::RoundUpToPowerOfTwo64(MemoryConstants.TotalPhysical);

        // Add (1 GiB - 1 Byte) to TotalPhysical so it corresponds to the installed memory, My PC says 127GiB without the add 
        MemoryConstants.TotalPhysicalGB = static_cast<uint32_t>((MemoryConstants.TotalPhysical + 1024 * 1024 * 1024 - 1) / 1024 / 1024 / 1024);
    }

    return MemoryConstants;
}

void* FWindowsPlatformMemory::BinnedAllocFromOS(size_t Size)
{
	// Kernel call to reserve memory
	// - Reserve is aligned to the current allocation granularity 2*16
	// - Commit is aligned to the page granularity 2**12
	// - Reserve | Commit is aligned to the allocation granularity
	// https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualalloc
    void* Ptr = ::VirtualAlloc(nullptr, Size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    // Unreal inform the Low Level Memory tracker here
    // LLM_IF_ENABLED(FLowLevelMemTracker::Get().OnLowLevelAlloc(ELLMTracker::Platform, Ptr, Size));
    return Ptr;
}

void FWindowsPlatformMemory::BinnedFreeToOS(void* Ptr, size_t Size)
{
    // Unreal inform the Low Level Memory tracker here
    // LLM_IF_ENABLED(FLowLevelMemTracker::Get().OnLowLevelFree(ELLMTracker::Platform, Ptr));

	// https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualfree
    // Windows maintains the size of allocation internally, so Size is unused
    assert(::VirtualFree(Ptr, 0 /* Size */, MEM_RELEASE) != 0); // Is invalid to pass size when MEM_RELEASE
}

