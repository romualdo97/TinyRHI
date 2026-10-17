#pragma once
#include <intrin.h>
#include <cassert>
#include "CoreLogs.h"
#include "Logging/Log.h"
#include "Templates/AlignmentTemplates.h"


/**
 * Windows implementation of the Atomics OS functions
 */
struct FWindowsPlatformAtomics
{
	/**
	 * Performs an atomic exchange operation, which copies the address passed in as the
	 * second argument into the first argument, and returns the original address of the first.
	 * @param Dest Pointer to a memory destination that holds a memory address value
	 * @param Exchange The expected new address value that will be set at destination
	 * @return The originally read value at destination
	 */
	static void* InterlockedExchangePtr(void*volatile* Dest, void* Exchange)
	{
		// https://learn.microsoft.com/en-us/cpp/intrinsics/interlockedexchangepointer-intrinsic-functions?view=msvc-170
		// https://learn.microsoft.com/en-us/cpp/intrinsics/interlockedcompareexchange-intrinsic-functions?view=msvc-170
		// On a 64-bit system, the parameters are 64 bits and must be aligned on 64-bit boundaries. Otherwise,
		// the function fails. On a 32-bit system, the parameters are 32 bits and must be aligned on 32-bit boundaries.
		if (!IsAligned(Dest, sizeof(void*)))
		{
			assert(false && "InterlockedExchangePtr: Dest pointer is not aligned");
			// Commented as this might get inlined by other modules (like test) and in that case we would need to export LogWindows  
			// TINY_LOG(LogWindows, ELogVerbosity::Fatal, "Failed InterlockedExchangePtr, Dest[%p] pointer is not aligned to %llu", Dest, sizeof(void*))
		}

		return ::_InterlockedExchangePointer(Dest, Exchange);
	}

	/**
	 * Performs an atomic Compare-And-Set, which copies the address passed in as the
	 * second argument into the first argument if the value pointed by Dest is the same as the Comperand,
	 * and returns the original address of the first argument.
	 * @param Dest Pointer to a memory destination that holds a memory address value
	 * @param Exchange The expected new address value that will be set at destination
	 * @param Comperand The expected value at the address pointed by Dest
	 * @return The originally read value at destination
	 */
	static void* InterlockedCompareExchangePtr(void*volatile* Dest, void* Exchange, void* Comperand)
	{
		// https://learn.microsoft.com/en-us/cpp/intrinsics/interlockedexchangepointer-intrinsic-functions?view=msvc-170
		// https://learn.microsoft.com/en-us/cpp/intrinsics/interlockedcompareexchange-intrinsic-functions?view=msvc-170
		// On a 64-bit system, the parameters are 64 bits and must be aligned on 64-bit boundaries. Otherwise,
		// the function fails. On a 32-bit system, the parameters are 32 bits and must be aligned on 32-bit boundaries.
		if (!IsAligned(Dest, sizeof(void*)))
		{
			assert(false && "InterlockedCompareExchangePtr: Dest pointer is not aligned");
			// Commented as this might get inlined by other modules (like test) and in that case we would need to export LogWindows  
			//TINY_LOG(LogWindows, ELogVerbosity::Fatal, "Failed InterlockedCompareExchangePointer, Dest[%p] pointer is not aligned to %llu", Dest, sizeof(void*))
		}

		return ::_InterlockedCompareExchangePointer(Dest, Exchange, Comperand);
	}
};