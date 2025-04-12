#include "CoreGlobals.h"
#include "GenericPlatform/GenericApplication.h"
#include "GenericPlatform/GenericWindow.h"
#include "GenericPlatform/GenericWindowDefinition.h"
#include "HAL/PlatformApplicationMisc.h"

std::shared_ptr<FGenericWindowDefinition> MakeDefaultDefinition()
{
    return std::make_shared<FGenericWindowDefinition>(
        FGenericWindowDefinition
        {
            .XDesiredPositionOnScreen = 20,
            .YDesiredPositionOnScreen = 0,
            .WidthDesiredOnScreen = 480,
            .HeightDesiredOnScreen = 800,

            .HasOSWindowBorder = true,
            .HasCloseButton = true,
            .SupportsMinimize = true,
            .SupportsMaximize = true,

            .Title = "Hello unicode ∃y ∀x ¬(x ≺ y)! 😀"
        });
}

int main()
{
    std::shared_ptr<FGenericApplication> Application = FPlatformApplicationMisc::CreateApplication();

    std::shared_ptr<FGenericWindow> Window = Application->MakeWindow();

    Application->InitializeWindow(
        Window, // Window
        MakeDefaultDefinition(), // InDefinition
        nullptr, // InParent
        true); // bShowImmediately

    while (!IsEngineExitRequested())
    {
        FPlatformApplicationMisc::PumpMessages(true);
    }

    return 0;
}
