#pragma once
#if BUILD_WINDOWS

#include <GenericPlatform/GenericPlatformApplicationMisc.h>

/**
 * Manage a Win32 application life-cycle
 */
class WindowsPlatformApplicationMisc : public FGenericPlatformApplicationMisc
{
    static MODULE_API FGenericApplication* CreateApplication();
    static MODULE_API void RequestMinimize();
    static MODULE_API void PumpMessages(bool bFromMainLoop);
};

#endif // BUILD_WINDOWS
