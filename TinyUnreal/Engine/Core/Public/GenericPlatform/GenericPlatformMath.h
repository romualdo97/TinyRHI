#pragma once
#include <type_traits>

/**
 * Generic implementation for most platforms
 */
struct FGenericPlatformMath
{
	/** Returns lower value in a generic way */
	template <typename T>
	[[nodiscard]] static constexpr T Min(T A, T B)
	{
		// Unreal Says: Even though this should be covered by the variadic, we still need this overload because of the many instances of
		// FMath::Min<T>(a, b) with an explicit template parameter, which needs to continue to be supported.

		return (A < B) ? A : B;
	}

	template <
		typename T, typename... OtherTypes>
		requires (std::is_same_v<T, OtherTypes> && ...) // Unfold expressions https://en.cppreference.com/w/cpp/language/fold.html
	[[nodiscard]] static constexpr T Min(T A, OtherTypes... Others)
	{
		if constexpr (sizeof...(OtherTypes) > 0)
		{
			A = FGenericPlatformMath::Min(A, FGenericPlatformMath::Min(Others...));
		}
		return A;
	}
};