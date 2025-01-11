#pragma once

#include "VulkanCommandsDirect.h"

class FVulkanQueue;

namespace VulkanRHI
{
    class FFence;
    class FSemaphore;
}

class FVulkanDevice;

/** If should block host up to acquiring an image from the presentation engine, unreal makes this false in Android and true in other platforms */
#define VULKAN_USE_IMAGE_ACQUIRE_FENCES 1

struct FVulkanSwapChainRecreateInfo
{
    VkSwapchainKHR SwapChain;
    VkSurfaceKHR Surface;
};

class FVulkanSwapChain
{
public:
    FVulkanSwapChain(VkInstance InInstance, FVulkanDevice& InDevice, void* InWindowHandle, VkFormat& InOutPixelFormat, uint32_t Width, uint32_t Height, bool bIsFullScreen,
        uint32_t* InOutDesiredNumBackBuffers, std::vector<VkImage>& OutImages, int8_t InLockToVsync, FVulkanSwapChainRecreateInfo* RecreateInfo);
    void Destroy(FVulkanSwapChainRecreateInfo* RecreateInfo);

    // Has to be negative as we use this also on other callbacks as the acquired image index
    enum class EStatus
    {
        Healthy = 0,
        OutOfDate = -1,
        SurfaceLost = -2,
    };
    EStatus Present(FVulkanQueue* GfxQueue, FVulkanQueue* PresentQueue, VulkanRHI::FSemaphore* BackBufferRenderingDoneSemaphore);

    // TODO: Remove
    const VkSwapchainKHR& GetHandle() const { return SwapChain; }
    const VkFormat& GetFormat() const { return ImageFormat; }
    uint32_t GetWidth() const { return InternalWidth; }
    uint32_t GetHeight() const { return InternalHeight; }

protected:
    int32_t AcquireImageIndex(VulkanRHI::FSemaphore** OutSemaphore);
    friend class FVulkanViewport;

private:
    VkSwapchainKHR SwapChain;
    FVulkanDevice& Device;

    VkSurfaceKHR Surface;
    void* WindowsHandle;

    VkFormat ImageFormat = VK_FORMAT_UNDEFINED;
    int32_t CurrentImageIndex;
    int32_t SemaphoreIndex;
    uint32_t NumPresentCalls;
    uint32_t NumAcquireCalls;
    uint32_t InternalWidth = 0;
    uint32_t InternalHeight = 0;
    bool bInternalFullScreen = false;

    VkInstance Instance;
    std::vector<VulkanRHI::FSemaphore*> ImageAcquiredSemaphore;
#if VULKAN_USE_IMAGE_ACQUIRE_FENCES
    std::vector<VulkanRHI::FFence*> ImageAcquiredFences;
#endif
    int8_t LockToVsync; // TODO: Implement
    uint32_t PresentID = 0;
};
