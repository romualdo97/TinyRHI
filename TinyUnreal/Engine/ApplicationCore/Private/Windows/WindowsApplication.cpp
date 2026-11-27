#include "Windows/WindowsApplication.h"
#include "Windows/WindowsWindow.h"
#include "CoreGlobals.h"
#include "Logging/Log.h"
#include "ApplicationCoreLogs.h"

std::shared_ptr<FWindowsApplication> FWindowsApplication::CreateWindowsApplication(
    const HINSTANCE InstanceHandle,
    const HICON IconHandle)
{
    return std::shared_ptr<FWindowsApplication>(new FWindowsApplication(InstanceHandle, IconHandle));
}

void FWindowsApplication::PumpMessages(const float TimeDelta)
{
    // This function is called occasionally when the main tick is not doing the pump, adding just for reference and comment,
    // the real one is FWindowsPlatformApplicationMisc::PumpMessages
    MSG Message;

    // Standard Windows message handling
    while (::PeekMessage(&Message, nullptr, 0, 0, PM_REMOVE))
    {
        ::TranslateMessage(&Message);
        ::DispatchMessage(&Message);
    }
}

std::shared_ptr<FGenericWindow> FWindowsApplication::MakeWindow()
{
    return FWindowsWindow::Make();
}

void FWindowsApplication::InitializeWindow(
    const std::shared_ptr<FGenericWindow>& Window,
    const std::shared_ptr<FGenericWindowDefinition>& InDefinition,
    const std::shared_ptr<FGenericWindow>& InParent,
    const bool bShowImmediately)
{
    std::shared_ptr<FWindowsWindow> Win32Window = std::dynamic_pointer_cast<FWindowsWindow>(Window);
    std::shared_ptr<FWindowsWindow> Win32Parent = std::dynamic_pointer_cast<FWindowsWindow>(InParent);
    if (!Win32Window)
    {
        return;
    }

    Win32Window->Initialize(*this, InDefinition, InstanceHandle, Win32Parent, bShowImmediately);
}

FWindowsApplication::FWindowsApplication(
    const HINSTANCE InInstanceHandle,
    const HICON InIconHandle)
    : InstanceHandle(InInstanceHandle)
{
    // Register the Win32 class for Slate windows and assign the application instance and icon
    const bool bClassRegistered = RegisterWin32Class(InstanceHandle, InIconHandle);
}

LRESULT FWindowsApplication::AppWndProc(HWND hwnd, uint32_t msg, WPARAM wParam, LPARAM lParam)
{
    // ReSharper disable once CppDefaultCaseNotHandledInSwitchStatement
    switch (msg)
    {
        case WM_CLOSE:
        {
            TINY_LOG(LogApplicationCore, ELogVerbosity::Log, "Close bypassed");
            RequestEngineExit(FUtf8String{"User closed the application"});
            return 0;
        }

        case WM_DESTROY:
        {
            TINY_LOG(LogApplicationCore, ELogVerbosity::Log, "Destroying window");

            // https://stackoverflow.com/questions/3155782/what-is-the-difference-between-wm-quit-wm-close-and-wm-destroy-in-a-windows-pr
            // Make the next GetMessage or PeekMessage to return 0 or false and the WM_QUIT event
            // PostQuitMessage(0);
            return 0;
        }

        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            const HDC hdc = BeginPaint(hwnd, &ps);

            // All painting occurs here, between BeginPaint and EndPaint.
            FillRect(hdc, &ps.rcPaint, (HBRUSH) (COLOR_WINDOW+1));

            EndPaint(hwnd, &ps);
            return 0;
        }

        // Sent to a window when the window is about to be hidden or shown.
        case WM_SIZE:
        {
            const int32_t NewWidth = LOWORD(lParam);
            const int32_t NewHeight = HIWORD(lParam);
            TINY_LOG(LogApplicationCore, ELogVerbosity::Log, "Was minimized");
            return 0;
        }

        case WM_LBUTTONDOWN:
        {
            return 0;
        }

        case WM_KEYUP:
        {
            if (wParam == VK_ESCAPE)
            {
                TINY_LOG(LogApplicationCore, ELogVerbosity::Log, "Scape pressed");
            }
            return 0;
        }
    }

    return DefWindowProc(hwnd, msg, wParam, lParam);
}

bool FWindowsApplication::RegisterWin32Class(
    const HINSTANCE HInstance,
    const HICON HIcon)
{
    // https://stackoverflow.com/questions/69844048/if-a-cursor-is-not-defined-at-window-creation-why-does-windows-load-a-default-c
    WNDCLASS wc;
    wc.style = CS_DBLCLKS; // We want to receive double clicks
    wc.lpfnWndProc = AppWndProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = HInstance;
    wc.hIcon = HIcon;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW); // Unreal manage the cursor their selves, this is null there, we load a default cursor instead https://stackoverflow.com/questions/69844048/if-a-cursor-is-not-defined-at-window-creation-why-does-windows-load-a-default-c
    wc.hbrBackground = nullptr; // Transparent
    wc.lpszMenuName = nullptr;
    wc.lpszClassName = FWindowsWindow::AppWindowClass;

    if (!::RegisterClassW(&wc))
    {
        ::MessageBoxW(nullptr, TEXT("Window Registration Failed!"), TEXT("Error!"), MB_ICONEXCLAMATION | MB_OK);
        return false;
    }

    return true;
}
