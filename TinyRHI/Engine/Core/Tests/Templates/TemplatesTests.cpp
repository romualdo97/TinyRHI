#include <gtest/gtest.h>

#include "Templates/AlignmentTemplates.h"

// Tests return of the align function
TEST(Templates, Align)
{
	EXPECT_EQ(0, Align(0, 4));
	EXPECT_EQ(4, Align(1, 4));
	EXPECT_EQ(4, Align(2, 4));
	EXPECT_EQ(4, Align(3, 4));
	EXPECT_EQ(4, Align(4, 4));
	EXPECT_EQ(8, Align(5, 4));
}