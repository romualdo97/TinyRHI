#pragma once
#if BUILD_WINDOWS
#include <windows.h>
#include "GenericPlatform/GenericApplication.h"
#include "Platform.h"

/**
 * Win32 implementation of an application
 */
class FWindowsApplication
    : public FGenericApplication
{
public:
    /**
     * Static: Creates a new Win32 application
     *
     * @param InstanceHandle Win32 instance handle.
     * @param IconHandle Win32 application icon handle.
     * @return New application object.
     */
    static MODULE_API FWindowsApplication* CreateWindowsApplication(
        const HINSTANCE InstanceHandle,
        const HICON IconHandle);

    /** Virtual destructor. */
    MODULE_API virtual ~FWindowsApplication();

protected:

    /** Hidden constructor. */
    MODULE_API FWindowsApplication(
        const HINSTANCE InstanceHandle,
        const HICON IconHandle);

private:

    friend LRESULT WindowsApplication_WndProc(HWND hwnd, uint32_t msg, WPARAM wParam, LPARAM lParam);

    /** Windows callback for message processing (forwards messages to the FWindowsApplication instance). */
    static MODULE_API LRESULT CALLBACK AppWndProc(HWND hwnd, uint32_t msg, WPARAM wParam, LPARAM lParam);

    /** Registers the Windows class for windows and assigns the application instance and icon */
    static MODULE_API bool RegisterWin32Class(
        const HINSTANCE HInstance,
        const HICON HIcon);

    HINSTANCE InstanceHandle;
};

#endif // !BUILD_WINDOWS
