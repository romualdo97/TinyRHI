#pragma once

#include <atomic>
#include <cstdint>
#include <cassert>
#include <functional>
#include "HAL/PlatformAtomics.h"

/**
 * A "link" is a node in a linked list, the number of bits here defines how many bits of an uint32_t
 * number will be used "to index" or locate an entry in the table of links in the IndexedAllocator below.
 */
#define MAX_LOCK_FREE_LINKS_AS_BITS (26)

/**
 * The max quantity of link nodes that can be allocated from the IndexedAllocator below,
 * calculated based on the number of bits above.
 */
#define MAX_LOCK_FREE_LINKS (1 << 26)

/**
 * The remaining bits that are not used to identify a specific node allocated from the ItemBlockAllocator
 */
#define MAX_TagBitsValue (uint64_t(1) << (64 - MAX_LOCK_FREE_LINKS_AS_BITS))

/**
 * Should be handled via CMake, but leaving here for quick prototyping
 */
#define PLATFORM_CACHE_SIZE (64)

/**
 * Throws fatal message indicating that TagCounter has overflowed
 */
MODULE_API void LockFreeTagCounterHasOverflowed();

/**
 * Throws fatal message indicating that there is no more "links" to be used
 * @param TotalNum Items available
 */
MODULE_API void LockFreeLinksExhausted(uint32_t TotalNum);

/**
 * Allocates a block of memory for "links"
 * @param AllocSize Size in bytes of a block that will contain "links" aka "linked list nodes"
 * @return A block of links
 */
MODULE_API void* LockFreeAllocLinks(size_t AllocSize);

/**
 * Frees a block of memory for "links"
 * @param AllocSize Size in bytes of a block that containing "links" aka "linked list nodes"
 * @param Ptr Pointer previously allocated via `LockFreeAllocLinks`
 */
MODULE_API void LockFreeFreeLinks(size_t AllocSize, void* Ptr);

/**
 * Class name is cryptic and hard to decode, based on reading and the mighty power of friendship
 * I found that the following explanation is plausible enough as mnemonic for my dumb human brain.
 * - LockFree: Class is thread safe by using lock-free techniques
 * - AllocOnce: Class is a linear allocator, which means that allocated entities cannot be returned/freed individually,
 *		the class is used as a singleton, and entities are allocated "once" and then recycled by thread-local and
 *		thread-shared caches, however this implementation doesn't supports freeing memory, re-cycling is responsibility of the code using this object.
 * - Indexed: Class manages allocation of `FIndexedLockFreeLink` objects, or... this is a linear allocator and each
 *		allocation means incrementing an index
 * - Allocator: This class is an allocator of objects of a "specific type".
 *
 * For easiness we will refer to this class as ItemBlockAllocator
 */
template<class T, unsigned int MaxTotalItems, unsigned int ItemsPerPage>
class TLockFreeAllocOnceIndexedAllocator
{
	enum
	{
		/**
		 * A "block" contains `ItemsPerPage` items; `+ ItemsPerPage - 1` is used to ceil-clamp `MaxBlocks` so we have
		 * enough blocks to contain `MaxTotalItems`, for example imagine `MaxTotalItems == 5` and `ItemsPerPage == 3`,
		 * without the ceil-clamp we would end up with `MaxBlocks = 5 / 3` which means 1 block of 3 items instead of 2
		 * blocks of 3 + 3 items.
		 */
		MaxBlocks = (MaxTotalItems + ItemsPerPage - 1) / ItemsPerPage,
	};
	
public:
	/**
	 * Construct a new linear allocator
	 */
	TLockFreeAllocOnceIndexedAllocator()
	{
		// romu revisit: update this to be able to use the index 0, check how viable is to update
		// FLockFreeLinkPolicy::IndexToLink to do something like IndexAllocator.GetItem(Ptr - 1)
		++NextIndex; // Skip the null ptr (Sequentially-consistent increment)
		for (unsigned int Index = 0; Index < MaxBlocks; ++Index)
		{
			Pages[Index] = nullptr;
		}
	}

	/**
	 * Allocate an arbitrary number of items
	 * @param Count Number of items to be allocated
	 * @return Index of the first allocated item, subsequent items can be queried by simple arithmetic
	 */
	 /*FORCEINLINE*/ uint32_t Alloc(uint32_t Count = 1)
	{
		uint32_t FirstItem = NextIndex.fetch_add(Count, std::memory_order_seq_cst);
		if (FirstItem + Count > MaxTotalItems)
		{
			LockFreeLinksExhausted(MaxTotalItems);
		}
		for (uint32_t CurrentItem = FirstItem; CurrentItem < FirstItem + Count; ++CurrentItem)
		{
			::new(GetRawItem(CurrentItem)) T();
		}
		return FirstItem;
	}
	
	/**
	 * Gets an item that was previously allocated by this allocator
	 * @param Index The pointer/index to an item allocated by this allocator
	 * @return The fetched Item
	 */
	[[nodiscard]] /*FORCEINLINE*/ T* GetItem(uint32_t Index)
	{
		if (!Index)
		{
			return nullptr;
		}

		uint32_t BlockIndex = Index / ItemsPerPage;
		uint32_t SubIndex = Index % ItemsPerPage;
		assert(
			Index < NextIndex &&
			Index < MaxTotalItems &&
			BlockIndex < MaxBlocks &&
			Pages[BlockIndex].load(std::memory_order::relaxed) &&
			"Invalid item's index, the item is non-existent");
		return Pages[BlockIndex].load(std::memory_order::relaxed) + SubIndex;
	}
	
private:
	/**
	 * Gets an existing item, or atomically allocates it if not yet allocated
	 * @param Index Index to an existing item or request to a new item
	 * @return existing or new item
	 */
	[[nodiscard]] T* GetRawItem(uint32_t Index)
	{
		uint32_t BlockIndex = Index / ItemsPerPage;
		uint32_t SubIndex = Index % ItemsPerPage;
		assert(
			Index &&
			Index < NextIndex &&
			Index < MaxTotalItems &&
			BlockIndex < MaxBlocks &&
			"Requested index exceeds next index or max total items");

		// Non-existent block, then try to create a new one
		if (!Pages[BlockIndex].load(std::memory_order::relaxed))
		{
			// Atomically read-compare-exchange, if the read value was distinct the nullptr
			// it means that someone else already created this page and we lost
			T* NewBlock = static_cast<T*>(LockFreeAllocLinks(ItemsPerPage * sizeof(T)));
			assert(IsAligned(NewBlock, alignof(T)) && "Page of items is misaligned"); // romu revisit: Test this
			T* ExpectedValue = nullptr;
			if (!Pages[BlockIndex].compare_exchange_strong(/* Expected */ ExpectedValue, /* NewValue */ NewBlock))
			{
				// We lost discard block
				assert(
					Pages[BlockIndex].load(std::memory_order::relaxed) &&
					Pages[BlockIndex].load(std::memory_order::relaxed) != NewBlock &&
					"Failed to allocate block but somehow such block was already allocated");
				LockFreeFreeLinks(ItemsPerPage * sizeof(T), NewBlock);
			}
			else
			{
				assert(Pages[BlockIndex].load(std::memory_order::relaxed) && "Failed to allocate a block of items");
			}
		}
		
		return Pages[BlockIndex].load(std::memory_order::relaxed) + SubIndex;
	}
	
	alignas(PLATFORM_CACHE_SIZE) std::atomic<uint32_t> NextIndex;
	alignas(PLATFORM_CACHE_SIZE) std::atomic<T*> Pages[MaxBlocks];
};

/**
 * This class represents a "pointer" to an "item", it's used to gracefully handle the different "bit fields"
 * of a pointer, the bit field is defined as:
 *
 * AbaCounterBits | StateBits | IndexToItemInItemBlockAllocator
 */
struct alignas(8) FIndexedPointer
{
	//
	/**
	 * Zeroes the bitfield AbaCounterBits | StateBits | IndexToItemInItemBlockAllocator
	 * Unreal says: no constructor, intentionally. We need to keep the ABA double counter in tact
	 */
	void Init()
	{
		static_assert(((MAX_LOCK_FREE_LINKS - 1) & MAX_LOCK_FREE_LINKS) == 0, "MAX_LOCK_FREE_LINKS must be a power of two");
		Ptrs.store(0, std::memory_order::relaxed);
	}

	/**
	 * Sets the index to an item allocated from the ItemBlockAllocator + the ABA counter + State bits
	 * @param Ptr The index of an item allocated from the ItemBlockAllocator
	 * @param CounterAndState The ABA counter + State
	 */
	void SetAll(uint32_t Ptr, uint64_t CounterAndState)
	{
		assert(
			Ptr < MAX_LOCK_FREE_LINKS &&
			CounterAndState < (static_cast<uint64_t>(1) << (64 - MAX_LOCK_FREE_LINKS_AS_BITS)) &&
			"Ptr is bigger than MAX_LOCK_FREE_LINKS or CounterAndState is bigger than remaining bits");
		Ptrs.store(
			static_cast<uint64_t>(Ptr) | // 26 bits
			(CounterAndState << MAX_LOCK_FREE_LINKS_AS_BITS), // rest 1 or 0 bits for state the rest for AbaCounter
			std::memory_order_relaxed);
	}

	/**
	 * Get the index of an item allocated from the "ItemBlockAllocator" (i.e. TLockFreeAllocOnceIndexedAllocator)
	 * @return Bits representing an index returned by ItemLinearAllocator a.k.a TLockFreeAllocOnceIndexedAllocator
	 */
	[[nodiscard]] uint32_t GetPtr() const
	{
		return static_cast<uint32_t>(Ptrs.load(std::memory_order_relaxed) & (MAX_LOCK_FREE_LINKS - 1));
	}

	/**
	 * Get the AbaCounter and the State bit fields, state can be 0 bits long, in that case this is only the AbaConter
	 * @return AbaCounter and the state bit fields
	 */
	[[nodiscard]] uint64_t GetCounterAndState() const
	{
		return Ptrs.load(std::memory_order_relaxed) >> MAX_LOCK_FREE_LINKS_AS_BITS;
	}

	/**
	 * Get the State bit-field, this is usually zero as TABAInc is 1, the single class that uses a value of 2 seems unused
	 * @tparam TABAInc Power of 2, a better name is possibly StateBits, this is the increment of the ABA fields conveniently crafted to avoid messing with the State bits
	 * @return The State bit field
	 */
	template<uint64_t TABAInc>
	[[nodiscard]] uint64_t GetState() const
	{
		return GetCounterAndState() & (TABAInc - 1);
	}

	/**
	 * Sets the index bit fields representing an item allocated from the ItemBlockAllocator
	 * @param To The new index representing an allocated item from the ItemBlockAllocator
	 */
	void  SetPtr(uint32_t To)
	{
		SetAll(To, GetCounterAndState());
	}

	/**
	 * Sets the AbaCounter and State fields
	 * @param To The new AbaCounter and State fields
	 */
	void SetCounterAndState(uint32_t To)
	{
		SetAll(GetPtr(), To);
	}

	/**
	 * Set a new Value for the State bit-field
	 * @param Value The new value for the State bit-field
	 */
	template<uint64_t TABAInc>
	void SetState(uint32_t Value)
	{
		assert(Value < TABAInc && "New Value for the state bit-field is too big");
		SetCounterAndState((GetCounterAndState() & ~(TABAInc - 1)) | Value);
	}

	/**
	 * Increments the ABA bit-field using TABAInc
	 * @param From The IndexedPointer that will be updated
	 * @param TABAInc The ABA increment
	 */
	void AdvanceCounterAndState(const FIndexedPointer &From, uint64_t TABAInc)
	{
		SetCounterAndState(From.GetCounterAndState() + TABAInc);

		// unlikely
		if (GetCounterAndState() < From.GetCounterAndState())
		{
			// this is not expected to be a problem and it is not expected to happen very often. When it does happen, we will sleep as an extra precaution.
			LockFreeTagCounterHasOverflowed();
		}
	}

	/**
	 * Load Other pointer using acquire semantic, then store the loaded value into this object using relaxed semantic
	 * @param Other The Value to load into this object
	 */
	void AtomicRead(const FIndexedPointer& Other)
	{
		assert(
			IsAligned(&Ptrs, 8) &&
			IsAligned(&Other.Ptrs, 8) &&
			"This or Other Ptrs are not aligned to 64 bits");
		Ptrs.store(Other.Ptrs.load(std::memory_order_acquire), std::memory_order_relaxed);
		// TestCriticalStall(); for UnitTesting
	}

	/**
	 * Perform a CAS operation in this object, the function will not fail by spurious failures on platforms relying on
	 * LL/SC instructions like ARM
	 * @param Exchange The new value to store into this Object
	 * @param Comparand The expected value in this object
	 * @return True if the exchange succeeded, false otherwise
	 */
	bool InterlockedCompareExchange(const FIndexedPointer& Exchange, const FIndexedPointer& Comparand)
	{
		// TestCriticalStall(); For UnitTesting
		uint64_t Expected = Comparand.Ptrs.load(std::memory_order_relaxed);
		return Ptrs.compare_exchange_strong(
			Expected,
			Exchange.Ptrs.load(std::memory_order_relaxed),
			std::memory_order_acq_rel,
			std::memory_order_relaxed);
	}

	/**
	 * Compare if this and Other point to the same item
	 * @param Other Other object to compare
	 * @return True if both this and Other point to the same item
	 */
	[[nodiscard]] bool operator==(const FIndexedPointer& Other) const
	{
		return Ptrs.load(std::memory_order_relaxed) == Other.Ptrs.load(std::memory_order_relaxed);
	}

	/**
	 * Compare if this and Other point to different items
	 * @param Other Other object to compare
	 * @return True if both this and Other point to different items
	 */
	[[nodiscard]] bool operator!=(const FIndexedPointer& Other) const
	{
		return Ptrs.load(std::memory_order_relaxed) != Other.Ptrs.load(std::memory_order_relaxed);
	}

private:
	/**
	 * Plural because this has 3 parts i.e. bit-fields: `AbaCounter | State | ItemIndexFromItemBlockAllocator`
	 */
	std::atomic<uint64_t> Ptrs;
};

/**
 * Will be referred as a "link", this object contains a `pointer-to-payload` so intuitively it's a "container of payload data",
 * this object also holds "reference to the next item in a linked list", such reference has two flavors, which one is used, depends on the context where this class is being instanced,
 * for example FIFO/Queues use `DoubleNext` while, LIFO/Stacks will use `SingleNext`.
 * TL;DR A node in a linked list, the `ItemBlockAllocator` will create pages (blocks) of items of this type.
 *
 * SingleNext: it's a "raw-index" to a node/item that was allocated from the ItemBlockAllocator
 * DoubleNext: It's a "tagged-index" which composes the (1) "raw-index" to a node/item + (2): AbaCounter and (3): an "optional" State as:
 */
struct FIndexedLockFreeLink
{
	/**
	 * Used by FIFO/Queues structures to implement Michael & Scott queue algorithm (?), it's a value containing AbaCounter | State | IndexToItemFromTheItemBlockAllocator
	 */
	FIndexedPointer			DoubleNext;

	/**
	 * Pointer to the payload in this node
	 */
	std::atomic<void*>		Payload;

	/**
	 * Index to the next item-index in the linked list (such index was allocated by the ItemBlockAllocator)
	 */
	std::atomic<uint32_t>	SingleNext;
};

/**
 * TODO: Stupid name: what is this?
 * Unreal says: there is a version of this code that uses 128 bit atomics to avoid the indirection, that is why we have this policy class at all.
 * Romu says: is this still true?
 */
struct FLockFreeLinkPolicy
{
	enum
	{
		/**
		 * Total bits in the TLinkPtr that are used to encode the "index" to a node/item that was allocated from the ItemBlockAllocator
		 */
		MAX_BITS_IN_TLinkPtr = MAX_LOCK_FREE_LINKS_AS_BITS
	};

	/**
	 * (1): A "raw-index" to a node/item that was allocated from the ItemBlockAllocator
	 */
	typedef uint32_t TLinkPtr;

	/**
	 * (4): A "tagged-index" which composes the (1) "raw-index" to a node/item + (2): AbaCounter and (3): an "optional" State as:
	 * `AbaCounterBits | StateBits | IndexToItemInItemBlockAllocator`
	 */
	typedef FIndexedPointer TDoublePtr;

	/**
	 * (5): A "node/item" which composes a payload + (1) raw-index + (4) tagged-index
	 */
	typedef FIndexedLockFreeLink TLink;

	/**
	 * The ItemBlockAllocator which is used to instance "nodes/items" for the linked list
	 */
	typedef TLockFreeAllocOnceIndexedAllocator<FIndexedLockFreeLink, MAX_LOCK_FREE_LINKS, 16384> TLinkAllocator;

	/**
	 * Returns the node/item which contains the payload
	 * @param Ptr "raw-index" to an item allocated by the ItemBlockAllocator
	 * @return Pointer to "item/node" which is (5) an object composing a payload, raw-index and tagged-index
	 */
	[[nodiscard]] static FIndexedLockFreeLink* DerefLink(uint32_t Ptr)
	{
		return LinkAllocator.GetItem(Ptr);
	}

	/**
	 * Similar as `DerefLink`, returns the node/item which contains the payload
	 * @param Index "raw-index" to an item allocated by the ItemBlockAllocator
	 * @return Pointer to "item/node" which is (5) an object composing a payload, raw-index and tagged-index
	 */
	[[nodiscard]] static FIndexedLockFreeLink* IndexToLink(uint32_t Index)
	{
		return LinkAllocator.GetItem(Index);
	}

	/**
	 * Receives a "raw-index" to an item allocated by the ItemBlockAllocator and returns a "fake 32bit pointer" pointing to such item
	 * in practice this function does nothing right now, Romu: but maybe we can return Index + 1 in order to don't waste the index 0 from the
	 * ItemBlockAllocator
	 * @param Index "raw-index" to an item allocated by the ItemBlockAllocator
	 * @return Current Unreal implementation returns the same index that was received
	 */
	[[nodiscard]] static uint32_t IndexToPtr(uint32_t Index)
	{
		return Index;
	}

	/**
	 * Allocates a node/item for the linked list; This function will try to pull node/items from the thread-local-cache
	 * of items as nothing allocated from the ItemBlockAllocator can really be returned/freed back to the actual MemoryAllocator
	 * @return A "raw-index" representing an item/node allocated from the ItemBlockAllocator,
	 */
	MODULE_API static TLinkPtr AllocLockFreeLink();

	/**
	 * Frees a node/item for the linked list; This function will store the item into the thread-local-cache of items as
	 * nothing allocated from the ItemBlockAllocator can be returned/freed back
	 * @param Item The node/item to return back to the thread-local-cache
	 */
	MODULE_API static void FreeLockFreeLink(uint32_t Item);

	/**
	 * The ItemBlockAllocator instance that will be used to instance "nodes/items" for the linked list
	 */
	MODULE_API static TLinkAllocator LinkAllocator;
};

/**
 * Lock-free and allocation-free stack, it's not a treiber-stack because the ABA counter is incremented by push and pop operations, instead of only pop.
 * Note: this object doesn't allocates nodes internally, allocation must be managed by a wrapper like `FLockFreeLinkAllocator_TLSCache`
 * @tparam TPaddingForCacheContention The alignment for the `Head` pointer, it is expected that each node/link also has respective padding for cache contention as well as the payload itself (if relevant)
 * @tparam TABAInc Increment value for the ABA counter, this is used on push and pop operation, and should be selected carefully so it considers the state bit,
 * for example if the state bits is 1 or 0 (which can be represented in one bit), then this value should be 2, to make sure that the state is not corrupted
 */
template<int TPaddingForCacheContention, uint64_t TABAInc = 1>
class FLockFreePointerListLIFORoot
{
	// UE_NONCOPYABLE(FLockFreePointerListLIFORoot) TODO: romu

	typedef FLockFreeLinkPolicy::TDoublePtr TDoublePtr;
	typedef FLockFreeLinkPolicy::TLink TLink;
	typedef FLockFreeLinkPolicy::TLinkPtr TLinkPtr;

public:
	/**
	 * Create a new lock-free stack
	 */
	[[nodiscard]] inline FLockFreePointerListLIFORoot()
	{
		// We want to make sure we have quite a lot of extra counter values to avoid the ABA problem. This could probably be relaxed, but eventually it will be dangerous.
		// The question is "how many queue operations can a thread starve for".
		static_assert(MAX_TagBitsValue / TABAInc >= (1 << 23), "risk of ABA problem");
		static_assert((TABAInc & (TABAInc - 1)) == 0, "must be power of two");
		Reset();
	}

	/**
	 * Clears the head of the stack
	 */
	void Reset()
	{
		Head.Init();
	}

	/**
	 * Push a new item into the stack, this method doesn't fails spuriously
	 * @param Item A "raw-index" to a node/item that was allocated from the ItemBlockAllocator
	 */
	void Push(TLinkPtr Item)
	{
		while (true)
		{
			TDoublePtr LocalHead;
			LocalHead.AtomicRead(Head);

			TDoublePtr NewHead;
			NewHead.AdvanceCounterAndState(LocalHead, TABAInc);
			NewHead.SetPtr(Item);

			// Make OldHead the new Head.Next
			FLockFreeLinkPolicy::DerefLink(Item)->SingleNext.store(LocalHead.GetPtr(), std::memory_order_relaxed);

			// Linearization point
			if (Head.InterlockedCompareExchange(NewHead, LocalHead))
			{
				break;
			}
		}
	}

	/**
	 * Pops the top item of the stack, this method doesn't fails spuriously, it returns either a node or null if the stack was already empty.
	 * @return A "raw-index" to a node/item that was allocated from the ItemBlockAllocator
	 */
	TLinkPtr Pop()
	{
		TLinkPtr Item;
		while (true)
		{
			// Is Empty?
			TDoublePtr LocalHead;
			LocalHead.AtomicRead(Head);
			Item = LocalHead.GetPtr();
			if (!Item)
			{
				break;
			}

			// Make Head.Next the new Head
			TDoublePtr NewHead;
			NewHead.AdvanceCounterAndState(LocalHead, TABAInc);
			TLink* ItemP = FLockFreeLinkPolicy::DerefLink(Item);
			NewHead.SetPtr(ItemP->SingleNext.load(std::memory_order_relaxed));

			// Linearization point
			if (Head.InterlockedCompareExchange(NewHead, LocalHead))
			{
				ItemP->SingleNext.store(0, std::memory_order_relaxed);
				break;
			}
		}
		return Item;
	}

	/**
	 * Removes all items from the stack and returns the node at top of the stack
	 * @return A "raw-index" to a node/item that was allocated from the ItemBlockAllocator
	 */
	TLinkPtr PopAll()
	{
		TLinkPtr Item;
		while (true)
		{
			TDoublePtr LocalHead;
			LocalHead.AtomicRead(Head);
			Item = LocalHead.GetPtr();
			if (!Item)
			{
				break;
			}

			TDoublePtr NewHead;
			NewHead.AdvanceCounterAndState(LocalHead, TABAInc);
			NewHead.SetPtr(0);
			if (Head.InterlockedCompareExchange(NewHead, LocalHead)) // Linearization point
			{
				break;
			}
		}
		return Item;
	}

	/**
	 * Conditionally push an item into the stack
	 * @param AllocateIfOkToPush Function that receives the state value of the Head of the stack and returns a "raw-index" on success or 0 on "failure"
	 * @return True if succeed, false otherwise
	 */
	bool PushIf(const std::function<TLinkPtr(uint64_t)>& AllocateIfOkToPush)
	{
		static_assert(TABAInc > 1, "Method should not be used for lists without state");
		while (true)
		{
			TDoublePtr LocalHead;
			LocalHead.AtomicRead(Head);
			uint64_t LocalState = LocalHead.GetState<TABAInc>();
			TLinkPtr Item = AllocateIfOkToPush(LocalState);
			if (!Item)
			{
				return false;
			}

			TDoublePtr NewHead;
			NewHead.AdvanceCounterAndState(LocalHead, TABAInc);
			FLockFreeLinkPolicy::DerefLink(Item)->SingleNext.store(LocalHead.GetPtr(), std::memory_order_relaxed);
			NewHead.SetPtr(Item);

			if (Head.InterlockedCompareExchange(NewHead, LocalHead))
			{
				break;
			}
		}
		return true;
	}

	/**
	 * Changes the state of the node at top of the stack
	 * @param StateChange A function that receives the state of the current head and returns the expected new state
	 * @return A "raw-index" to a node/item that was allocated from the `ItemBlockAllocator`
	 */
	TLinkPtr PopAllAndChangeState(const std::function<uint64_t(uint64_t)>& StateChange)
	{
		static_assert(TABAInc > 1, "Method should not be used for lists without state");
		TLinkPtr Item = 0;
		while (true)
		{
			TDoublePtr LocalHead;
			LocalHead.AtomicRead(Head);
			Item = LocalHead.GetPtr();

			TDoublePtr NewHead;
			NewHead.AdvanceCounterAndState(LocalHead, TABAInc);
			NewHead.SetState<TABAInc>(StateChange(LocalHead.GetState<TABAInc>()));
			NewHead.SetPtr(0);

			if (Head.InterlockedCompareExchange(NewHead, LocalHead))
			{
				break;
			}
		}
		return Item;
	}

	/**
	 * Check if this stack is empty or not
	 * @return True if nothing is in the stack, false otherwise
	 */
	[[nodiscard]] bool IsEmpty() const
	{
		return !Head.GetPtr();
	}

	/**
	 * The state of the item at	top of the stack
	 * @return The state value extracted from the bit field
	 */
	[[nodiscard]] uint64_t GetState() const
	{
		TDoublePtr LocalHead;
		LocalHead.AtomicRead(Head);
		return LocalHead.GetState<TABAInc>();
	}

private:
	/**
	 * The head of the linked list
	 */
	alignas(TPaddingForCacheContention) TDoublePtr Head;
};

/**
 * Lock-free stack, internally this object allocates nodes which are containers of a pointer to a `Payload`, the `Payload` is instanced externally, Allocation of the aforementioned node is done
 * via `FLockFreeLinkAllocator_TLSCache`, which is used by `FLockFreeLinkPolicy::AllocLockFreeLink();`
 * @tparam T The type of the payload
 * @tparam TPaddingForCacheContention The alignment for the `Head` pointer, it is expected that each node/link also has respective padding for cache contention as well as the payload itself
 * @tparam TABAInc Increment value for the ABA counter, this is used on push and pop operation, and should be selected carefully so it considers the state bit,
 * for example if the state bits is 1 or 0 (which can be represented in one bit), then this value should be 2, to make sure that the state is not corrupted
 */
template<class T, int TPaddingForCacheContention, uint64_t TABAInc = 1>
class FLockFreePointerListLIFOBase
{
	// UE_NONCOPYABLE(FLockFreePointerListLIFOBase) TODO: romu

	typedef FLockFreeLinkPolicy::TDoublePtr TDoublePtr;
	typedef FLockFreeLinkPolicy::TLink TLink;
	typedef FLockFreeLinkPolicy::TLinkPtr TLinkPtr;

public:
	/**
	 * Build the lock-free stack
	 */
	[[nodiscard]] FLockFreePointerListLIFOBase() = default;

	/**
	 * Pop elements from the stack until empty, this will make sure that respective node/links will be returned to the TLS cache.
	 */
	void Reset()
	{
		while (Pop()) {};
		RootList.Reset();
	}

	/**
	 * Internally allocates a new node/link to `contain` a new `pointer-to-payload`
	 * @param InPayload Pointer to a payload
	 */
	void Push(T* InPayload)
	{
		TLinkPtr ItemP = FLockFreeLinkPolicy::AllocLockFreeLink(); // Get a `Link` container for the incoming `pointer-to-payload`
		FLockFreeLinkPolicy::DerefLink(ItemP)->Payload.store(InPayload);
		RootList.Push(ItemP);
	}

	/**
	 * Pops the top of the stack, internally it `frees` the respective node/link that was `containing` this payload
	 * @return `pointer-to-payload` in the top of the stack
	 */
	[[nodiscard]] T* Pop()
	{
		const TLinkPtr ItemP = RootList.Pop();
		T* Result = nullptr;
		if (ItemP)
		{
			Result = static_cast<T*>(FLockFreeLinkPolicy::DerefLink(ItemP)->Payload.load(std::memory_order_relaxed));
			FLockFreeLinkPolicy::FreeLockFreeLink(ItemP); // Free the `Link` container for the removed `pointer-to-payload`
		}
		return Result;
	}

	/**
	 * Conditionally pushes a new `pointer-to-payload` into the stack
	 * @param InPayload The new `pointer-to-payload` that will be the top of the stack
	 * @param OkToPush Predicate that receives the `state` value from the `state bits` and returns true if the push should succeed
	 * @return True if the push succeeded, false otherwise
	 */
	bool PushIf(T* InPayload, std::function<bool(uint64_t)> OkToPush)
	{
		TLinkPtr Item = 0;

		auto AllocateIfOkToPush = [&OkToPush, InPayload, &Item](uint64_t State) -> TLinkPtr
		{
			if (OkToPush(State))
			{
				if (!Item)
				{
					Item = FLockFreeLinkPolicy::AllocLockFreeLink();
					FLockFreeLinkPolicy::DerefLink(Item)->Payload.store(InPayload, std::memory_order_relaxed);
				}
				return Item;
			}
			return 0;
		};
		if (!RootList.PushIf(AllocateIfOkToPush))
		{
			if (Item)
			{
				// We allocated the link, but it turned out that the list was closed
				FLockFreeLinkPolicy::FreeLockFreeLink(Item);
			}
			return false;
		}
		return true;
	}

	/**
	 * Pops all elements of the stack, and store them in a new container.
	 * @tparam ContainerType The type of container where all `pointer-to-payload` will be stored
	 * @param OutContainer Instance of the container that will store the `pointer-to-payloads`
	 */
	template <typename ContainerType>
	void PopAll(ContainerType& OutContainer)
	{
		TLinkPtr Links = RootList.PopAll();
		while (Links)
		{
			const TLink* LinksP = FLockFreeLinkPolicy::DerefLink(Links);
			OutContainer.Add(static_cast<T*>(LinksP->Payload.load(std::memory_order_relaxed)));
			const TLinkPtr DeletedLink = Links;
			Links = LinksP->SingleNext.load(std::memory_order_relaxed);
			FLockFreeLinkPolicy::FreeLockFreeLink(DeletedLink);
		}
	}

	/**
	 * "Applies" a functor to all elements in this stack, before popping them out
	 * @tparam FunctorType Functor type that receives a `pointer-to-payload`
	 * @param InFunctor The functor that will receive a `pointer-to-payload`
	 */
	template <typename FunctorType>
	void PopAllAndApply(FunctorType InFunctor)
	{
		TLinkPtr Links = RootList.PopAll();
		while (Links)
		{
			const TLink* LinksP = FLockFreeLinkPolicy::DerefLink(Links);
			InFunctor(static_cast<T*>(LinksP->Payload.load(std::memory_order_relaxed)));
			const TLinkPtr DeletedLink = Links;
			Links = LinksP->SingleNext.load(std::memory_order_relaxed);
			FLockFreeLinkPolicy::FreeLockFreeLink(DeletedLink);
		}
	}

	/**
	 * "Applies" a  `NewState StateChange(OldState)` function, and pops all elements out
	 * @tparam ContainerType The type of container where all `pointer-to-payload` will be stored
	 * @param OutContainer Instance of the container that will store the `pointer-to-payloads`
	 * @param StateChange A function that receives the state of the current head and returns the expected new state
	 */
	template <typename ContainerType>
	void PopAllAndChangeState(ContainerType& OutContainer, std::function<uint64_t(uint64_t)> StateChange)
	{
		TLinkPtr Links = RootList.PopAllAndChangeState(StateChange);
		while (Links)
		{
			const TLink* LinksP = FLockFreeLinkPolicy::DerefLink(Links);
			OutContainer.Add(static_cast<T*>(LinksP->Payload.load(std::memory_order_relaxed)));
			const TLinkPtr DeletedLink = Links;
			Links = LinksP->SingleNext.load(std::memory_order_relaxed);
			FLockFreeLinkPolicy::FreeLockFreeLink(DeletedLink);
		}
	}

	/**
	 * Check if this stack is empty
	 * @return True if stack is empty, false otherwise
	 */
	[[nodiscard]] /*UE_FORCEINLINE_HINT*/ bool IsEmpty() const
	{
		return RootList.IsEmpty();
	}

	/**
	 * Gets the state of the head of the stack
	 * @return The state value extracted from the state bits
	 */
	[[nodiscard]] /*UE_FORCEINLINE_HINT*/ uint64_t GetState() const
	{
		return RootList.GetState();
	}

private:
	/**
	 * The linked-list used to implement this lock-free stack
	 */
	FLockFreePointerListLIFORoot<TPaddingForCacheContention, TABAInc> RootList;
};

/**
 * Lock-free stack, with no "state bits", with statically parametrizable padding to avoid cache false-sharing,
 * it just forwards calls to `FLockFreePointerListLIFOBase`, internally this object allocates nodes which are containers of a pointer to a `Payload`,
 * the `Payload` is instanced externally, allocation of the aforementioned node is done
 * via `FLockFreeLinkAllocator_TLSCache`, which is used by `FLockFreeLinkPolicy::AllocLockFreeLink();`
 * @tparam T The type of the payload
 * @tparam TPaddingForCacheContention The alignment for the `Head` pointer, it is expected that each node/link also has respective padding for cache contention as well as the payload itself
 */
template<class T, int TPaddingForCacheContention>
class TLockFreePointerListLIFOPad : private FLockFreePointerListLIFOBase<T, TPaddingForCacheContention>
{
public:

	/**
	 * Push an item onto the head of the list.
	 * @param NewItem, the new item to push on the list, cannot be NULL.
	 */
	void Push(T *NewItem)
	{
		FLockFreePointerListLIFOBase<T, TPaddingForCacheContention>::Push(NewItem);
	}

	/**
	 * Pop an item from the list or return NULL if the list is empty.
	 * @return The popped item, if any.
	 */
	[[nodiscard]] T* Pop()
	{
		return FLockFreePointerListLIFOBase<T, TPaddingForCacheContention>::Pop();
	}

	/**
	 * Pop all items from the list.
	 * @param Output The array to hold the returned items. Must be empty.
	 */
	template <typename ContainerType>
	void PopAll(ContainerType& Output)
	{
		FLockFreePointerListLIFOBase<T, TPaddingForCacheContention>::PopAll(Output);
	}

	/**
	 * Pop all items from the list and call a functor for each of them.
	 */
	template <typename FunctorType>
	void PopAllAndApply(FunctorType InFunctor)
	{
		FLockFreePointerListLIFOBase<T, TPaddingForCacheContention>::PopAllAndApply(InFunctor);
	}

	/**
	 * Check if the list is empty.
	 * @return true if the list is empty.
	 * CAUTION: This methods safety depends on external assumptions. For example, if another thread could add to the list at any time, the return value is no better than a best guess.
	 * As typically used, the list is not being access concurrently when this is called.
	 */
	[[nodiscard]] /*UE_FORCEINLINE_HINT*/ bool IsEmpty() const
	{
		return FLockFreePointerListLIFOBase<T, TPaddingForCacheContention>::IsEmpty();
	}
};

/**
 * Lock-free stack, with no "state bits", and no "configurable padding" for the head pointer of the stack,
 * it just forwards calls to `FLockFreePointerListLIFOBase`, internally this object allocates nodes which are containers of a pointer to a `Payload`,
 * the `Payload` is instanced externally, allocation of the aforementioned node is done
 * via `FLockFreeLinkAllocator_TLSCache`, which is used by `FLockFreeLinkPolicy::AllocLockFreeLink();`
 * @tparam T The type of the payload
 */
template<class T>
class TLockFreePointerListLIFO : public TLockFreePointerListLIFOPad<T, 0>
{

};

/**
 * Lock-free stack, with no "state bits", with statically parametrizable padding to avoid cache false-sharing,
 * it just forwards calls to `FLockFreePointerListLIFOBase`, internally this object allocates nodes which are containers of a pointer to a `Payload`,
 * the `Payload` is instanced externally, allocation of the aforementioned node is done
 * via `FLockFreeLinkAllocator_TLSCache`, which is used by `FLockFreeLinkPolicy::AllocLockFreeLink();`
 * @tparam T The type of the payload
 * @tparam TPaddingForCacheContention The alignment for the `Head` pointer, it is expected that each node/link also has respective padding for cache contention as well as the payload itself
 */
template<class T, int TPaddingForCacheContention>
class TLockFreePointerListUnordered : public TLockFreePointerListLIFOPad<T, TPaddingForCacheContention>
{

};