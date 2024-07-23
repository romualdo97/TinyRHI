#pragma once

#include <vector>

#include "VulkanThirdParty.h"

class FVulkanSwapChain;
class FVulkanCommandBufferManager;
class FVulkanDevice;

/** The interface which is implemented by the dynamically bound RHI. */
class FVulkanDynamicRHI /* : public IVulkanDynamicRHI */ // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
    // Used for debug, these are not present in unreal
    static FVulkanDynamicRHI* CreateDynamicRHI(); // this is in reality at FVulkanDynamicRHIModule::CreateRHI, not copying as I'm only implementing vulkan for the moment
    static void SetWindowHandle(void*); // Hack to allow RHI see the operating system handle for a window (Hwnd in Win32)
    static void* GetWindowHandle();
    void DoExperimentsSetup();
    void DoExperimentsTick();
    
    /** Initialization constructor. */
    FVulkanDynamicRHI();

    /** Destructor */
    ~FVulkanDynamicRHI();

    void Init();
    void Shutdown();

    std::vector<const char*> SetupInstanceLayers();
    
    uint32_t GetApiVersion() const { return ApiVersion; }
    
protected:
    void CreateInstance();
    void SelectDevice();

    uint32_t ApiVersion = 0;
    VkInstance Instance;
    std::vector<const char*> InstanceExtensions;
    std::vector<const char*> InstanceLayers;

    FVulkanDevice* Device;
    FVulkanCommandBufferManager* CommandBufferManager; // Unreal stores this object in an FVulkanCommandListContext object
    FVulkanSwapChain* SwapChain; // Unreal does this in a Viewport object
};
