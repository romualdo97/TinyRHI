#pragma once
#include <memory>
#if BUILD_WINDOWS
#include <windows.h>
#include "Platform.h"
#include "GenericPlatform/GenericWindow.h"

struct FGenericWindowDefinition;
class FWindowsApplication;

/**
 * A platform specific implementation of FNativeWindow.
 * Native Windows provide platform-specific backing for and are always owned by an SWindow.
 */
class FWindowsWindow : public FGenericWindow
{
public:
    /** Win32 requirement: see CreateWindowEx and RegisterClassEx. */
    static const TCHAR AppWindowClass[];

    /** Create a new FWin32Window. */
    static std::shared_ptr<FWindowsWindow> Make();

    /** Destructor. */
    ~FWindowsWindow() override;

    /** Initialize the win32 window using operating system functions */
    void Initialize(
        const FWindowsApplication& Application,
        const std::shared_ptr<FGenericWindowDefinition>& InDefinition,
        HINSTANCE InInstance,
        const std::shared_ptr<FWindowsWindow>& InParent,
        const bool bShowImmediately);

    /** Gets the Window's handle. */
    [[nodiscard]] HWND GetHWnd() const;

private:
    /** Protect the constructor; only TSharedRefs of this class can be made. */
    FWindowsWindow();

    /** The window handle */
    HWND HWnd;
};
#endif // BUILD_WINDOWS
