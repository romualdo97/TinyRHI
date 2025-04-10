#include "Windows/WindowsWindow.h"

const TCHAR FWindowsWindow::AppWindowClass[] = TEXT("TinyEngineWindow");

std::shared_ptr<FWindowsWindow> FWindowsWindow::Make()
{
    return std::shared_ptr<FWindowsWindow>(new FWindowsWindow());
}

FWindowsWindow::FWindowsWindow()
    : HWnd(nullptr)
{
}

FWindowsWindow::~FWindowsWindow()
{

}

void FWindowsWindow::Initialize(
    const FWindowsApplication& Application,
    const std::shared_ptr<FGenericWindowDefinition>& InDefinition,
    HINSTANCE InInstance,
    const std::shared_ptr<FWindowsWindow>& InParent,
    const bool bShowImmediately)
{
    Definition = InDefinition;

    // https://learn.microsoft.com/en-us/windows/win32/winmsg/window-styles
    uint32_t WindowStyle = WS_SYSMENU | WS_CAPTION;
    WindowStyle |= WS_MINIMIZEBOX;
    WindowStyle |= WS_MAXIMIZEBOX;

    // https://stackoverflow.com/questions/4843806/winapi-create-a-window-with-a-specified-client-area-size
    // Calculate the required size of the window rectangle based on desired client area size
    constexpr int DesiredClientWidth = 640;
    constexpr int DesiredClientHeight = 480;
    int WindowWidth = DesiredClientWidth;
    int WindowHeight = DesiredClientHeight;

    RECT BorderRect = { 0, 0, 0, 0 };
    if (::AdjustWindowRectEx(&BorderRect, WindowStyle, false, 0))
    {
        // Inflate the window size by the OS border
        WindowWidth += BorderRect.right - BorderRect.left;
        WindowHeight += BorderRect.bottom - BorderRect.top;
    }

    // Create the window.
    HWnd = ::CreateWindow(
        AppWindowClass,                 // Window class
        TEXT("Learn to Vulkan"),        // Window text
        WindowStyle,                    // Window style

        // Size and position
        CW_USEDEFAULT, CW_USEDEFAULT,
        WindowWidth,
        WindowHeight,

        nullptr,        // Parent window
        nullptr,        // Menu
        InInstance,     // Instance handle
        nullptr         // Additional application data
    );

    if (!HWnd)
    {
        ::MessageBox(nullptr, TEXT("Window Registration Failed!"), TEXT("Error!"), MB_ICONEXCLAMATION | MB_OK);
        return;
    }

    if (bShowImmediately)
    {
        ::ShowWindow(HWnd, SW_SHOW);
        ::MessageBox(nullptr, TEXT("Window Created!"), TEXT("Succeed!"), MB_ICONINFORMATION | MB_OK);
    }
}
