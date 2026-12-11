#pragma once
#if PLATFORM_WINDOWS
#include "Windows/MinWindows.h"
#include "GenericPlatform/GenericApplication.h"
#include "Platform.h"
#include <cstdint>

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
    virtual ~FWindowsApplication() override = default;

    /** Pop messages from the message queue assigned to the current thread https://learn.microsoft.com/en-us/windows/win32/winmsg/about-messages-and-message-queues */
    virtual void PumpMessages(const float TimeDelta) override;

    // =========================================================
    // FGenericApplication interface
    // =========================================================

    /** Create a new Win32 window */
    virtual std::shared_ptr<FGenericWindow> MakeWindow() override;

    /** Initialize a new win32 window */
    virtual void InitializeWindow(const std::shared_ptr<FGenericWindow>& Window,
        const std::shared_ptr<FGenericWindowDefinition>& InDefinition,
        const std::shared_ptr<FGenericWindow>& InParent,
        const bool bShowImmediately) override;

protected:

    /** Hidden constructor. */
    FWindowsApplication(
        const HINSTANCE InstanceHandle,
        const HICON IconHandle);

private:
    /** Windows callback for message processing (forwards messages to the FWindowsApplication instance). */
    static LRESULT CALLBACK AppWndProc(HWND hwnd, uint32_t msg, WPARAM wParam, LPARAM lParam);

    /** Registers the Windows class for windows and assigns the application instance and icon */
    static bool RegisterWin32Class(
        const HINSTANCE HInstance,
        const HICON HIcon);

    HINSTANCE InstanceHandle;
};

#endif // !PLATFORM_WINDOWS
