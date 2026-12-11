#pragma once
#include "HAL/PlatformMath.h"

struct FMath : public FPlatformMath
{
	template<typename T>
	[[nodiscard]] static constexpr bool IsPowerOfTwo(T Value)
	{
		return ((Value & (Value - 1)) == (T)0);
	}
};
