#pragma once

#include "MallocBinnedCommon.h"
#include "PlatformAtomics.h"
#include <cstdint>
#include <chrono>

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
			constexpr auto NumCachedBundles = FMath::Min<uint32_t>(GMallocBinnedMaxBundlesBeforeRecycle, UE_DEFAULT_GMallocBinnedMaxBundlesBeforeRecycle);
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

/**
 * Utility functions to flush thread load caches
 */
class FMallocBinnedCommonUtils
{
public:
	/**
	 * Pops the Partial and Full bundles from the thread local cache
	 * @tparam AllocType MallocBinned2 or MallocBinned3 in unreal
	 * @param Allocator Allocator instance
	 * @param FreeBlockLists Thread-local cache to flush
	 */
	template <class AllocType>
	static void TrimThreadFreeBlockLists(AllocType& Allocator, typename AllocType::FPerThreadFreeBlockLists* FreeBlockLists)
	{
		if (FreeBlockLists)
		{
			// TRACE_CPUPROFILER_EVENT_SCOPE(FMallocBinnedCommonUtils::TrimThreadFreeBlockLists);

			for (int32_t PoolIndex = 0; PoolIndex != AllocType::NUM_SMALL_POOLS; ++PoolIndex)
			{
				// Pops the Partial and Full bundles from the cache
				typename AllocType::FBundleNode* Bundles = FreeBlockLists->PopBundles(PoolIndex);
				if (Bundles)
				{
					Allocator.FreeBundles(Bundles, PoolIndex);
				}
			}
		}
	}

	/**
	 * Try to update the trim epoch of the thread-local cache, if succeeded, flush local cache, display a warning if flush took long
	 * @tparam AllocType MallocBinned2 or MallocBinned3 in unreal
	 * @param Allocator Allocator instance
	 * @param bNewEpochOnly Thread local cache will be flushed only if the Allocator.MemoryTrimEpoch is newer
	 * than the thread local cache trim epoch
	 */
	template <class AllocType>
	static void FlushCurrentThreadCache(AllocType& Allocator, bool bNewEpochOnly = false)
	{
		if (typename AllocType::FPerThreadFreeBlockLists* Lists = AllocType::FPerThreadFreeBlockLists::Get())
		{
			if (Lists->UpdateEpoch(Allocator.MemoryTrimEpoch.load(std::memory_order_relaxed)) || !bNewEpochOnly)
			{
				// TRACE_CPUPROFILER_EVENT_SCOPE(FMallocBinnedCommonUtils::FlushCurrentThreadCache);
				// QUICK_SCOPE_CYCLE_COUNTER(STAT_FMallocBinnedCommonUtils_FlushCurrentThreadCache);

				const std::chrono::time_point<std::chrono::high_resolution_clock> StartTimeTrim = std::chrono::high_resolution_clock::now();
				TrimThreadFreeBlockLists(Allocator, Lists);
				const std::chrono::time_point<std::chrono::high_resolution_clock> EndTimeTrim = std::chrono::high_resolution_clock::now();

				const std::chrono::milliseconds WaitForTrimTime = std::chrono::duration_cast<std::chrono::seconds>(StartTimeTrim - EndTimeTrim);
				const std::chrono::milliseconds GMallocBinnedFlushThreadCacheMaxWaitTime(200); // 0.2 Unreal does this in a CVar
				if (WaitForTrimTime > GMallocBinnedFlushThreadCacheMaxWaitTime)
				{
					TINY_LOG(
						LogMemory,
						ELogVerbosity::Warning,
						"FMalloc%s took %lld milliseconds to wait for mutex AND trim.",
						Allocator.GetDescriptiveName(),
						WaitForTrimTime.count());
				}
			}
		}
	}

	/**
	 * Tries to flush as much memory as possible from all threads. memory will be flushed as follows:
	 * - Just before a thread is going to sleep (If previously called FMemory::MarkTLSCachesAsUnusedOnCurrentThread)
	 * - Threads that are currently sleeping (but only if not desktop as desktop has a lot of threads and could cause hitched on unreal)
	 * @tparam AllocType MallocBinned2 or MallocBinned3 in unreal
	 * @param Allocator Allocator instance
	 */
	template <class AllocType>
	static void Trim(AllocType& Allocator)
	{
		// Update the allocator trim epoch so that threads cleanup their thread-local memory when going to sleep.
		Allocator.MemoryTrimEpoch.fetch_add(1, std::memory_order_relaxed);

		// QUICK_SCOPE_CYCLE_COUNTER(STAT_FMallocBinnedCommonUtils_Trim);

		// Ignore this for TinyUnreal
		// #if !PLATFORM_DESKTOP && GMallocBinnedFlushRegisteredThreadCachesOnOneThread != 0
		// #endif

		std::lock_guard FreeBlockLock(AllocType::GetFreeBlockListsRegistrationMutex());
		for (typename AllocType::FPerThreadFreeBlockLists* BlockList : AllocType::GetRegisteredFreeBlockLists())
		{
			// If we're unable to lock, it's because the thread is currently active so it
			// will do the flush itself when going back to sleep because we incremented the Epoch.
			if (BlockList->TryLock())
			{
				// Only trim if the epoch has been updated, otherwise the thread already
				// did the trimming when it went to sleep.
				if (BlockList->UpdateEpoch(Allocator.MemoryTrimEpoch.load(std::memory_order_relaxed)))
				{
					TrimThreadFreeBlockLists(Allocator, BlockList);
				}
				BlockList->Unlock();
			}
		}

		// Process thread-local memory caches from as many threads as possible without waking them up.
		// Skip on desktop as we may have too many threads and this could cause some hitches.

		/*Romu: Unreal does this clever and dirty hack, possibly to allow FTaskGraph internals to
		do directly call these flush functions, note that they emit a lambda in the delegate
		TFunction<void(ENamedThreads::Type CurrentThread)> Broadcast =
			[&Allocator](ENamedThreads::Type MyThread)
			{
				// We might already have updated the Epoch so we can skip doing anything costly (i.e. Mutex) in that case.
				const bool bNewEpochOnly = true;
				FlushCurrentThreadCache(Allocator, bNewEpochOnly);
			};
		Skip task threads on desktop platforms as it is too slow and they don't have much memory
		if (PLATFORM_DESKTOP)
		{
			FTaskGraphInterface::BroadcastSlow_OnlyUseForSpecialPurposes(false, false, Broadcast);
		}
		else
		{
			FTaskGraphInterface::BroadcastSlow_OnlyUseForSpecialPurposes(FPlatformProcess::SupportsMultithreading() && FApp::ShouldUseThreadingForPerformance(), false, Broadcast);
		}*/
	}
};
