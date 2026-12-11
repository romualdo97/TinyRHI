#include "Containers/LockFreeList.h"

#include "HAL/MallocBinned2.h"
#include "HAL/PlatformProcess.h"
#include "HAL/TinyUnrealMemory.h"

void LockFreeTagCounterHasOverflowed()
{
	TINY_LOG(LogLockFreeList, ELogVerbosity::Log, "LockFree Tag has overflowed...(not a problem).");
	FPlatformProcess::SleepNoStats(.001f);
}

void LockFreeLinksExhausted(uint32_t TotalNum)
{
	TINY_LOG(LogLockFreeList, ELogVerbosity::Fatal, "Consumed %d lock free links; there are no more.", TotalNum);
}

void* LockFreeAllocLinks(size_t AllocSize)
{
	return FMemory::Malloc(AllocSize);
}

void LockFreeFreeLinks(size_t AllocSize, void* Ptr)
{
	FMemory::Free(Ptr);
}

class FLockFreeLinkAllocator_TLSCache // : FNonCopyable
{
	enum
	{
		NUM_PER_BUNDLE = 64,
	};

	typedef FLockFreeLinkPolicy::TLink TLink;
	typedef FLockFreeLinkPolicy::TLinkPtr TLinkPtr;

public:
	FLockFreeLinkAllocator_TLSCache()
	{
		// assert(IsInGameThread()); TODO
		TlsSlot = FPlatformTLS::AllocTlsSlot();
		assert(TlsSlot && "Failed to allocate the TLS slot for the link allocator.");
	}

	~FLockFreeLinkAllocator_TLSCache()
	{
		FPlatformTLS::FreeTlsSlot(TlsSlot);
		TlsSlot = FPlatformTLS::InvalidTlsSlot;
	}

	/**
	* Allocates a memory block of size SIZE.
	*
	* @return Pointer to the allocated memory.
	*/
	TLinkPtr Pop()
	{
		FThreadLocalCache& TLS = GetTls();

		// Partial is empty
		if (!TLS.PartialBundle)
		{
			// Move from Full to Partial
			if (TLS.FullBundle)
			{
				TLS.PartialBundle = TLS.FullBundle;
				TLS.FullBundle = 0;
			}
			else // Move from GlobalRecycler To Partial
			{
				TLS.PartialBundle = GlobalFreeListBundles.Pop();
				if (!TLS.PartialBundle) // Allocate new `NUM_PER_BUNDLE` items
				{
					const TLinkPtr FirstItem = FLockFreeLinkPolicy::LinkAllocator.Alloc(NUM_PER_BUNDLE);
					for (TLinkPtr Item = FirstItem; Item < FirstItem + NUM_PER_BUNDLE; ++Item)
					{
						// Zeroes the new item
						TLink* ItemP = FLockFreeLinkPolicy::DerefLink(Item); // Unreal uses FLockFreeLinkPolicy::IndexToLink, but it's the same as DerefLink, so ignoring
						ItemP->DoubleNext.Init();
						ItemP->SingleNext.store(0, std::memory_order_relaxed);

						// Chain the new bundles together
						ItemP->Payload.store(reinterpret_cast<void*>(static_cast<size_t>(TLS.PartialBundle)));
						TLS.PartialBundle = Item; // Unreal uses FLockFreeLinkPolicy::IndexToPtr, but it feels like just obscuring, so ignoring
					}
				}
			}
			TLS.NumPartial = NUM_PER_BUNDLE;
		}

		// Get the Partial head
		TLinkPtr Result = TLS.PartialBundle;
		TLink* ResultP = FLockFreeLinkPolicy::DerefLink(Result);

		// Update the Partial head with the next item in the chain
		TLS.PartialBundle = static_cast<TLinkPtr>(reinterpret_cast<size_t>(ResultP->Payload.load(std::memory_order_relaxed)));
		TLS.NumPartial--;

		// Nullify payload to clean internal "metadata"
		ResultP->Payload.store(nullptr, std::memory_order_relaxed);
		assert(
			!ResultP->DoubleNext.GetPtr() &&
			!ResultP->SingleNext.load(std::memory_order_relaxed) &&
			"Returned link from the FLockFreeLinkAllocator_TLSCache is not clean");
		return Result;
	}

	/**
	* Puts a memory block previously obtained from Allocate() back on the free list for future use.
	*
	* @param Item The item to free.
	*/
	void Push(TLinkPtr Item)
	{
		FThreadLocalCache& TLS = GetTls();

		// Partial got full
		if (TLS.NumPartial > NUM_PER_BUNDLE)
		{
			// Make space so Partial becomes the new Full
			if (TLS.FullBundle != 0)
			{
				GlobalFreeListBundles.Push(TLS.FullBundle);
			}
			TLS.FullBundle = TLS.PartialBundle;
			TLS.PartialBundle = 0;
			TLS.NumPartial = 0;
		}

		// Dereference the new head of Partial
		TLink* ItemP = FLockFreeLinkPolicy::DerefLink(Item);

		// Reset whatever it was pointing to
		ItemP->DoubleNext.SetPtr(0); // TODO romu: should we use Init instead? why are we preserving the ABA and State fields?
		ItemP->SingleNext.store(0, std::memory_order_relaxed);

		// Payload will represent ItemP->Next = OldHead;
		ItemP->Payload.store(reinterpret_cast<void*>(static_cast<size_t>(TLS.PartialBundle)), std::memory_order_relaxed);
		TLS.PartialBundle = Item;
		TLS.NumPartial++;
	}

private:
	/** struct for the TLS cache. */
	struct FThreadLocalCache
	{
		TLinkPtr FullBundle;
		TLinkPtr PartialBundle;
		int32_t NumPartial;

		FThreadLocalCache()
			: FullBundle(0)
			, PartialBundle(0)
			, NumPartial(0)
		{}
	};

	/**
	 * Get a thread-local cache of link objects
	 * @return Return the cache entry for the respective thread calling this function
	 */
	[[nodiscard]] FThreadLocalCache& GetTls() const
	{
		assert(FPlatformTLS::IsValidTlsSlot(TlsSlot) && "Invalid TlsSlot");
		auto TLS = static_cast<FThreadLocalCache*>(FPlatformTLS::GetTlsValue(TlsSlot));
		if (!TLS)
		{
			TLS = new FThreadLocalCache();
			FPlatformTLS::SetTlsValue(TlsSlot, TLS);
		}
		return *TLS;
	}

	/** Slot for TLS struct. */
	uint32_t TlsSlot;

	/** Lock free list of free memory blocks, these are all linked into a bundle of NUM_PER_BUNDLE. */
	FLockFreePointerListLIFORoot<PLATFORM_CACHE_LINE_SIZE> GlobalFreeListBundles;
};

static FLockFreeLinkAllocator_TLSCache& GetLockFreeAllocator()
{
	// Make memory that will not go away, a replacement for TLazySingleton, which will still get destructed
	// Romu says: This function is not thread safe, multiple threads can call this function at the same time and it would create
	// races like multiple initializations, check assembly for proof: https://godbolt.org/z/KqaToxE4d
	// a thread safe version would look like
	// > alignas(FMyClass) static unsigned char Data[sizeof(FMyClass)];
	// > static FMyClass* Instance = new ((void*)Data) FMyClass();
	// > return *Instance;
	// This is not a "real problem" apparently because the constructor of FLockFreeLinkAllocator_TLSCache
	// has the check `assert(IsInGameThread());`, so we explicitly fail if another threads is trying an initialization

	alignas(FLockFreeLinkAllocator_TLSCache) static unsigned char Data[sizeof(FLockFreeLinkAllocator_TLSCache)];
	static bool bIsInitialized = false;
	if (!bIsInitialized)
	{
		::new(reinterpret_cast<void*>(Data))FLockFreeLinkAllocator_TLSCache();
		bIsInitialized = true;
	}
	return *reinterpret_cast<FLockFreeLinkAllocator_TLSCache*>(Data);
}

FLockFreeLinkPolicy::TLinkPtr FLockFreeLinkPolicy::AllocLockFreeLink()
{
	TLinkPtr Result = GetLockFreeAllocator().Pop();

	// This can only really be a mem stomp
	assert(
		Result &&
		!FLockFreeLinkPolicy::DerefLink(Result)->DoubleNext.GetPtr() &&
		!FLockFreeLinkPolicy::DerefLink(Result)->Payload.load(std::memory_order_relaxed) &&
		!FLockFreeLinkPolicy::DerefLink(Result)->SingleNext.load(std::memory_order_relaxed) &&
		"FLockFreeLinkPolicy::AllocLockFreeLink returned a pointer that is not clean");
	return Result;
}

void FLockFreeLinkPolicy::FreeLockFreeLink(uint32_t Item)
{
	GetLockFreeAllocator().Push(Item);
}

FLockFreeLinkPolicy::TLinkAllocator FLockFreeLinkPolicy::LinkAllocator;
