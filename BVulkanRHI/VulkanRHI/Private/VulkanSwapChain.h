#pragma once

#include "VulkanCommandsDirect.h"

class FVulkanDevice;

class FVulkanSwapChain
{
public:
    FVulkanSwapChain(VkInstance InInstance, FVulkanDevice& InDevice, void* WindowHandle, uint32_t Width, uint32_t Height, std::vector<VkImage>& OutImages);
    void Destroy();
    const VkSwapchainKHR& GetHandle() const { return SwapChain; }

    // Not defined in Unreal
    
    uint32_t GetWidth() const { return InternalWidth; }
    uint32_t GetHeight() const { return InternalHeight; }
    VkFormat GetFormat() const { return ImageFormat; }
    
private:
    VkSwapchainKHR SwapChain;
    FVulkanDevice& Device;
    VkInstance Instance;
    VkSurfaceKHR Surface;

    VkFormat ImageFormat = VK_FORMAT_UNDEFINED;
    uint32_t InternalWidth = 0;
    uint32_t InternalHeight = 0;
};
