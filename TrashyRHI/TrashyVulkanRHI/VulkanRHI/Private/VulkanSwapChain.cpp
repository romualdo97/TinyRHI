#include "VulkanSwapChain.h"
#include "VulkanDevice.h"
#include "VulkanQueue.h"
#include <iostream>
#include <cassert>

#include "Utils/Logs.h"

namespace
{
    /** Unreal handles this using CVars */
    bool GVulkanKeepSwapChain = true;
}

FVulkanSwapChain::FVulkanSwapChain(
    VkInstance InInstance,
    FVulkanDevice& InDevice,
    void* InWindowHandle,
    VkFormat& InOutPixelFormat,
    uint32_t Width,
    uint32_t Height,
    bool bIsFullScreen,
    uint32_t* InOutDesiredNumBackBuffers,
    std::vector<VkImage>& OutImages,
    int8_t InLockToVsync,
    FVulkanSwapChainRecreateInfo* RecreateInfo)
    : SwapChain(VK_NULL_HANDLE)
    , Device(InDevice)
    , Surface(VK_NULL_HANDLE)
    , WindowsHandle(InWindowHandle)
    , CurrentImageIndex(-1)
    , SemaphoreIndex(0)
    , NumPresentCalls(0)
    , NumAcquireCalls(0)
    , Instance(InInstance)
    , LockToVsync(InLockToVsync)
{
    if (RecreateInfo && RecreateInfo->SwapChain != VK_NULL_HANDLE)
    {
        // Skip surface re-creation
        assert(RecreateInfo->Surface != VK_NULL_HANDLE);
        Surface = RecreateInfo->Surface;
        RecreateInfo->Surface = VK_NULL_HANDLE;
    }
    else
    {
        // Let the platform create the surface
        FVulkanPlatform::CreateSurface(WindowsHandle, InInstance, &Surface);        
    }

    // There are basically three kinds of properties we need to check:
    // - Basic surface capabilities (min/max number of images in swap chain, min/max width and height of images)

    VkSurfaceCapabilitiesKHR SurfaceCapabilities;
    VulkanRHI::vkGetPhysicalDeviceSurfaceCapabilitiesKHR(Device.GetPhysicalHandle(), Surface, &SurfaceCapabilities);

    // - Surface formats (pixel format, color space)
    uint32_t SurfaceFormatsCount;
    VulkanRHI::vkGetPhysicalDeviceSurfaceFormatsKHR(Device.GetPhysicalHandle(), Surface, &SurfaceFormatsCount, nullptr);
    assert(SurfaceFormatsCount);

    std::vector<VkSurfaceFormatKHR> SurfaceFormats{ SurfaceFormatsCount };
    VulkanRHI::vkGetPhysicalDeviceSurfaceFormatsKHR(Device.GetPhysicalHandle(), Surface, &SurfaceFormatsCount, SurfaceFormats.data());

    // - Available presentation modes (Unreal does this step after checking FVulkanPlatform::SupportsQuerySurfaceProperties(), which returns true for all platforms)
    uint32_t PresentModeCount;
    VulkanRHI::vkGetPhysicalDeviceSurfacePresentModesKHR(Device.GetPhysicalHandle(), Surface, &PresentModeCount, nullptr);
    assert(PresentModeCount);

    std::vector<VkPresentModeKHR> PresentModes{PresentModeCount};
    VulkanRHI::vkGetPhysicalDeviceSurfacePresentModesKHR(Device.GetPhysicalHandle(), Surface, &PresentModeCount,
                                               PresentModes.data());
    // Select a queue for presentation (GfxQueue)
    InDevice.SetupPresentQueue(Surface);

    // Now select a format, we select first one, unreal allows selecting others using CVar r.HDR.Display.OutputDevice + other settings
    VkSurfaceFormatKHR RequestedFormat;
    bool bFoundPreferredFormat = false;
    for (const VkSurfaceFormatKHR& SurfaceFormat : SurfaceFormats)
    {
        if (SurfaceFormat.format == InOutPixelFormat)
        {
            RequestedFormat = SurfaceFormat;
            bFoundPreferredFormat = true;
        }
    }

    if (!bFoundPreferredFormat)
    {
        RequestedFormat = SurfaceFormats[0];        
    }

    // Select a present mode
    VkPresentModeKHR RequestedPresentMode = VK_PRESENT_MODE_FIFO_KHR; // This one is always defined as per spec
    for (const VkPresentModeKHR& PresentMode : PresentModes)
    {
        // Try selecting mailbox
        if (PresentMode == VK_PRESENT_MODE_MAILBOX_KHR)
        {
            RequestedPresentMode = VK_PRESENT_MODE_MAILBOX_KHR;
            break;
        }
    }

    // Simply sticking to this minimum means that we may sometimes have to wait on the driver
    // to complete internal operations before we can acquire another image to render to.
    // Therefore it is recommended to request at least one more image than the minimum:
    uint32_t RequestedNumBuffers = *InOutDesiredNumBackBuffers;
    assert(RequestedNumBuffers == 3); // TODO: Remove assert and investigate what happens at AcquireImageIndex, when DesiredNumBackBuffers < MinImageCount
    if ((SurfaceCapabilities.maxImageCount > 0) &&
        (RequestedNumBuffers > SurfaceCapabilities.maxImageCount))
    {
        RequestedNumBuffers = SurfaceCapabilities.maxImageCount;
    }

    const VkExtent2D RequestedExtent
    {
        SurfaceCapabilities.currentExtent.width == 0xFFFFFFFF ? Width : SurfaceCapabilities.currentExtent.width,
        SurfaceCapabilities.currentExtent.height == 0xFFFFFFFF ? Height : SurfaceCapabilities.currentExtent.height
    };

    VkImageUsageFlags RequestedImageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    // This one is always supported by Vulkan
    if (SurfaceCapabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT)
    {
        // In this example we define additional “transfer destination” usage which is required for image clear operation.
        RequestedImageUsage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    }
   
    const VkSwapchainCreateInfoKHR SwapChainCreateInfo
    {
        VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        nullptr,
        0,
        Surface,
        RequestedNumBuffers,
        RequestedFormat.format,
        RequestedFormat.colorSpace,
        RequestedExtent,
        // The imageArrayLayers specifies the amount of layers each image consists of. This is always 1 unless you are developing a stereoscopic 3D application.
        1,
        RequestedImageUsage,
        VK_SHARING_MODE_EXCLUSIVE,
        0,
        nullptr,
        // We can specify that a certain transform should be applied to images in the swap chain if it is supported (supportedTransforms in capabilities), like a 90 degree clockwise rotation or horizontal flip. To specify that you do not want any transformation, simply specify the current transformation.
        SurfaceCapabilities.currentTransform,
        // The compositeAlpha field specifies if the alpha channel should be used for blending with other windows in the window system
        VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        RequestedPresentMode,
        // If the clipped member is set to VK_TRUE then that means that we don't care about the color of pixels that are obscured, for example because another window is in front of them. Unless you really need to be able to read these pixels back and get predictable results, you'll get the best performance by enabling clipping.
        VK_TRUE,
        // That leaves one last field, oldSwapChain. With Vulkan it's possible that your swap chain becomes invalid or unoptimized while your application is running, for example because the window was resized. In that case the swap chain actually needs to be recreated from scratch and a reference to the old one must be specified in this field. This is a complex topic that we'll learn more about in a future chapter. For now we'll assume that we'll only ever create one swap chain.
         RecreateInfo && RecreateInfo->SwapChain != VK_NULL_HANDLE ?
             RecreateInfo->SwapChain :
            VK_NULL_HANDLE
    };

    const VkResult Result = FVulkanGenericPlatform::CreateSwapchainKHR(WindowsHandle, Device.GetPhysicalHandle(), Device.GetInstanceHandle(), &SwapChainCreateInfo, nullptr, &SwapChain);
    if (Result != VK_SUCCESS)
    {
        RHI_LOG_ERROR("Failed to create SwapChain\n")
        return;
    }

    if (RecreateInfo)
    {
        if (RecreateInfo->SwapChain != VK_NULL_HANDLE)
        {
            FVulkanPlatform::DestroySwapchainKHR(Device.GetInstanceHandle(), RecreateInfo->SwapChain, nullptr);
            RecreateInfo->SwapChain = VK_NULL_HANDLE;
        }

        if (RecreateInfo->Surface != VK_NULL_HANDLE)
        {
            VulkanRHI::vkDestroySurfaceKHR(Instance, RecreateInfo->Surface, nullptr);
            RecreateInfo->Surface = VK_NULL_HANDLE;
        }
    }

    InternalWidth = SwapChainCreateInfo.imageExtent.width;
    InternalHeight = SwapChainCreateInfo.imageExtent.height;
    bInternalFullScreen = bIsFullScreen;

    ImageFormat = InOutPixelFormat = SwapChainCreateInfo.imageFormat;

    uint32_t NumSwapChainImages;
    VulkanRHI::vkGetSwapchainImagesKHR(Device.GetInstanceHandle(), SwapChain, &NumSwapChainImages, nullptr);

    OutImages = std::vector<VkImage>{ NumSwapChainImages };
    VulkanRHI::vkGetSwapchainImagesKHR(Device.GetInstanceHandle(), SwapChain, &NumSwapChainImages, OutImages.data());

#if VULKAN_USE_IMAGE_ACQUIRE_FENCES
    // Create fences signaled
    VulkanRHI::FFenceManager& FenceManager = Device.GetFenceManager();
    for (uint32_t BufferIndex = 0; BufferIndex < NumSwapChainImages; ++BufferIndex)
    {
        ImageAcquiredFences.push_back(FenceManager.AllocateFence(true));
    }
#endif

    for (uint32_t BufferIndex = 0; BufferIndex < NumSwapChainImages; ++BufferIndex)
    {
        // Create semaphores
        ImageAcquiredSemaphore.push_back(new VulkanRHI::FSemaphore(Device));
        ImageAcquiredSemaphore[BufferIndex]->AddRef();
    }

    *InOutDesiredNumBackBuffers = NumSwapChainImages;

    PresentID = 0;
}

void FVulkanSwapChain::Destroy(FVulkanSwapChainRecreateInfo* RecreateInfo)
{
    // We could be responding to an OUT_OF_DATE event and the GPU might not be done with swapchain image, so wait for idle.
    // Alternatively could also check on the fence(s) for the image(s) from the swapchain but then timing out/waiting could become an issue.
    Device.WaitUntilIdle();

    const bool bRecreate = RecreateInfo && GVulkanKeepSwapChain;
    if (bRecreate)
    {
        // If re-creating and GVulkanKeepSwapChain, we skip swapchain and surface destruction and re-use when instancing FVulkanSwapChain 
        RecreateInfo->SwapChain = SwapChain;
        RecreateInfo->Surface = Surface;
    }
    else
    {
        FVulkanPlatform::DestroySwapchainKHR(Device.GetInstanceHandle(), SwapChain, nullptr);
    }

    SwapChain = VK_NULL_HANDLE;

#if VULKAN_USE_IMAGE_ACQUIRE_FENCES
    VulkanRHI::FFenceManager& FenceManager = Device.GetFenceManager();
    for (VulkanRHI::FFence* Fence : ImageAcquiredFences)
    {
        FenceManager.ReleaseFence(Fence);
    }
#endif

    for (VulkanRHI::FSemaphore* Semaphore : ImageAcquiredSemaphore)
    {
        Semaphore->Release();
    }

    if (!bRecreate)
    {
        VulkanRHI::vkDestroySurfaceKHR(Instance, Surface, nullptr);        
    }
    Surface = VK_NULL_HANDLE;
}

FVulkanSwapChain::EStatus FVulkanSwapChain::Present(
    FVulkanQueue* GfxQueue,
    FVulkanQueue* PresentQueue,
    VulkanRHI::FSemaphore* BackBufferRenderingDoneSemaphore)
{
    assert(CurrentImageIndex != -1);

    // Unreal comments this because now is possible to present from the Compute queue
    //ensure(GfxQueue == PresentQueue);
    if (GfxQueue != PresentQueue)
    {
        RHI_LOG_ERROR("Gfx and Present queues are different")
    }

    VkResult Results;
    VkPresentInfoKHR PresentInfo
    {
        VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        nullptr,
        0,
        nullptr,
        0,
        nullptr,
        nullptr,
        &Results
    };

    if (BackBufferRenderingDoneSemaphore)
    {
        const VkSemaphore Semaphore = BackBufferRenderingDoneSemaphore->GetHandle();
        PresentInfo.waitSemaphoreCount = 1;
        PresentInfo.pWaitSemaphores = &Semaphore;        
    }

    PresentInfo.swapchainCount = 1;
    PresentInfo.pSwapchains = &SwapChain;
    PresentInfo.pImageIndices = reinterpret_cast<uint32_t*>(&CurrentImageIndex);
    const bool bPlatformHandlesFramePacing = FVulkanPlatform::FramePace(Device, WindowsHandle, SwapChain, PresentID, PresentInfo);
    if (!bPlatformHandlesFramePacing)
    {
        // TODO: Implement a generic frame pacer, the idea is simple "if frame has finished rendering too quick, then sleep the thread"
        // Unreal does simple CPU pacer here that sleeps this thread if frame rendered too quickly
    }

    {
        // SCOPE_CYCLE_COUNTER(STAT_VulkanQueuePresent);

        VkResult PresentResult;
        {
            // Present might block, unreal calculates how many cycles
            // FRenderThreadIdleScope IdleScope(ERenderThreadIdleTypes::WaitingForGPUPresent);
            PresentResult = FVulkanPlatform::Present(PresentQueue->GetHandle(), PresentInfo);
        }

        CurrentImageIndex = -1;

        // Unreal allows simulating presenting errors
// #if !UE_BUILD_SHIPPING
//         PresentResult = SimulateErrors(PresentResult);
// #endif

        if (PresentResult == VK_ERROR_OUT_OF_DATE_KHR)
        {
            return EStatus::OutOfDate;
        }

        if (PresentResult == VK_ERROR_SURFACE_LOST_KHR)
        {
            return EStatus::SurfaceLost;
        }

        if (PresentResult != VK_SUCCESS && PresentResult != VK_SUBOPTIMAL_KHR)
        {
            RHI_LOG_ERROR("Failed to present")
            assert(false);
        }
    }

    ++NumPresentCalls;

    return EStatus::Healthy;
}

int32_t FVulkanSwapChain::AcquireImageIndex(VulkanRHI::FSemaphore** OutSemaphore)
{
    assert(CurrentImageIndex == -1);
    
    // Get the index of the next swapchain image we should render to.
    // We'll wait with an "infinite" timeout, the function will block until an image is ready.
    // The ImageAcquiredSemaphore[ImageAcquiredSemaphoreIndex] will get signaled when the image is ready (upon function return).
    uint32_t ImageIndex = 0;
    const int32_t PrevSemaphoreIndex = SemaphoreIndex;
    SemaphoreIndex = (SemaphoreIndex + 1) % static_cast<int32_t>(ImageAcquiredSemaphore.size());

    // If we have not called present for any of the swapchain images, it will cause a crash/hang
    assert(!(NumAcquireCalls == ImageAcquiredSemaphore.size() - 1 && NumPresentCalls == 0));

#if VULKAN_USE_IMAGE_ACQUIRE_FENCES
    VulkanRHI::FFenceManager& FenceManager = Device.GetFenceManager();
    FenceManager.ResetFence(ImageAcquiredFences[SemaphoreIndex]);
    const VkFence AcquiredFence = ImageAcquiredFences[SemaphoreIndex]->GetHandle();
#else
    const VkFence AcquiredFence = VK_NULL_HANDLE;
#endif

    VkResult Result;
    {
        /** Helper to mark scopes as idle time on the render or RHI threads. */
        // This is used to accumulate how many cycles the render thread was idle
        // SCOPE_CYCLE_COUNTER(STAT_VulkanAcquireBackBuffer);
        // FRenderThreadIdleScope IdleScope(ERenderThreadIdleTypes::WaitingForGPUPresent);

        Result = VulkanRHI::vkAcquireNextImageKHR(
            Device.GetInstanceHandle(),
            SwapChain,
            UINT64_MAX,
            ImageAcquiredSemaphore[SemaphoreIndex]->GetHandle(),
            AcquiredFence,
            &ImageIndex);

        // The following code is buggy as it uses same semaphore as the one used in the above acquire, this causes
        // validation layer to say VUID-vkAcquireNextImageKHR-semaphore-01286(ERROR / SPEC): msgNum: -370888023 - Validation Error: [ VUID-vkAcquireNextImageKHR-semaphore-01286 ] Object 0: handle = 0xead9370000000008, type = VK_OBJECT_TYPE_SEMAPHORE; | MessageID = 0xe9e4b2a9 | vkAcquireNextImageKHR():  Semaphore must not be currently signaled. The Vulkan spec states: If semaphore is not VK_NULL_HANDLE it must be unsignaled
        // File a ticket and create a PR
        // The swapchain may have more images than we have requested on creating it. Ignore all extra images
        // const uint64_t MaxImageIndex = ImageAcquiredSemaphore.size() - 1;
        // while (ImageIndex > MaxImageIndex && (Result == VK_SUCCESS || Result == VK_SUBOPTIMAL_KHR))
        // {
        //     Result = TrashyVulkanRHI::vkAcquireNextImageKHR(
        //         Device.GetInstanceHandle(),
        //         SwapChain,
        //         UINT64_MAX,
        //         ImageAcquiredSemaphore[SemaphoreIndex]->GetHandle(),
        //         AcquiredFence,
        //         &ImageIndex);
        // }
    }

    // Possible resize, not all vulkan drivers report this error
    if (Result == VK_ERROR_OUT_OF_DATE_KHR)
    {
        SemaphoreIndex = PrevSemaphoreIndex;
        return static_cast<int32_t>(EStatus::OutOfDate);
    }

    if (Result == VK_ERROR_SURFACE_LOST_KHR)
    {
        SemaphoreIndex = PrevSemaphoreIndex;
        return static_cast<int32_t>(EStatus::SurfaceLost);
    }

    ++NumAcquireCalls;
    *OutSemaphore = ImageAcquiredSemaphore[SemaphoreIndex];

    if (Result != VK_SUCCESS && Result != VK_SUBOPTIMAL_KHR)
    {
        RHI_LOG_ERROR("Failed to acquire image")
        assert(false);        
    }

    CurrentImageIndex = static_cast<int32_t>(ImageIndex);

#if VULKAN_USE_IMAGE_ACQUIRE_FENCES
    {
        // SCOPE_CYCLE_COUNTER(STAT_VulkanWaitSwapchain);
        const bool bResult = FenceManager.WaitForFence(ImageAcquiredFences[SemaphoreIndex], UINT64_MAX);
        if (!bResult)
        {
            RHI_LOG_ERROR("Failed to wait ImageAcquiredFence")
        }
    }
#endif

    return CurrentImageIndex;
}

void FVulkanDevice::SetupPresentQueue(VkSurfaceKHR Surface)
{
    if (PresentQueue)
    {
        return;
    }

    const auto SupportsPresent = [Surface](VkPhysicalDevice PhysicalDevice, const FVulkanQueue* Queue)
    {
        VkBool32 bSupportsPresent = VK_FALSE;
        const uint32_t FamilyIndex = Queue->GetFamilyIndex();
        VulkanRHI::vkGetPhysicalDeviceSurfaceSupportKHR(PhysicalDevice, FamilyIndex, Surface, &bSupportsPresent);
        if (bSupportsPresent)
        {
            RHI_LOG("Queue Family %d Supports Present\n", FamilyIndex)
        }
        return bSupportsPresent == VK_TRUE;
    };

    const bool bGfx = SupportsPresent(Gpu, GfxQueue);
    if (!bGfx)
    {
        RHI_LOG_ERROR("Cannot find a compatible Vulkan device that supports surface presentation.\n")
        assert(false);
        return;
    }

    // Romu: Unreal then checks if the compute queue can present, this is behind a CVar r.Vulkan.AllowPresentOnComputeQueue
    // which is false by default, the transfer queue is ignored

    // Presenting is done in the same Gfx queue, if Gfx queue doesn't allows presenting, then we crash the program,
    // this goes against what is said at online tutorials, where they warn that is possible for a present queue to be
    // independent from other queues families (as specs says this is possible)
    // - https://vulkan-tutorial.com/Drawing_a_triangle/Presentation/Window_surface
    // - https://www.intel.com/content/www/us/en/developer/articles/training/api-without-secrets-introduction-to-vulkan-part-2.html
    // Even though spec says that is possible for present-only queue families to exists, is not true in reality, and Unreal knows it,
    // this has been suggested for removal from specs, and considered by some experts as "weird"
    // - https://github.com/KhronosGroup/Vulkan-Docs/issues/1234
    // - https://www.reddit.com/r/vulkan/comments/us7wnw/graphics_and_present_operations_on_the_same_queue/
    // - https://stackoverflow.com/questions/61434615/in-vulkan-is-it-beneficial-for-the-graphics-queue-family-to-be-separate-from-th
    // Unreal is a confirmation of present-only queues to be uncommon, as they require Graphics and Presentation to be possible in the same queue,
    // otherwise app crashes.

    PresentQueue = GfxQueue;
}
