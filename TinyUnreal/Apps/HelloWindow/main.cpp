
#include <GenericPlatform/GenericApplication.h>
#include "HAL/PlatformApplicationMisc.h"

int main()
{
    std::shared_ptr<FGenericApplication> Application = FPlatformApplicationMisc::CreateApplication();

    std::shared_ptr<FGenericWindow> Window = Application->MakeWindow();

    Application->InitializeWindow(
        Window, // Window
        nullptr, // InDefinition
        nullptr, // InParent
        true); // bShowImmediately

    while (true)
    {
        FPlatformApplicationMisc::PumpMessages(-1.0f);
    }

    return 0;
}
