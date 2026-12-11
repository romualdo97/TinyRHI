#pragma once
#include <cstdint>

/**
 * Generic class to handle thread local storage functionality, not using __thread C++ storage class just for fun and study purposes (and to mimic Unreal).
 * For Windows, we should use Win32 API https://learn.microsoft.com/en-us/windows/win32/procthread/thread-local-storage
 * For Unix, we should use posix thread API https://pubs.opengroup.org/onlinepubs/009695399/functions/pthread_key_create.html
 *
 * Note how all member of this interface are static and not defined by default, which mean that the interface of this object
 * is defined by convention but is not enforced by virtual tables or abstract functions.
 */
struct FGenericPlatformTLS
{
    static constexpr uint32_t InvalidTlsSlot = 0xFFFFFFFF;

    /**
     * Return false if this is an invalid TLS slot
     * @param SlotIndex the TLS index to check
     * @return true if this looks like a valid slot
     */
    static bool IsValidTlsSlot(uint32_t SlotIndex)
    {
        return SlotIndex != InvalidTlsSlot;
    }

#if 0 // provided for reference
    /**
     * Returns the currently executing thread's id
     */
    static uint32_t GetCurrentThreadId(void)
    {
    }

    /**
     * Allocates a thread local store slot
     */
    static uint32_t AllocTlsSlot(void)
    {
    }

    /**
     * Sets a value in the specified TLS slot
     *
     * @param SlotIndex the TLS index to store it in
     * @param Value the value to store in the slot
     */
    static void SetTlsValue(uint32_t SlotIndex,void* Value)
    {
    }

    /**
     * Reads the value stored at the specified TLS slot
     *
     * @return the value stored in the slot
     */
    static void* GetTlsValue(uint32_t SlotIndex)
    {
    }

    /**
     * Frees a previously allocated TLS slot
     *
     * @param SlotIndex the TLS index to store it in
     */
    static void FreeTlsSlot(uint32_t SlotIndex)
    {
    }
#endif
};
