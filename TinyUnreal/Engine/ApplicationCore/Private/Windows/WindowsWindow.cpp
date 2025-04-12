#include "Windows/WindowsWindow.h"
#include "GenericPlatform/GenericWindowDefinition.h"

std::wstring ToWideString(const std::string& InString)
{
    std::wstring WideString;
    WideString.reserve(InString.length() + 1);
    MultiByteToWideChar(
        CP_UTF8/* CodePage */,
        0 /* Flags, must be 0 for UTF8 */,
        InString.c_str() /* String to make wide */,
        -1 /* Until null terminating character */,
        WideString.data() /* Output data */,
        static_cast<int>(InString.length()) + 1);
    return WideString;
}

const TCHAR FWindowsWindow::AppWindowClass[] = TEXT("TinyEngineWindow");

std::shared_ptr<FWindowsWindow> FWindowsWindow::Make()
{
    return std::shared_ptr<FWindowsWindow>(new FWindowsWindow());
}

FWindowsWindow::FWindowsWindow()
    : HWnd(nullptr)
{
}

void FWindowsWindow::Initialize(
    const FWindowsApplication& Application,
    const std::shared_ptr<FGenericWindowDefinition>& InDefinition,
    HINSTANCE InInstance,
    const std::shared_ptr<FWindowsWindow>& InParent,
    const bool bShowImmediately)
{
    Definition =  InDefinition;
    OwningApplication = &Application;

    // uint32_t SmilyUtf8 = '😀';
    // const uint8_t vSmilyUtf8[] = "😀";
    const wchar_t SimlyUtf16Fun[] = L"😀";
    //
    // const char16_t CanBeUsed[] = L"2";
    wchar_t vSmilyUtf16[3];
    // std::wstring SmilyUtf16 = ToWideString("😀");
    // vSmilyUtf16[0] = SmilyUtf16[0];
    // vSmilyUtf16[1] = SmilyUtf16[1];
    // vSmilyUtf16[2] = SmilyUtf16[2];

    // https://learn.microsoft.com/en-us/windows/win32/winmsg/window-styles
    uint32_t WindowStyle = WS_SYSMENU | WS_CAPTION;
    WindowStyle |= WS_MINIMIZEBOX;
    WindowStyle |= WS_MAXIMIZEBOX;

    // https://stackoverflow.com/questions/4843806/winapi-create-a-window-with-a-specified-client-area-size
    // Calculate the required size of the window rectangle based on desired client area size
    int WindowX = static_cast<int>(Definition->XDesiredPositionOnScreen);
    int WindowY = static_cast<int>(Definition->YDesiredPositionOnScreen);
    int WindowWidth = static_cast<int>(Definition->WidthDesiredOnScreen);
    int WindowHeight = static_cast<int>(Definition->HeightDesiredOnScreen);

    RECT BorderRect = { 0, 0, 0, 0 };
    if (::AdjustWindowRectEx(&BorderRect, WindowStyle, false, 0))
    {
        // Inflate the window size by the OS border
        WindowWidth += BorderRect.right - BorderRect.left;
        WindowHeight += BorderRect.bottom - BorderRect.top;
    }

    // Make the Window title wide char
    // https://learn.microsoft.com/en-us/windows/win32/api/stringapiset/nf-stringapiset-multibytetowidechar
    // https://en.cppreference.com/w/cpp/string/multibyte/mbrtowc
    // https://stackoverflow.com/questions/39927519/how-to-convert-stdstring-to-wchar

    // Create the window. we only support W (USC-2) terminated functions
    HWnd = ::CreateWindowW(
        AppWindowClass,                             // Window class
        ToWideString(Definition->Title).c_str(),    // Window text
        WindowStyle,                                // Window style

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
        ::MessageBoxW(nullptr, TEXT("Window Registration Failed!"), TEXT("Error!"), MB_ICONEXCLAMATION | MB_OK);
        return;
    }

    ::SetWindowPos(HWnd, nullptr, WindowX, WindowY, WindowWidth, WindowHeight, SWP_NOZORDER | SWP_NOACTIVATE );

    if (bShowImmediately)
    {
        ::ShowWindow(HWnd, SW_SHOW);
    }
}

void* FWindowsWindow::GetOSWindowHandle() const
{
    return HWnd;
}

void FWindowsWindow::Destroy()
{
    ::DestroyWindow(HWnd);
}

void FWindowsWindow::Minimize()
{

}

void FWindowsWindow::Maximize()
{

}
