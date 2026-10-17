#pragma once

#include <atomic>
#include <cstdint>
#include <cassert>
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
 *		thread-shared caches.
 * - Indexed: Class manages allocation of `FIndexedLockFreeLink` objects, or... this is a linear allocator and each
 *		allocation means incrementing an index
 * - Allocator: This class is an allocator of a specific type.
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
		//++NextIndex; // skip the null ptr (Sequentially-consistent increment) romu revisit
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
	 * @param Index The pointer/idex to an item allocated by this allocator
	 * @return The fetched Item
	 */
	[[nodiscard]] /*FORCEINLINE*/ T* GetItem(uint32_t Index)
	{
		// romu revisit
		// if (!Index)
		// {
		// 	return nullptr;
		// }

		uint32_t BlockIndex = Index / ItemsPerPage;
		uint32_t SubIndex = Index % ItemsPerPage;
		assert(
			Index < NextIndex &&
			Index < MaxTotalItems &&
			BlockIndex < MaxBlocks &&
			Pages[BlockIndex] &&
			"Invalid item's index, the item is non-existent");
		return Pages[BlockIndex] + SubIndex;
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
			// Index && // romu revisit
			Index < NextIndex &&
			Index < MaxTotalItems &&
			BlockIndex < MaxBlocks &&
			"Requested index exceeds next index or max total items");

		// Non-existent block, then try to create a new one
		if (!Pages[BlockIndex])
		{
			// Atomically read-compare-exchange, if the read value was distinct the nullptr
			// it means that someone else already created this page and we lost
			T* NewBlock = static_cast<T*>(LockFreeAllocLinks(ItemsPerPage * sizeof(T)));
			if (FPlatformAtomics::InterlockedCompareExchangePtr(
				/* Destination */ reinterpret_cast<void**>(&Pages[BlockIndex]),
				/* New Value */ NewBlock,
				/* Expects */ nullptr) != nullptr)
			{
				// We lost discard block
				assert(Pages[BlockIndex] && Pages[BlockIndex] != NewBlock && "Failed to allocate block but somehow such block was already allocated");
				LockFreeFreeLinks(ItemsPerPage * sizeof(T), NewBlock);
			}
			else
			{
				assert(Pages[BlockIndex] && "Failed to allocate a block of items");
			}
		}
		
		return Pages[BlockIndex] + SubIndex;
	}
	
	alignas(PLATFORM_CACHE_SIZE) std::atomic<uint32_t> NextIndex;
	alignas(PLATFORM_CACHE_SIZE) T* Pages[MaxBlocks];
};
