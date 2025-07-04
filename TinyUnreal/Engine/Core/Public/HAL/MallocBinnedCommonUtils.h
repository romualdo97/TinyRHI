#pragma once
#include <cstdint>

#include "MallocBinnedCommon.h"
#include "PlatformAtomics.h"

namespace MallocBinnedPrivate
{
	/**
	 * A thread shared cache implemented using a lock free and cache friendly algorithm
	 * @tparam NumSmallPools Total pools that can be cached, should be the num of supported bin sizes
	 */
	template<int NumSmallPools>
	struct TGlobalRecycler
	{
		/**
		 * Push a bundle into the shared thread cache
		 * @param InPoolIndex The index of this pool in the table of pool by bin sizes
		 * @param InBundle The bundle to cache
		 * @return True if the bundle was cached, false otherwise
		 */
		bool PushBundle(uint32_t InPoolIndex, FMallocBinnedCommonBase::FBundleNode* InBundle)
		{
			constexpr uint32_t NumCachedBundles = FMath::Min<uint32_t>(GMallocBinnedMaxBundlesBeforeRecycle, UE_DEFAULT_GMallocBinnedMaxBundlesBeforeRecycle);
			for (uint32_t Slot = 0; Slot < NumCachedBundles; ++Slot)
			{
				if (Bundles[InPoolIndex].FreeBundles[Slot] == nullptr) // Load the cache entry in a not CAS context
				{
					if (FPlatformAtomics::InterlockedCompareExchangePtr(
						reinterpret_cast<void**>(&Bundles[InPoolIndex].FreeBundles[Slot]),
						InBundle,
						nullptr) == nullptr) // Originally loaded value during CAS instruction is still nullptr
					{
						return true;
					}
				}
			}
			return false;
		}

		FMallocBinnedCommonBase::FBundleNode* PopBundle(uint32_t InPoolIndex)
		{
			constexpr uint32_t NumCachedBundles = FMath::Min<uint32_t>(GMallocBinnedMaxBundlesBeforeRecycle, UE_DEFAULT_GMallocBinnedMaxBundlesBeforeRecycle);
			for (uint32_t Slot = 0; Slot < NumCachedBundles; ++Slot)
			{
				// Load the bundle in a not CAS context
				FMallocBinnedCommonBase::FBundleNode* Result = Bundles[InPoolIndex].FreeBundles[Slot];
				if (Result != nullptr)
				{
					// Nullify cache entry using a CAS instruction
					if (FPlatformAtomics::InterlockedCompareExchangePtr(
						reinterpret_cast<void**>(&Bundles[InPoolIndex].FreeBundles[Slot]),
						nullptr,
						Result) == Result) // Originally loaded value during CAS is the same as the one loaded previously
					{
						return Result;
					}
				}
			}
			return nullptr;
		}

		/**
		 * An entry to the bundles cache, it contains 8 bundle nodes and is aligned to a system cache line
		 */
		struct FBundlePointer
		{
			alignas(PLATFORM_CACHE_LINE_SIZE) FMallocBinnedCommonBase::FBundleNode* FreeBundles[UE_DEFAULT_GMallocBinnedMaxBundlesBeforeRecycle];

			FBundlePointer()
			{
				// Initialize null
				DefaultConstructItems<FMallocBinnedCommonBase::FBundleNode*>(FreeBundles, UE_DEFAULT_GMallocBinnedMaxBundlesBeforeRecycle);
			}
		};

		/**
		 * The address to the start of the Bundles cache is aligned to a system cache line, each element of the
		 * bundles cache is also aligned to a system cache line (See FBundlePointer above), this is an array
		 * where each entry represents bundles of specific size
		 */
		alignas(PLATFORM_CACHE_LINE_SIZE) FBundlePointer Bundles[NumSmallPools];
	};
}
