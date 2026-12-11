#include <chrono>
#include <cmath>
#include <gtest/gtest.h>
#include <inttypes.h>

#include "HAL/MallocBinned2.h"

// Tests asymmetric linked list operation of the pool info object
TEST(MallocBinned2, PoolInfoAsymmetricLinkedList)
{
	FMallocBinned2::FPoolInfo* Head = nullptr;
	FMallocBinned2::FPoolInfo** HeadAddress = &Head;

	FMallocBinned2::FPoolInfo NodeA;
	FMallocBinned2::FPoolInfo* NodeA_Address = &NodeA;
	FMallocBinned2::FPoolInfo** NodeA_NextAddress = &NodeA.Next;
	FMallocBinned2::FPoolInfo*** NodeA_PrevNextAddress = &NodeA.PtrToPrevNext;

	FMallocBinned2::FPoolInfo NodeB;
	FMallocBinned2::FPoolInfo* NodeB_Address = &NodeB;
	FMallocBinned2::FPoolInfo** NodeB_NextAddress = &NodeB.Next;
	FMallocBinned2::FPoolInfo*** NodeB_PrevNextAddress = &NodeB.PtrToPrevNext;

	FMallocBinned2::FPoolInfo NodeC;
	FMallocBinned2::FPoolInfo* NodeC_Address = &NodeC;
	FMallocBinned2::FPoolInfo** NodeC_NextAddress = &NodeC.Next;
	FMallocBinned2::FPoolInfo*** NodeC_PrevNextAddress = &NodeC.PtrToPrevNext;

	// Head -> NodeA
	NodeA.Link(Head);
	EXPECT_EQ(Head, NodeA_Address);

	EXPECT_EQ(NodeA.Next, nullptr);
	EXPECT_EQ(NodeA.PtrToPrevNext, HeadAddress);

	// Head -> NodeB -> NodeA
	NodeB.Link(Head);
	EXPECT_EQ(Head, NodeB_Address);

	EXPECT_EQ(NodeB.Next, NodeA_Address);
	EXPECT_EQ(NodeB.PtrToPrevNext, HeadAddress);

	EXPECT_EQ(NodeA.Next, nullptr);
	EXPECT_EQ(NodeA.PtrToPrevNext, NodeB_NextAddress);

	// Head -> NodeC -> NodeB -> NodeA
	NodeC.Link(Head);
	EXPECT_EQ(Head, NodeC_Address);

	EXPECT_EQ(NodeC.Next, NodeB_Address);
	EXPECT_EQ(NodeC.PtrToPrevNext, HeadAddress);

	EXPECT_EQ(NodeB.Next, NodeA_Address);
	EXPECT_EQ(NodeB.PtrToPrevNext, NodeC_NextAddress);

	EXPECT_EQ(NodeA.Next, nullptr);
	EXPECT_EQ(NodeA.PtrToPrevNext, NodeB_NextAddress);

	// Head -> NodeC -> NodeB
	NodeA.Unlink();
	EXPECT_EQ(Head, NodeC_Address);

	EXPECT_EQ(NodeC.Next, NodeB_Address);
	EXPECT_EQ(NodeC.PtrToPrevNext, HeadAddress);

	EXPECT_EQ(NodeB.Next, nullptr);
	EXPECT_EQ(NodeB.PtrToPrevNext, NodeC_NextAddress);

	// Head -> NodeC -> NodeA -> NodeB
	NodeA.Link(NodeC.Next);
	EXPECT_EQ(Head, NodeC_Address);

	EXPECT_EQ(NodeC.Next, NodeA_Address);
	EXPECT_EQ(NodeC.PtrToPrevNext, HeadAddress);

	EXPECT_EQ(NodeA.Next, NodeB_Address);
	EXPECT_EQ(NodeA.PtrToPrevNext, NodeC_NextAddress);

	EXPECT_EQ(NodeB.Next, nullptr);
	EXPECT_EQ(NodeB.PtrToPrevNext, NodeA_NextAddress);
}

// Tests MallocBinned2 singleton
TEST(MallocBinned2, IsSingleton)
{
	// Assume that MallocBinned2 is active
	FPlatformMemory::AllocatorToUse = FPlatformMemory::EMemoryAllocatorToUse::Binned2;
	FMalloc* AllocatorA = FPlatformMemory::BaseAllocator();
	FMalloc* AllocatorB = FPlatformMemory::BaseAllocator();
	EXPECT_EQ(AllocatorA, AllocatorB);
}

// Tests MallocBinned2 singleton
TEST(MallocBinned2, ThreadSafeSingleton)
{
	// Assume that MallocBinned2 is active
	FPlatformMemory::AllocatorToUse = FPlatformMemory::EMemoryAllocatorToUse::Binned2;
	static FMalloc* AllocatorA = nullptr;
	static FMalloc* AllocatorB = nullptr;

	std::thread ThreadA(
		[]()
		{
			AllocatorA = FPlatformMemory::BaseAllocator();
		});

	std::thread ThreadB(
		[]()
		{
			AllocatorB = FPlatformMemory::BaseAllocator();
		});

	ThreadA.join();
	ThreadB.join();

	EXPECT_EQ(AllocatorA, AllocatorB);
}


void PrintKey(uint64_t Collision, uint64_t BucketIndex, uint64_t PoolIndex, uint64_t BinAddress)
{
	constexpr uint32_t BitsForRelativeBinAddress = 16;
	constexpr uint32_t BitsForPoolIndex = 11;
	constexpr uint32_t BitsForBucketIndex = 10;
	constexpr uint32_t BitsForCollision = 64 - BitsForPoolIndex - BitsForBucketIndex - BitsForRelativeBinAddress;

	uint32_t MaxPoolIndex = pow(2, BitsForPoolIndex);
	uint32_t MaxBucketIndex = pow(2, BitsForBucketIndex); // For 128GiB physical ram
	uint32_t MaxCollisionIndex = pow(2, BitsForCollision);

	assert(PoolIndex < MaxPoolIndex);
	assert(BucketIndex < MaxBucketIndex);
	assert(Collision < MaxCollisionIndex);

	size_t Key = 
		(Collision      << BitsForBucketIndex << BitsForPoolIndex << BitsForRelativeBinAddress) |
		(BucketIndex                          << BitsForPoolIndex << BitsForRelativeBinAddress) |
		(PoolIndex                                                << BitsForRelativeBinAddress) |
		BinAddress;

	printf(
		"0x%016" PRIX64 " %08" PRIX32 " | %04" PRIX16 " | %04" PRIX16 " | %04" PRIX16 "\n",
		Key,
		Collision,
		BucketIndex,
		PoolIndex,
		BinAddress);
}

// Malloc timing
TEST(MallocBinned2, MallocTiming)
{
	PrintKey(0, 229, 15, 16*2);
	// PrintKey(0, 229, 10, 16*9);
	// PrintKey(0, 1, 300, 16*10);

	// Sore pointers in stack to avoid extra dynamic allocation for the test
	uint16_t TotalBins = 0; // Pointers to bins of 16 bytes
	void* Pointers[4096 - /*Minus 1 bin for the block header*/ 1 + /** 1 extra allocation to force a new pool */ 1];
	
	// Assume that MallocBinned2 is active
	EXPECT_EQ(FPlatformMemory::AllocatorToUse, FPlatformMemory::EMemoryAllocatorToUse::Binned2);
	FMemory::SetupTLSCachesOnCurrentThread();
	
	// First allocation ~45us ~56us
	const std::chrono::time_point<std::chrono::high_resolution_clock> FirstAllocationStartTime = std::chrono::high_resolution_clock::now();
	void* AllocA = FMemory::Malloc(8);
	Pointers[TotalBins++] = AllocA;
	// FMemory::Free(AllocA); // commented to avoid double free at for loop that traverses the Pointers array
	const std::chrono::time_point<std::chrono::high_resolution_clock> FirstAllocationEndTime = std::chrono::high_resolution_clock::now();
	const std::chrono::microseconds FirstAllocationDuration = std::chrono::duration_cast<std::chrono::microseconds>(FirstAllocationEndTime - FirstAllocationStartTime);
	
	// Exhaust the added 32 allocations in the thread local cache
	for (uint8_t Count = 0; Count < 32; ++Count)
	{
		// Local thread allocations ~0us ~2us
		const std::chrono::time_point<std::chrono::high_resolution_clock> ThreadLocalAllocationStartTime = std::chrono::high_resolution_clock::now();
		AllocA = FMemory::Malloc(8);
		Pointers[TotalBins++] = AllocA;
		const std::chrono::time_point<std::chrono::high_resolution_clock> ThreadLocalAllocationEndTime = std::chrono::high_resolution_clock::now();
		const std::chrono::microseconds ThreadLocalAllocationDuration = std::chrono::duration_cast<std::chrono::microseconds>(ThreadLocalAllocationEndTime - ThreadLocalAllocationStartTime);
		EXPECT_LT(ThreadLocalAllocationDuration, FirstAllocationDuration); // Just added for debugging
	}
	
	// Exhaust the full block page of bins
	uint32_t RemainingBins = 4096 - 32 /* First 32 extra Allocations */ - 1 /* First Allocations */ - 1 /* Bin For Header block */;
	for (uint32_t Count = 0; Count < RemainingBins; ++Count)
	{
		// Local thread allocations ~0us ~2us
		const std::chrono::time_point<std::chrono::high_resolution_clock> AllocationStartTime = std::chrono::high_resolution_clock::now();
		AllocA = FMemory::Malloc(8);
		Pointers[TotalBins++] = AllocA;
		const std::chrono::time_point<std::chrono::high_resolution_clock> AllocationEndTime = std::chrono::high_resolution_clock::now();
		const std::chrono::microseconds AllocationDuration = std::chrono::duration_cast<std::chrono::microseconds>(AllocationEndTime - AllocationStartTime);
		EXPECT_LT(AllocationDuration, FirstAllocationDuration); // Just added for debugging
	}
	
	// Exhausted the first pool ~10u ~12u
	// const std::chrono::time_point<std::chrono::high_resolution_clock> AllocationWithKernelCallStartTime = std::chrono::high_resolution_clock::now();
	// AllocA = FMemory::Malloc(8);
	// Pointers[Index++] = AllocA;
	// const std::chrono::time_point<std::chrono::high_resolution_clock> AllocationWithKernelCallEndTime = std::chrono::high_resolution_clock::now();
	// const std::chrono::microseconds AllocationWithKernelCallDuration = std::chrono::duration_cast<std::chrono::microseconds>(AllocationWithKernelCallEndTime - AllocationWithKernelCallStartTime);
	
	for (uint32_t Index = 0; Index < TotalBins; ++Index)
	{
		FMemory::Free(Pointers[Index]);
	}
	
	FMemory::Trim();
	FMemory::ClearAndDisableTLSCachesOnCurrentThread();
}
