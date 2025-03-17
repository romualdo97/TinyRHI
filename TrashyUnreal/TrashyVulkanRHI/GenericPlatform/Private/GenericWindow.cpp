#include "../GenericWindow.h"

#include <iostream>
#include <windows.h>

constexpr wchar_t GAppWindowClass[] = L"UnrealWindow";
static HINSTANCE GAppInstanceHandle;
static bool GHasRequestedExit;
static bool GbIsMinimized = false;

void (*OnWindowSizeChangedCallback)(int32_t Width, int32_t Height, bool bIsMinimizing);

static HINSTANCE GetAppInstanceHandle()
{
    if (!GAppInstanceHandle)
    {
        GAppInstanceHandle = GetModuleHandle(nullptr);
    }

    return GAppInstanceHandle;
}

LRESULT WindowsApplication_WndProc(HWND hwnd, uint32_t msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
        case WM_DESTROY:
        {
            std::cout << "Request exit\n";
            FGenericApp::RequestExit();
            // PostQuitMessage(0);
            return 0;
        }

        // Sent to a window when the window is about to be hidden or shown.
        case WM_SIZE:
        {
            const int32_t NewWidth = LOWORD(lParam);
            const int32_t NewHeight = HIWORD(lParam);
            GbIsMinimized = wParam == SIZE_MINIMIZED;
            if (OnWindowSizeChangedCallback != nullptr)
            {
                OnWindowSizeChangedCallback(NewWidth, NewHeight, GbIsMinimized);
            }
            std::cout << "WasMinimized: " << GbIsMinimized << std::endl;
        }       

    // case WM_PAINT:
    //     {
    //         PAINTSTRUCT ps;
    //         const HDC hdc = BeginPaint(hwnd, &ps);
    //         
    //         // All painting occurs here, between BeginPaint and EndPaint.
    //         FillRect(hdc, &ps.rcPaint, (HBRUSH) (COLOR_WINDOW+1));
    //         
    //         EndPaint(hwnd, &ps);
    //     }

        case WM_LBUTTONDOWN:
        {
            return 0;
        }

        case WM_KEYUP:
        {
            if (wParam == VK_ESCAPE)
            {
                FGenericApp::RequestExit();
            }
            return 0;
        }
    }

    return DefWindowProc(hwnd, msg, wParam, lParam);
}

static bool WindowsApplication_RegisterWindowsClass()
{
    
    // https://stackoverflow.com/questions/69844048/if-a-cursor-is-not-defined-at-window-creation-why-does-windows-load-a-default-c
    WNDCLASS wc;
    wc.style = CS_DBLCLKS; // We want to receive double clicks
    wc.lpfnWndProc = WindowsApplication_WndProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = GetAppInstanceHandle();
    wc.hIcon = nullptr;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); // Unreal manage the cursor their selves, this is null there, we load a default cursor instead https://stackoverflow.com/questions/69844048/if-a-cursor-is-not-defined-at-window-creation-why-does-windows-load-a-default-c
    wc.hbrBackground = nullptr; // Transparent
    wc.lpszMenuName = nullptr;
    wc.lpszClassName = GAppWindowClass;

    if (!::RegisterClass(&wc))
    {
        std::cerr << "Window Registration Failed!\n";
        return false;
    }

    return true;
}

void FGenericApp::SetWindowSizeChangedCallback(void(*Callback)(int32_t, int32_t, bool))
{
    OnWindowSizeChangedCallback = Callback;
}

bool FGenericApp::HasRequestedExit()
{
    return GHasRequestedExit;
}

bool FGenericApp::IsMinimized()
{
    return GbIsMinimized;
}

void FGenericApp::RequestExit()
{
    GHasRequestedExit = true;
}

// ReSharper disable once CppMemberFunctionMayBeStatic
void FGenericApp::PumpMessages()
{
    MSG Message;

    // Standard Windows message handling
    while (PeekMessage(&Message, nullptr, 0, 0, PM_REMOVE))
    { 
        ::TranslateMessage(&Message);
        ::DispatchMessage(&Message); 
    }
}

// Unreal handles HInstance, Wnd class and input receiving from another class called FGenericApplication, then the generic application
// creates generic windows, here we "hack" our way, creating an HInstance and then passing to the window

FGenericWindow::FGenericWindow()
    : HWnd()
{
    WindowsApplication_RegisterWindowsClass(); // Unreal does this in FWindowsApplication constructor, which then creates a FGenericWindow
}

FGenericWindow::~FGenericWindow()
{
    Destroy();
}

void FGenericWindow::Initialize()
{
    const HINSTANCE InInstance = GetAppInstanceHandle();

    // https://learn.microsoft.com/en-us/windows/win32/winmsg/window-styles
    uint32_t WindowStyle = WS_SYSMENU | WS_CAPTION;
    WindowStyle |= WS_MINIMIZEBOX;
    WindowStyle |= WS_MAXIMIZEBOX;
    
    // if (bool bHasOSWindowBorder = false)
    // {
    //     WindowExStyle = WS_EX_WINDOWEDGE;
    //     // TODO: Study this in unreal
    // }
    // else
    // {
    //     // OS Window border setup
    //     WindowExStyle = WS_EX_APPWINDOW | WS_MAXIMIZEBOX;
    // }

    // https://stackoverflow.com/questions/4843806/winapi-create-a-window-with-a-specified-client-area-size
    // Calculate the required size of the window rectangle based on desired client area size
    constexpr int DesiredClientWidth = 640;
    constexpr int DesiredClientHeight = 480;
    int WindowWidth = DesiredClientWidth;
    int WindowHeight = DesiredClientHeight;

    RECT BorderRect = { 0, 0, 0, 0 };
    if (AdjustWindowRectEx(&BorderRect, WindowStyle, false, 0))
    {
        // Inflate the window size by the OS border
        WindowWidth += BorderRect.right - BorderRect.left;
        WindowHeight += BorderRect.bottom - BorderRect.top;
    }
    
    // Create the window.
    HWnd = CreateWindowEx(
        0,                              // Optional window styles.
        GAppWindowClass,                // Window class
        L"Learn to Vulkan",             // Window text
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

    if (HWnd == nullptr)
    {
        std::cerr << "Error creating window\n";
        return;
    }
}

void FGenericWindow::Destroy()
{
    ::DestroyWindow(HWnd);
}

void FGenericWindow::Show()
{
    ::ShowWindow(HWnd, SW_SHOW);
}