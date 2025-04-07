#if BUILD_WINDOWS
#include "Windows/WindowsApplication.h"
#include "Windows/WindowsPlatformApplicationMisc.h"

FGenericApplication* FWindowsPlatformApplicationMisc::CreateApplication()
{
    // Unreal grabs this from the WinMain function (for win32 windowed applications),
    // temporarily ignoring that approach to allow usage of the standard C/C++ main function
    // and avoid creating a Win32 console for the exe
    HINSTANCE hInstance = GetModuleHandleW(nullptr);

    // TODO: Handle icon creation

    return FWindowsApplication::CreateWindowsApplication(hInstance, nullptr);
}

void FWindowsPlatformApplicationMisc::RequestMinimize()
{

}

void FWindowsPlatformApplicationMisc::PumpMessages(bool bFromMainLoop)
{

}

#endif // BUILD_WINDOWS
