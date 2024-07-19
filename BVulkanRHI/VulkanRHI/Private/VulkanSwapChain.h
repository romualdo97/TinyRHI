#pragma once

#include "VulkanCommandsDirect.h"

class FVulkanDevice;

class FVulkanSwapChain
{
public:
    FVulkanSwapChain(VkInstance InInstance, FVulkanDevice& InDevice, void* WindowHandle, uint32_t Width, uint32_t Height, std::vector<VkImage>& OutImages);
    void Destroy();
    VkSwapchainKHR GetInstanceHandle() const { return SwapChain; }
private:
    VkSwapchainKHR SwapChain;
    FVulkanDevice& Device;
    VkInstance Instance;
    VkSurfaceKHR Surface;

    VkFormat ImageFormat = VK_FORMAT_UNDEFINED;
    uint32_t InternalWidth = 0;
    uint32_t InternalHeight = 0;
};
