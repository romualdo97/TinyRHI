#pragma once

#include <vector>

#include "../VulkanDynamicRHI.h"
#include "../RHIDefinitions.h"

class FVulkanQueue;

class FVulkanPhysicalDeviceFeatures
{
public:
    void Query(VkPhysicalDevice PhysicalDevice, uint32_t APIVersion);

    VkPhysicalDeviceFeatures	     Core_1_0;
    VkPhysicalDeviceVulkan11Features Core_1_1;
private:
    // Anything above Core 1.1 cannot be assumed, they should only be used by the device at init time
    VkPhysicalDeviceVulkan12Features Core_1_2;
    VkPhysicalDeviceVulkan13Features Core_1_3;

    friend class FVulkanDevice;
};

class FVulkanDevice  // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
    FVulkanDevice(FVulkanDynamicRHI* InRHI, VkPhysicalDevice InGpu);
    ~FVulkanDevice();

    void InitGPU();
    void CreateDevice(/*TArray<const ANSICHAR*>& DeviceLayers, FVulkanDeviceExtensionArray& UEExtensions*/);
    void PrepareForDestroy();
    void Destroy();
    void WaitUntilIdle();

    VkPhysicalDevice GetGpu() const
    {
        return Gpu;
    }
    
    VkDevice GetInstanceHandle() const
    {
        return Device;
    }

    void SetupPresentQueue(VkSurfaceKHR Surface);
    
    FVulkanQueue* GetGraphicsQueue() const
    {
        return GfxQueue;
    }

    FVulkanQueue* GetPresentQueue() const
    {
        return PresentQueue;
    }
private:
    VkDevice Device;
    VkPhysicalDevice Gpu;
    VkPhysicalDeviceProperties GpuProps;

    FVulkanQueue* GfxQueue;
    FVulkanQueue* PresentQueue;

    EGpuVendorId VendorId = EGpuVendorId::NotQueried;
    FVulkanPhysicalDeviceFeatures PhysicalDeviceFeatures;
    std::vector<VkQueueFamilyProperties> QueueFamilyProps;
    FVulkanDynamicRHI* RHI = nullptr;

    friend class FVulkanDynamicRHI;
};
