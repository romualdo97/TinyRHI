#include <gtest/gtest.h>
#include "Containers/LockFreeList.h"

// Test TLockFreeAllocOnceIndexedAllocator operations
TEST(LockFreeList, BlockAllocatorUsage)
{
	struct DummyStruct {};
	TLockFreeAllocOnceIndexedAllocator<DummyStruct, /*MaxTotalItems*/ 5, /*ItemPerPage*/3> Allocator;
	//EXPECT_EQ(Allocator.GetItem(0),  nullptr); // romu revisit
	EXPECT_DEATH(DummyStruct* MyVar = Allocator.GetItem(0), "Invalid item's index, the item is non-existent");
	
	// Test that 3 items got allocated
	uint32_t Count = 3;
	uint32_t FirstItem = Allocator.Alloc(Count);
	uint32_t CurrentItem;
	for (CurrentItem = FirstItem; CurrentItem < FirstItem + Count; ++CurrentItem)
	{
		DummyStruct* MyVar = Allocator.GetItem(CurrentItem);
		EXPECT_NE(MyVar, nullptr);
	}
	
	// Expect failure on next item request as the first block of 3 items got exhausted
	EXPECT_DEATH(DummyStruct* MyVar = Allocator.GetItem(CurrentItem), "Invalid item's index, the item is non-existent");
	
	// Test that 2 items got allocated
	Count = 2;
	FirstItem = Allocator.Alloc(Count);
	for (CurrentItem = FirstItem; CurrentItem < FirstItem + Count; ++CurrentItem)
	{
		DummyStruct* MyVar = Allocator.GetItem(CurrentItem);
		EXPECT_NE(MyVar, nullptr);
	}
	
	// Check that a new allocation will fail even when the block as one remaining wasted item
	EXPECT_DEATH(FirstItem = Allocator.Alloc(1), "Consumed \\d+ lock free links; there are no more.");
}