#include "VulkanRHI/VulkanDynamicRHI.h"
#include "GenericPlatform/GenericWindow.h"

int main(int argc, char* argv[])
{
    // Create a Win32 window
    FGenericWindow Window;
    Window.Initialize();

    // Hack to Pass the native window handle to RHI
    FVulkanDynamicRHI::SetWindowHandle(Window.GetOSWindowHandle());

    // Load vulkan library if available
    FVulkanDynamicRHI* VulkanRHI = FVulkanDynamicRHI::CreateDynamicRHI();
    if (!VulkanRHI)
    {
        return 0;
    }
    
    // Initialize vulkan
    VulkanRHI->Init();

    // Experiments not done post logical device init, just a place to put code
    VulkanRHI->DoExperimentsSetup();

    // Show after the SwapChain images were cleared, otherwise you see a white window briefly before seeing the cleared images
    Window.Show();

    // uint32_t FrameCount = 0;
    while (!FGenericApp::HasRequestedExit())
    {
        // Pump messages from operating system, including input
        FGenericApp::PumpMessages();

        VulkanRHI->DoExperimentsTick();

        // ++FrameCount;
        // if (FrameCount >= 1)
        // {
        //     FGenericApp::RequestExit();
        // }
    }

    VulkanRHI->Shutdown();
    delete VulkanRHI;
    return 0;
}
