#pragma once
#if PLATFORM_WINDOWS
#include "GenericPlatform/GenericPlatformTLS.h"
#include "Platform.h"

struct FWindowsPlatformTLS : public FGenericPlatformTLS
{
    /**
     * Returns the currently executing thread's id
     */
    MODULE_API static uint32_t GetCurrentThreadId();

    /**
     * Allocates a thread local store slot
     */
    MODULE_API static uint32_t AllocTlsSlot();

    /**
     * Sets a value in the specified TLS slot
     *
     * @param SlotIndex the TLS index to store it in
     * @param Value the value to store in the slot
     */
    MODULE_API static void SetTlsValue(uint32_t SlotIndex,void* Value);

    /**
     * Reads the value stored at the specified TLS slot
     *
     * @return the value stored in the slot
     */
    MODULE_API static void* GetTlsValue(uint32_t SlotIndex);

    /**
     * Frees a previously allocated TLS slot
     *
     * @param SlotIndex the TLS index to store it in
     */
    MODULE_API static void FreeTlsSlot(uint32_t SlotIndex);
};

// typedef FWindowsPlatformTLS FPlatformTLS; // Moved to HAL for better auto complete
#endif
