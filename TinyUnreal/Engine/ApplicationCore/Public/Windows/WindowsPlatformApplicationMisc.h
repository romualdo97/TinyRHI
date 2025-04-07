#pragma once
#if BUILD_WINDOWS

#include "GenericPlatform/GenericPlatformApplicationMisc.h"

/**
 * Manage a Win32 application life-cycle
 */
class FWindowsPlatformApplicationMisc : public FGenericPlatformApplicationMisc
{
    static MODULE_API FGenericApplication* CreateApplication();
    static MODULE_API void RequestMinimize();
    static MODULE_API void PumpMessages(bool bFromMainLoop);
};

typedef FWindowsPlatformApplicationMisc FPlatformApplicationMisc;
#endif // BUILD_WINDOWS
