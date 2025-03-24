#if BUILD_WINDOWS
#include <GenericPlatform/Windows/WindowsPlatformApplicationMisc.h>

FGenericApplication* WindowsPlatformApplicationMisc::CreateApplication()
{
    return nullptr;
}

void WindowsPlatformApplicationMisc::RequestMinimize()
{

}

void WindowsPlatformApplicationMisc::PumpMessages(bool bFromMainLoop)
{

}

#endif // BUILD_WINDOWS
