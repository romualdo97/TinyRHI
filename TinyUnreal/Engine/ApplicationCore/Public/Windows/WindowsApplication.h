#pragma once
#if BUILD_WINDOWS
#include <windows.h>
#include "GenericPlatform/GenericApplication.h"
#include "Platform.h"

/**
 * Win32 implementation of an application
 */
class FWindowsApplication final : public FGenericApplication
{
public:
    /**
     * Static: Creates a new Win32 application
     *
     * @param InstanceHandle Win32 instance handle.
     * @param IconHandle Win32 application icon handle.
     * @return New application object.
     */
    static std::shared_ptr<FWindowsApplication> CreateWindowsApplication(
        const HINSTANCE InstanceHandle,
        const HICON IconHandle);

    /** Virtual destructor. */
    ~FWindowsApplication() override;

    /** Pop messages from the message queue assigned to the current thread https://learn.microsoft.com/en-us/windows/win32/winmsg/about-messages-and-message-queues */
    void PumpMessages(const float TimeDelta) override;

    // GenericApplication overrides
    std::shared_ptr<FGenericWindow> MakeWindow() override;

    void InitializeWindow(const std::shared_ptr<FGenericWindow>& Window,
        const std::shared_ptr<FGenericWindowDefinition>& InDefinition,
        const std::shared_ptr<FGenericWindow>& InParent,
        const bool bShowImmediately) override;

protected:

    /** Hidden constructor. */
    MODULE_API FWindowsApplication(
        const HINSTANCE InstanceHandle,
        const HICON IconHandle);

private:
    /** Windows callback for message processing (forwards messages to the FWindowsApplication instance). */
    static MODULE_API LRESULT CALLBACK AppWndProc(HWND hwnd, uint32_t msg, WPARAM wParam, LPARAM lParam);

    /** Registers the Windows class for windows and assigns the application instance and icon */
    static MODULE_API bool RegisterWin32Class(
        const HINSTANCE HInstance,
        const HICON HIcon);

    HINSTANCE InstanceHandle;
};

#endif // !BUILD_WINDOWS
