#pragma once
#if PLATFORM_WINDOWS
#include <memory>
#include <cstdint>
#include "Windows/MinWindows.h"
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
    ~FWindowsWindow() override = default;

    /** Initialize the win32 window using operating system functions */
    void Initialize(
         const FWindowsApplication& Application,
         const std::shared_ptr<FGenericWindowDefinition>& InDefinition,
         HINSTANCE InInstance,
         const std::shared_ptr<FWindowsWindow>& InParent,
         const bool bShowImmediately);

    /** Gets the Window's handle. */
    [[nodiscard]] HWND GetHWnd() const;

    // =========================================================
    // FGenericWindow interface
    // =========================================================

    [[nodiscard]] virtual void* GetOSWindowHandle() const override;
    virtual void Destroy() override;
    virtual void Minimize() override;
    virtual void Maximize() override;

private:
    /** Protect the constructor; only TSharedRefs of this class can be made. */
    FWindowsWindow();

private:
    /** The application that owns this window. */
    const FWindowsApplication* OwningApplication;

    /** The window handle */
    HWND HWnd;

    /** Store the window region size for querying whether a point lies within the window. */
    uint32_t RegionWidth;
    uint32_t RegionHeight;
};
#endif // PLATFORM_WINDOWS
