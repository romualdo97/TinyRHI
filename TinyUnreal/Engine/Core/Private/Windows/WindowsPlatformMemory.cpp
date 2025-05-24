#include "Windows/WindowsPlatformMemory.h"
#include "Microsoft/MicrosoftPlatformMath.h"

#include <cassert>
#include <windows.h>

/**
 * An asymmetric linked list,
 * supports easy insertions at the front/beginning of the list
 * or at a given node by providing a Node->Next pointer,
 * as well as removals at arbitrary positions, e.g.:
 * ```
 * A.Link(Head); // Head -> A
 * B.Link(Head); // Head -> B -> A
 * C.Link(Head); // Head -> C -> B -> A
 * B.Unlink();   // Head -> C -> A
 * B.Link(A.Next)// Head -> C -> A -> B
 * ```
 * See https://stackoverflow.com/questions/30403209/what-is-the-need-for-asymmetric-linked-list
 */
struct FPoolInfo
{
    uint8_t Id = 0;

    /**
     * Pointer to the next pool, aka: next node in the singly linked list
     */
    FPoolInfo*  Next;

    /**
     * Unreal: Pointer to whichever pointer points to this pool.
     * Points to the Head/Start pointer if this is the first node in the linked list,
     * Otherwise, points to the address of the `Next` pointer in the previous node
     * e.g. given the linked list `Head -> B -> A` the following is true:
     * AddressOf(Head) == B.PtrToPrevNext and AddressOf(B.Next) == A.PtrToPrevNext
     */
    FPoolInfo** PtrToPrevNext;

    FPoolInfo()
        : Next(nullptr)
        , PtrToPrevNext(nullptr)
    {
        static uint8_t IdGen = 0;
        Id = ++IdGen;
    }

    /**
     * Updates the Head of the linked list to be this node, or update the Node->Next pointer of a given node,
     * the passed pointer will be modified.
     * e.g. given Head -> A and B.Link(Head)
     * - `Head` will point to `B`
     * - `B` will point to `A`
     * - `B.PtrToPrevNext` will point to `AddressOf(Head)`
     * - `A.PtrToPrevNext` will point to `AddressOf(B.Next)`
     * Which is equivalent to Head -> B -> A
     *
     * @param Head A reference to the pointer that holds the head of the linked list or an arbitrary Node->Next
     */
    void Link(FPoolInfo*& Head)
    {
        // If null this is the first node added to the linked list,
        // Unreal names the argument `Head` as `PrevNext` which is confusing as hell
        if (Head)
        {
            // Given the linked list `Head -> Other` and the node `this`
            // - `Other->PtrToPrevNext` will point to `AddressOf(this->Next)`
            Head->PtrToPrevNext = &Next;
        }

        // Given the linked list `Head -> Other` and the node `this`
        // - `this->Next` will point to `Other`
        Next            = Head;

        // Given the linked list `Head -> Other` and the node `this`
        // - `this->PtrToPrevNext` will point to AddressOf(Head)
        PtrToPrevNext   = &Head;

        // Given the linked list `Head -> Other` and the node `this`
        // - `Head` will point to `this`
        Head            = this;
    }

    /**
     * Remove this node from the `Next` chain of the linked list nodes
     * e.g.
     * Given Head -> A -> B and A.Unlink()
     * - `B.PtrToPrevNext` will be AddressOf(Head)
     * - `Head.Next` will be B
     */
    void Unlink() const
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
};

FMalloc* FWindowsPlatformMemory::BaseAllocator()
{
    return nullptr;
}

const FPlatformMemoryConstants& FWindowsPlatformMemory::GetConstants()
{
    static FPlatformMemoryConstants	MemoryConstants;

    // {
        // Studying the PoolInfo linked list
        FPoolInfo* Head = nullptr;
        FPoolInfo** HeadAddress = &Head;

        FPoolInfo NodeA;
        FPoolInfo* NodeA_Address = &NodeA;
        uint8_t* NodeA_IdAddress = &NodeA.Id;
        FPoolInfo** NodeA_NextAddress = &NodeA.Next;
        FPoolInfo*** NodeA_PrevNextAddress = &NodeA.PtrToPrevNext;

        FPoolInfo NodeB;
        FPoolInfo* NodeB_Address = &NodeB;
        uint8_t* NodeB_IdAddress = &NodeB.Id;
        FPoolInfo** NodeB_NextAddress = &NodeB.Next;
        FPoolInfo*** NodeB_PrevNextAddress = &NodeB.PtrToPrevNext;

        FPoolInfo NodeC;
        FPoolInfo* NodeC_Address = &NodeC;
        uint8_t* NodeC_IdAddress = &NodeC.Id;
        FPoolInfo** NodeC_NextAddress = &NodeC.Next;
        FPoolInfo*** NodeC_PrevNextAddress = &NodeC.PtrToPrevNext;

        NodeA.Link(Head);
        NodeB.Link(Head);
        NodeC.Link(Head);

        NodeA.Unlink();
        NodeA.Link(NodeC.Next);
    // }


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
