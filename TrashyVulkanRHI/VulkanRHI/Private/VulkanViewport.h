#pragma once

#include "VulkanMemory.h"
#include "Utils/HostTimer.h"

class FSimpleViewportFrameBuffers;
class FVulkanQueue;
class FVulkanCmdBuffer;
class FVulkanSwapChain;
struct FVulkanSwapChainRecreateInfo;

/**
 * Manages swap chain, its images and re-creation (e.g. when windows resizes) 
 */
class FVulkanViewport : public VulkanRHI::FDeviceChild // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
    enum { NUM_BUFFERS = 3 }; // Num of swap chain images

    FVulkanViewport(FVulkanDevice* InDevice, void* InWindowHandle, uint32_t InSizeX, uint32_t InSizeY, bool bInIsFullscreen, VkFormat InPreferredPixelFormat);
    ~FVulkanViewport();

    bool Present(FVulkanCmdBuffer* CmdBuffer, FVulkanQueue* Queue, FVulkanQueue* PresentQueue, bool bLockToVsync);

    // FIntPoint GetSizeXY() const // Unreal does
    uint32_t GetSizeX() const { return SizeX; }
    uint32_t GetSizeY() const { return SizeY; }
    VkFormat GetSwapchainImageFormat() const { return PixelFormat; }

    // Start of Simple frame buffer experiment
public:
    VkFramebuffer AcquireCurrentFrameBuffer(VkRenderPass InRenderPass, VulkanRHI::FSemaphore*& OutAcquireImageSemaphore);
    friend class FSimpleViewportFrameBuffers;
private:
    FSimpleViewportFrameBuffers* FrameBuffers;
    // End of simple frame buffer experiment
    
protected:
    void CreateSwapchain(FVulkanSwapChainRecreateInfo* RecreateInfo);
    void DestroySwapchain(FVulkanSwapChainRecreateInfo* RecreateInfo);
    bool TryAcquiringImageIndex();

    void RecreateSwapchain(void* NewNativeWindow);
    void Resize(uint32_t InSizeX, uint32_t InSizeY, bool bInIsFullscreen, VkFormat InPreferredPixelFormat);

    bool SupportsStandardSwapchain() const;

private:
    uint32_t SizeX;
    uint32_t SizeY;
    bool bIsFullscreen;
    VkFormat PixelFormat; // Unreal has their own enumeration of formats at EPixelFormat, ignoring now as we only support Vulkan
    int32_t AcquiredImageIndex;
    FVulkanSwapChain* SwapChain;
    void* WindowHandle;
    uint32_t PresentCount;
    bool bRenderOffscreen;
    int8_t LockToVsync; // TODO: Implement

    // A weak pointer, not owned by this class (Unreal doesn't uses smart pointers, is it because of optimization and high performance constraints?)
    VulkanRHI::FSemaphore* AcquiredSemaphore;

    // NUM_BUFFERS don't have to match exactly as the driver can require a minimum number larger than NUM_BUFFERS. Provide some slack
    // TArray<VkImage, TInlineAllocator<NUM_BUFFERS*2>> BackBufferImages;

    std::vector<VkImage> BackBufferImages;
    std::vector<VkImageView> TextureViews;
    std::vector<VulkanRHI::FSemaphore*> RenderingDoneSemaphores;

    friend class FVulkanDynamicRHI;
};
