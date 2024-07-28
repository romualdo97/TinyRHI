#include "VulkanSwapChain.h"
#include "VulkanDevice.h"
#include "VulkanQueue.h"
#include <iostream>
#include <algorithm>
#include <cassert>

FVulkanSwapChain::FVulkanSwapChain(VkInstance InInstance, FVulkanDevice& InDevice, void* WindowHandle,
                                   uint32_t Width, uint32_t Height, std::vector<VkImage>& OutImages)
    : SwapChain(VK_NULL_HANDLE)
    , Device(InDevice)
    , Instance(InInstance)
    , Surface(VK_NULL_HANDLE)
{
    // Let the platform create the surface
    FVulkanPlatform::CreateSurface(WindowHandle, InInstance, &Surface);

    // There are basically three kinds of properties we need to check:
    // - Basic surface capabilities (min/max number of images in swap chain, min/max width and height of images)

    VkSurfaceCapabilitiesKHR SurfaceCapabilities;
    VulkanRHI::vkGetPhysicalDeviceSurfaceCapabilitiesKHR(Device.GetGpu(), Surface, &SurfaceCapabilities);
    
    // - Surface formats (pixel format, color space)
    uint32_t SurfaceFormatsCount;
    VulkanRHI::vkGetPhysicalDeviceSurfaceFormatsKHR(Device.GetGpu(), Surface, &SurfaceFormatsCount, nullptr);
    assert(SurfaceFormatsCount);
    
    std::vector<VkSurfaceFormatKHR> SurfaceFormats{ SurfaceFormatsCount };
    VulkanRHI::vkGetPhysicalDeviceSurfaceFormatsKHR(Device.GetGpu(), Surface, &SurfaceFormatsCount, SurfaceFormats.data());

    // - Available presentation modes (Unreal does this step after checking FVulkanPlatform::SupportsQuerySurfaceProperties(), which returns true for all platforms)
    uint32_t PresentModeCount;
    VulkanRHI::vkGetPhysicalDeviceSurfacePresentModesKHR(Device.GetGpu(),  Surface, &PresentModeCount, nullptr);
    assert(PresentModeCount);
    
    std::vector<VkPresentModeKHR> PresentModes{ PresentModeCount };
    VulkanRHI::vkGetPhysicalDeviceSurfacePresentModesKHR(Device.GetGpu(), Surface, &PresentModeCount, PresentModes.data());
    
    // Select a queue for presentation (GfxQueue)
    InDevice.SetupPresentQueue(Surface);

    // Now select a format, we select first one, unreal allows selecting others using CVar r.HDR.Display.OutputDevice + other settings
    const VkSurfaceFormatKHR RequestedFormat = SurfaceFormats[0];
    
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
    uint32_t RequestedNumBuffers = SurfaceCapabilities.minImageCount + 1;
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

    VkImageUsageFlags RequestedImageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT; // This one is always supported by Vulkan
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
        1, // The imageArrayLayers specifies the amount of layers each image consists of. This is always 1 unless you are developing a stereoscopic 3D application.
        RequestedImageUsage,
        VK_SHARING_MODE_EXCLUSIVE,
        0,
        nullptr,
        SurfaceCapabilities.currentTransform, // We can specify that a certain transform should be applied to images in the swap chain if it is supported (supportedTransforms in capabilities), like a 90 degree clockwise rotation or horizontal flip. To specify that you do not want any transformation, simply specify the current transformation.
        VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, // The compositeAlpha field specifies if the alpha channel should be used for blending with other windows in the window system
        RequestedPresentMode,
        VK_TRUE, // If the clipped member is set to VK_TRUE then that means that we don't care about the color of pixels that are obscured, for example because another window is in front of them. Unless you really need to be able to read these pixels back and get predictable results, you'll get the best performance by enabling clipping.
        VK_NULL_HANDLE // That leaves one last field, oldSwapChain. With Vulkan it's possible that your swap chain becomes invalid or unoptimized while your application is running, for example because the window was resized. In that case the swap chain actually needs to be recreated from scratch and a reference to the old one must be specified in this field. This is a complex topic that we'll learn more about in a future chapter. For now we'll assume that we'll only ever create one swap chain.
    };

    // Unreal does this call at FVulkanGenericPlatform::CreateSwapchainKHR, but let's ignore, they're passing extra unneeded args
    const VkResult Result = VulkanRHI::vkCreateSwapchainKHR(Device.GetInstanceHandle(), &SwapChainCreateInfo, nullptr, &SwapChain);
    if (Result != VK_SUCCESS)
    {
        std::cerr << "Failed to create SwapChain" << std::endl;
        return;
    }

    ImageFormat = SwapChainCreateInfo.imageFormat;
    InternalWidth = SwapChainCreateInfo.imageExtent.width; // FMath::Min(Width, SwapChainInfo.imageExtent.width);
    InternalHeight = SwapChainCreateInfo.imageExtent.height; // FMath::Min(Height, SwapChainInfo.imageExtent.height);

    uint32_t NumSwapChainImages;
    VulkanRHI::vkGetSwapchainImagesKHR(Device.GetInstanceHandle(), SwapChain, &NumSwapChainImages, nullptr);

    OutImages = std::vector<VkImage>{ NumSwapChainImages };
    VulkanRHI::vkGetSwapchainImagesKHR(Device.GetInstanceHandle(), SwapChain, &NumSwapChainImages, OutImages.data());
}

void FVulkanSwapChain::Destroy()
{
    // We could be responding to an OUT_OF_DATE event and the GPU might not be done with swapchain image, so wait for idle.
    // Alternatively could also check on the fence(s) for the image(s) from the swapchain but then timing out/waiting could become an issue.
    Device.WaitUntilIdle();

    VulkanRHI::vkDestroySwapchainKHR(Device.GetInstanceHandle(), SwapChain, nullptr); // Done in Unreal at FVulkanPlatform::DestroySwapchainKHR, ignore
    SwapChain = VK_NULL_HANDLE;
    
    VulkanRHI::vkDestroySurfaceKHR(Instance, Surface, nullptr);
    Surface = VK_NULL_HANDLE;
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
            std::cout << "Queue Family " << FamilyIndex << " Supports Present" << std::endl;
        }
        return bSupportsPresent == VK_TRUE;
    };

    const bool bGfx = SupportsPresent(Gpu, GfxQueue);
    if (!bGfx)
    {
        std::cerr << "Cannot find a compatible Vulkan device that supports surface presentation." << std::endl;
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