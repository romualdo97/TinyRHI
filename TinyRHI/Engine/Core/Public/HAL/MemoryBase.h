#pragma once

enum
{
    // Default allocator alignment. If the default is specified, the allocator applies to engine rules.
    // Blocks >= 16 bytes will be 16-byte-aligned, Blocks < 16 will be 8-byte aligned. If the allocator does
    // not support allocation alignment, the alignment will be ignored.
    DEFAULT_ALIGNMENT = 0,

    // Minimum allocator alignment
    MIN_ALIGNMENT = 8,
};

/**
 * Inherit from FUseSystemMallocForNew if you want your objects to be placed in memory
 * allocated by the system malloc routines, bypassing GMalloc. This is e.g. used by FMalloc
 * itself.
 */
class FUseSystemMallocForNew
{
public:
    virtual ~FUseSystemMallocForNew() = default;

    /**
     * Overloaded new operator using the system allocator.
     *
     * @param	Size	Amount of memory to allocate (in bytes)
     * @return			A pointer to a block of memory with size Size or nullptr
     */
    void* operator new(size_t Size);

    /**
     * Overloaded delete operator using the system allocator
     *
     * @param	Ptr		Pointer to delete
     */
    void operator delete(void* Ptr);

    /**
     * Overloaded array new operator using the system allocator.
     *
     * @param	Size	Amount of memory to allocate (in bytes)
     * @return			A pointer to a block of memory with size Size or nullptr
     */
    void* operator new[](size_t Size);

    /**
     * Overloaded array delete operator using the system allocator
     *
     * @param	Ptr		Pointer to delete
     */
    void operator delete[](void* Ptr);
};

class FMalloc
    : public FUseSystemMallocForNew
{
public:
    /**
     * Malloc
     */
    virtual void* Malloc(size_t ByteCount, uint32_t AddressAlignment) = 0;

    /**
     * Realloc
     */
    virtual void* Realloc(void* Original, size_t ByteCount, uint32_t AddressAlignment) = 0;

    /**
     * Free
     */
    virtual void Free(void* Original) = 0;

    /**
    * For some allocators this will return the actual size that should be requested to eliminate
    * internal fragmentation. The return value will always be >= Count. This can be used to grow
    * and shrink containers to optimal sizes.
    * This call is always fast and threadsafe with no locking.
    */
    virtual size_t QuantizeSize(size_t Count, uint32_t Alignment)
    {
        return Count; // Default implementation has no way of determining this
    }

    /**
    * If possible determine the internally allocated size of the memory returned by Alloc
    *
    * @param Original - Pointer to memory we are checking the size of
    * @param SizeOut - If possible, this value is set to the size of the passed in pointer
    * @return true if succeeded
    */
    virtual bool GetAllocationSize(void* Original, size_t& SizeOut)
    {
        return false; // Default implementation has no way of determining this
    }

    /**
    * Releases as much memory as possible. Must be called from the main thread.
    */
    virtual void Trim(bool bTrimThreadCaches)
    {
    }

    /**
    * Set up TLS caches on the current thread. These are the threads that we can trim.
    */
    virtual void SetupTLSCachesOnCurrentThread()
    {
    }

    /**
    * Mark TLS caches for the current thread as used. Thread has woken up to do some processing and needs its TLS caches back.
    */
    virtual void MarkTLSCachesAsUsedOnCurrentThread()
    {
    }

    /**
    * Mark TLS caches for current thread as unused. Typically before going to sleep. These are the threads that we can trim without waking them up.
    */
    virtual void MarkTLSCachesAsUnusedOnCurrentThread()
    {
    }

    /**
    * Clears the TLS caches on the current thread and disables any future caching.
    */
    virtual void ClearAndDisableTLSCachesOnCurrentThread()
    {
    }

	/**
	 * Returns if the allocator is guaranteed to be thread-safe and therefore
	 * doesn't need a unnecessary thread-safety wrapper around it.
	 */
	[[nodiscard]] virtual bool IsInternallyThreadSafe() const
    {
    	return false;
    }

	/**
	 * Gets descriptive name for logging purposes.
	 */
	virtual const char* GetDescriptiveName()
    {
    	return "Unspecified allocator";
    }
};
