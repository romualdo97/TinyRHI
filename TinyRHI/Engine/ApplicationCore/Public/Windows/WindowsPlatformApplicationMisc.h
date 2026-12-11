#pragma once
#if PLATFORM_WINDOWS

#include "GenericPlatform/GenericPlatformApplicationMisc.h"

/**
 * Manage a Win32 application life-cycle
 */
class FWindowsPlatformApplicationMisc : public FGenericPlatformApplicationMisc
{
public:
    static MODULE_API std::shared_ptr<FGenericApplication> CreateApplication();
    static MODULE_API void RequestMinimize();
    static MODULE_API void PumpMessages(bool bFromMainLoop);
};

// typedef FWindowsPlatformApplicationMisc FPlatformApplicationMisc; Moved to HAL for better autocomplete
#endif // PLATFORM_WINDOWS
