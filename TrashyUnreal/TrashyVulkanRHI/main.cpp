#include "VulkanRHI/VulkanDynamicRHI.h"
#include "GenericPlatform/GenericWindow.h"

void HandleWindowSizeChanged(int32_t NewWidth, int32_t NewHeight, bool bIsMinimizing);

int main(int ArgCount, char* ArgValues[])
{
    // Create a Win32 window
    FGenericWindow Window;
    Window.Initialize();

    // React to window re-size
    FGenericApp::SetWindowSizeChangedCallback(HandleWindowSizeChanged);

    // Hack to Pass the native window handle to RHI
    FVulkanDynamicRHI::SetWindowHandle(Window.GetOSWindowHandle());

    // Load vulkan library if available, in unreal this also loads the TrashyVulkanRHI module DLL
    if (!FVulkanDynamicRHI::LoadDynamicRHI())
    {
        return 0;
    }

    // Experiments, just a place to put setup code
    FVulkanDynamicRHI::Get().DoExperimentsSetup();

    // Show after the SwapChain images were cleared, otherwise you see a white window briefly before seeing the cleared images
    Window.Show();

    while (!FGenericApp::HasRequestedExit())
    {
        // Pump messages from operating system, including user input
        FGenericApp::PumpMessages();

        // Skip render if windows was minimized or we requested to exit
        if (FGenericApp::IsMinimized() || FGenericApp::HasRequestedExit())
        {
            continue;
        }

        // Render frame
        FVulkanDynamicRHI::Get().DoExperimentsTick();
    }

    FVulkanDynamicRHI::Get().Shutdown();
    FGenericApp::SetWindowSizeChangedCallback(nullptr);
    return 0;
}

void HandleWindowSizeChanged(int32_t NewWidth, int32_t NewHeight, bool bIsMinimizing)
{
    if (!bIsMinimizing)
    {
        FVulkanDynamicRHI::Get().RHIResizeViewport(nullptr, static_cast<uint32_t>(NewWidth), static_cast<uint32_t>(NewHeight), false);        
    }
}
