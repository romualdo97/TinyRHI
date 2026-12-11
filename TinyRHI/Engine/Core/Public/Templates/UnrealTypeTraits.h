#pragma once

#include <type_traits>

/** Checks if the type can be constructed by a memzero operation, false means that it requires  to call a constructor. */
template <class T>
struct TIsZeroConstructType
{
	constexpr static bool Value = std::disjunction_v<
		std::is_enum<T>,
		std::is_arithmetic<T>,
		std::is_pointer<T>>;
};
