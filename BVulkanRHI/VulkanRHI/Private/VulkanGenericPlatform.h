#pragma once

#include <vector>

#include "VulkanLoader.h"

class FVulkanPhysicalDeviceFeatures;
class FVulkanDevice;

/**
 * The platform interface, and empty implementations for platforms that don't need em.
 * Note that this is a static class
 */
class FVulkanGenericPlatform
{
public:
    static bool IsSupported() { return true; }

    static bool LoadVulkanLibrary() { return true; }
    static bool LoadVulkanInstanceFunctions(VkInstance InInstance);
    static void ClearVulkanInstanceFunctions();
    static void FreeVulkanLibrary() {}
    static void GetInstanceExtensions(std::vector<const char *>&) {}
    static void GetDeviceExtensions(std::vector<const char *>&) {}
    static void InitDevice(FVulkanDevice* InDevice) {}
    
    // Create the platform-specific surface object - required
    static void CreateSurface(void* WindowHandle, VkInstance Instance, VkSurfaceKHR* OutSurface) {}
    
    static void RestrictEnabledPhysicalDeviceFeatures(FVulkanPhysicalDeviceFeatures* InOutFeaturesToEnable) {}
};