#pragma once
#include <cstdint>
#include <type_traits>

/**
 * Aligns a value to the nearest higher multiple of 'Alignment', which must be a power of two.
 *
 * @param  Val        The value to align.
 * @param  Alignment  The alignment value, must be a power of two.
 *
 * @return The value aligned up to the specified alignment.
 */
template <typename T>
constexpr T Align(T Val, uint64_t Alignment)
{
	static_assert(std::is_integral<T>::value || std::is_pointer<T>::value, "Align expects an integer or pointer type");

	// Assume
	// Alignment: 4 = 0b100
	// then
	// Alignment - 1: 0b11
	// 0 + 3 = 3    011		0
	// 1 + 3 = 4    100		100
	// 2 + 3 = 5    101		100
	// 3 + 3 = 6    110		100
	// 4 + 3 = 7    111		100
	// 5 + 3 = 8   1000		1000
	// 6 + 3 = 9   1001		1000
	// 7 + 3 = 10  1010		1000
	// 8 + 3 = 11  1011		1000
	// 9 + 3 = 12  1100		1100
	// 10 + 3 = 13 1101		1100
	// 11 + 3 = 14 1110		1100
	// 12 + 3 = 15 1111		1100
	// We're making the lowest bits zero to align
	return (T)(((uint64_t)Val + Alignment - 1) & ~(Alignment - 1));
}

/**
 * Aligns a value to the nearest lower multiple of 'Alignment', which must be a power of two.
 *
 * @param  Val        The value to align.
 * @param  Alignment  The alignment value, must be a power of two.
 *
 * @return The value aligned down to the specified alignment.
 */
template <typename T>
constexpr T AlignDown(T Val, uint64_t Alignment)
{
	static_assert(std::is_integral<T>::value || std::is_pointer<T>::value, "AlignDown expects an integer or pointer type");

	return (T)(((uint64_t)Val) & ~(Alignment - 1));
}

/**
 * Checks if a pointer is aligned to the specified alignment.
 *
 * @param  Val        The value to align.
 * @param  Alignment  The alignment value, must be a power of two.
 *
 * @return true if the pointer is aligned to the specified alignment, false otherwise.
 */
template <typename T>
constexpr bool IsAligned(T Val, uint64_t Alignment)
{
	static_assert(std::is_integral<T>::value || std::is_pointer<T>::value, "IsAligned expects an integer or pointer type");

	return !((uint64_t)Val & (Alignment - 1));
}