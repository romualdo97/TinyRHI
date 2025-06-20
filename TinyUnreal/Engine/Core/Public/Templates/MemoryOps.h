#pragma once

#include <cstdint>
#include "UnrealTypeTraits.h"
#include "HAL/TinyUnrealMemory.h"

/**
 * Default constructs a range of items in memory.
 *
 * @param	Elements	The address of the first memory location to construct at.
 * @param	Count		The number of elements to destruct.
 */
template <typename ElementType, typename SizeType>
requires (sizeof(ElementType) > 0 && TIsZeroConstructType<ElementType>::Value) // The sizeof here is to avoid calling this function with incomplete types the > 0 part is not important, only sizeof which cannot be called on incomplete types
void DefaultConstructItems(void* Address, SizeType Count)
{
	FMemory::Memset(Address, 0, sizeof(ElementType) * Count);
}

template <typename ElementType, typename SizeType>
requires (sizeof(ElementType) > 0 && !TIsZeroConstructType<ElementType>::Value) // This overload is used when we need to call object's constructors to initialize the memory
void DefaultConstructItems(void* Address, SizeType Count)
{
	ElementType* Element = reinterpret_cast<ElementType*>(Address);
	while (Count)
	{
		::new(reinterpret_cast<void*>(Element)) ElementType;
		--Count;
		++Element;
	}
}