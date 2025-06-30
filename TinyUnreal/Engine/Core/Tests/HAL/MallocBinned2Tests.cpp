#include <gtest/gtest.h>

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

