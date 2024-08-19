#include "VulkanRHI/VulkanDynamicRHI.h"
#include "GenericPlatform/GenericWindow.h"

void HandleWindowSizeChanged(int32_t NewWidth, int32_t NewHeight, bool bIsMinimizing);

int main(int argc, char* argv[])
{
    // Create a Win32 window
    FGenericWindow Window;
    Window.Initialize();

    // React to window re-size
    FGenericApp::SetWindowSizeChangedCallback(HandleWindowSizeChanged);
    
    // Hack to Pass the native window handle to RHI
    FVulkanDynamicRHI::SetWindowHandle(Window.GetOSWindowHandle());

    // Load vulkan library if available, in unreal this also load the VulkanRHI module DLL
    if (!FVulkanDynamicRHI::LoadDynamicRHI())
    {
        return 0;
    }

    // Experiments not done post logical device init, just a place to put code
    FVulkanDynamicRHI::Get().DoExperimentsSetup();

    // Show after the SwapChain images were cleared, otherwise you see a white window briefly before seeing the cleared images
    Window.Show();

    while (!FGenericApp::HasRequestedExit())
    {
        // Pump messages from operating system, including input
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
