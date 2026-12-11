#pragma once

#include <memory>
#include <vector>

#include "VulkanLoader.h"

class FVulkanDevice;
class FVulkanDeviceExtension;
class FVulkanPhysicalDeviceFeatures;
class FVulkanInstanceExtension;

using FVulkanDeviceExtensionArray = std::vector<std::unique_ptr<FVulkanDeviceExtension>>;
using FVulkanInstanceExtensionArray = std::vector<std::unique_ptr<FVulkanInstanceExtension>>;

/**
 * The platform interface, and empty implementations for platforms that don't need em.
 * Note that this is a static class
 */
class FVulkanGenericPlatform
{
public:
    /** Allows a platform to indicate if vulkan is not supported */
    static bool IsSupported() { return true; }

    /** Load vulkan functions from dll using the OS api (e.g. GetProcAddress) */
    static bool LoadVulkanLibrary() { return true; }

    /** Load vulkan functions that require a VKInstance (vkGetDeviceProcAddr) */
    static bool LoadVulkanInstanceFunctions(VkInstance InInstance);

    /** Nullifies ptr to loaded vulkan functions */
    static void ClearVulkanInstanceFunctions();

    /** Unload Vulkan library DLL */
    static void FreeVulkanLibrary() {}

    /** Get platform specific extensions that should be loaded during VkInstance initialization */
    static void GetInstanceExtensions(FVulkanInstanceExtensionArray& OutExtensions) {}

    /** Get platform specific extensions that should be loaded during VkDevice initialization */
    static void GetDeviceExtensions(FVulkanDevice* Device, FVulkanDeviceExtensionArray& OutExtensions) {}

    /** Callback called after VkDevice is initialized */
    static void InitDevice(FVulkanDevice* InDevice) {}

    /** Create a surface from a OS window handle */
    static void CreateSurface(void* WindowHandle, VkInstance Instance, VkSurfaceKHR* OutSurface) {}

    /** Allows the current platform to disable vulkan core features i.e. features from Vulkan 1.0, 1.2 and 1.3  */
    static void RestrictEnabledPhysicalDeviceFeatures(FVulkanPhysicalDeviceFeatures& InOutFeaturesToEnable);
    
    /** Allow platforms to perform their own frame pacing, called before Present. Returns true if the platform has done frame pacing, false otherwise. */
    static bool FramePace(FVulkanDevice& Device, void* WindowHandle, VkSwapchainKHR Swapchain, uint32_t PresentID, VkPresentInfoKHR& Info) { return false; }

    // Allow platforms to do extra work on present
    static VkResult Present(VkQueue Queue, const VkPresentInfoKHR& PresentInfo);

    // Allow platforms to track swapchain creation
    static VkResult CreateSwapchainKHR(void* WindowHandle, VkPhysicalDevice PhysicalDevice, VkDevice Device, const VkSwapchainCreateInfoKHR* CreateInfo, const VkAllocationCallbacks* Allocator, VkSwapchainKHR* Swapchain);

    // Allow platforms to track swapchain destruction
    static void DestroySwapchainKHR(VkDevice Device, VkSwapchainKHR Swapchain, const VkAllocationCallbacks* Allocator);
};