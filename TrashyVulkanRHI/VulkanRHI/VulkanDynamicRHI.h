#pragma once

#include <vector>

#include "VulkanThirdParty.h"

class FVulkanViewport;
class FVulkanSwapChain;
class FVulkanCommandBufferManager;
class FVulkanDevice;

struct FOptionalVulkanInstanceExtensions
{
    struct FActivatedExtensions
    {
        // UE_DEPRECATED(5.3, "Vulkan 1.1 is now a requirement so there is no need to check these capabilities.")
        // uint32_t HasKHRExternalMemoryCapabilities : 1;

        // UE_DEPRECATED(5.3, "Vulkan 1.1 is now a requirement so there is no need to check these capabilities.")
        // uint32_t HasKHRGetPhysicalDeviceProperties2 : 1;

        // Romu: Empty, nothing needed here, adding just for visibility on the code study
    };

    union
    {
        FActivatedExtensions Activated;
        uint32_t Packed;
    };

    FOptionalVulkanInstanceExtensions()
        : Packed(0)
    {
        static_assert(sizeof(Packed) == sizeof(FOptionalVulkanInstanceExtensions), "More bits needed!");
    }
};

/** The interface which is implemented by the dynamically bound RHI. */
class FVulkanDynamicRHI /* : public IVulkanDynamicRHI */ // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
    // Used for debug, these are not present in unreal
    static bool LoadDynamicRHI(); // this is in reality at FVulkanDynamicRHIModule::CreateRHI, not copying as I'm only implementing vulkan for the moment
    static void SetWindowHandle(void*); // Hack to allow RHI see the operating system handle for a window (Hwnd in Win32)
    static void* GetWindowHandle();
    void DoExperimentsSetup();
    void DoExperimentsTick();

    static FVulkanDynamicRHI& Get();
    
    /** Initialization constructor. */
    FVulkanDynamicRHI();

    /** Destructor */
    ~FVulkanDynamicRHI();

    // void Init(); // FDynamicRHI interface, ignore Init for now
    void Shutdown();

    void InitInstance();

    std::vector<const char*> SetupInstanceLayers();
    
    uint32_t GetApiVersion() const { return ApiVersion; }

    // start IVulkanDynamicRHI interface
    FVulkanViewport* RHICreateViewport(void* WindowHandle, uint32_t SizeX, uint32_t SizeY, bool bIsFullscreen, VkFormat PreferredPixelFormat);
    void RHIResizeViewport(FVulkanViewport* Viewport, uint32_t SizeX, uint32_t SizeY, bool bIsFullscreen);
    // end IVulkanDynamicRHI interface
    
protected:
    void CreateInstance();
    void SelectDevice();

    uint32_t ApiVersion = 0;
    VkInstance Instance;
    std::vector<const char*> InstanceExtensions;
    std::vector<const char*> InstanceLayers;

    FVulkanDevice* Device;

    /** A list of all viewport RHIs that have been created. */
    std::vector<FVulkanViewport*> Viewports;

    FOptionalVulkanInstanceExtensions OptionalInstanceExtensions;

    friend class FVulkanViewport;
};
