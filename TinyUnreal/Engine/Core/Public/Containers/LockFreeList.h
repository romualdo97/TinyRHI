#pragma once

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
	
};
