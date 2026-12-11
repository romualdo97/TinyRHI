#include <gtest/gtest.h>

#include "HAL/PlatformAtomics.h"

TEST(PlatformAtomics, SingleThreadPointerExchange)
{
	char Buffer[16];
	char* BufferPtr = Buffer;

	void** DestPtr = reinterpret_cast<void**>(&BufferPtr);
	DestPtr = reinterpret_cast<void**>(reinterpret_cast<size_t>(DestPtr)); // Apply some offset
	EXPECT_EQ(true, IsAligned(DestPtr, 8));

	void* OriginalAddress = FPlatformAtomics::InterlockedExchangePtr(DestPtr, nullptr);
	EXPECT_EQ(BufferPtr, nullptr);
	EXPECT_EQ(OriginalAddress, Buffer);
}