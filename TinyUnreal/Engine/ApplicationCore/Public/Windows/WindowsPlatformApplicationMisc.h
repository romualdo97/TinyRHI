#pragma once
#if BUILD_WINDOWS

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
#endif // BUILD_WINDOWS
