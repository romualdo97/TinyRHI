//
// Created by romualdo.villalobos on 3/31/2025.
//

#include "Windows/WindowsApplication.h"

#include "Windows/WindowsWindow.h"

FWindowsApplication* FWindowsApplication::CreateWindowsApplication(
    const HINSTANCE InstanceHandle,
    const HICON IconHandle)
{
    return new FWindowsApplication(InstanceHandle, IconHandle);
}

FWindowsApplication::~FWindowsApplication()
{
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
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); // Unreal manage the cursor their selves, this is null there, we load a default cursor instead https://stackoverflow.com/questions/69844048/if-a-cursor-is-not-defined-at-window-creation-why-does-windows-load-a-default-c
    wc.hbrBackground = nullptr; // Transparent
    wc.lpszMenuName = nullptr;
    wc.lpszClassName = FWindowsWindow::AppWindowClass;

    if (::RegisterClass(&wc))
    {
        return false;
    }

    return true;
}
