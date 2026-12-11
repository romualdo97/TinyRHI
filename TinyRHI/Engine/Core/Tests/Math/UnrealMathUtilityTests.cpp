#include <gtest/gtest.h>

#include "Math/UnrealMathUtility.h"

// Tests asymmetric linked list operation of the pool info object
TEST(UnrealMathUtility, Min)
{
	int Result = FMath::Min(4, 2, 3, 5, 9, 2, 1);
	ASSERT_EQ(Result, 1);
}