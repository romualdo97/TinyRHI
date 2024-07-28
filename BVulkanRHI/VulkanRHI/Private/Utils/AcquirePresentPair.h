#pragma once

#include "../VulkanDevice.h"
#include "../VulkanCommandBuffer.h"
#include "HostTimer.h"

/** Just an utility class to handle Acquire : Present experiments */
struct FAcquirePresentPair // NOLINT(cppcoreguidelines-special-member-functions)
{
    FAcquirePresentPair(FVulkanDevice* InDevice, const VkSwapchainKHR InSwapChainHandle, const char* InDebugName = nullptr)
        : Device(InDevice)
        , ImageAcquiredSemaphore(new VulkanRHI::FSemaphore{ *Device })
        , ImageRenderedSemaphore(new VulkanRHI::FSemaphore{ *Device })
        , SwapChainHandle(InSwapChainHandle)
        , AcquiredImageIndex(UINT32_MAX)
        , DebugName(InDebugName)
    {
        ImageAcquiredSemaphore->AddRef();
        ImageRenderedSemaphore->AddRef();
    }

    ~FAcquirePresentPair()
    {
        ImageAcquiredSemaphore->Release();
        ImageRenderedSemaphore->Release();
    }

    void DoAcquire(uint64_t InNanoSecondsTimeout = UINT64_MAX)
    {
        FScopedTimer Timer{ __FUNCTION__, DebugName };
        
        const VkSemaphore SemaphoreHandle = ImageAcquiredSemaphore->GetHandle();
        const VkResult Result = VulkanRHI::vkAcquireNextImageKHR(
            Device->GetInstanceHandle(),
            SwapChainHandle,
            InNanoSecondsTimeout,
            SemaphoreHandle, // Signaled when an image is available
            VK_NULL_HANDLE, // Signaled when an image is available
            &AcquiredImageIndex);

        std::cout << "AcquiredImageIndex: " << AcquiredImageIndex << std::endl;
        
        if (InNanoSecondsTimeout != UINT64_MAX && Result == VK_TIMEOUT)
        {
            std::cerr << "Has failed waiting " << InNanoSecondsTimeout << " nano second" << std::endl;
        }
    }

    void DoSubmit(const FVulkanCommandBufferManager* InCommandBufferManager) const
    {
        FScopedTimer Timer{ __FUNCTION__, DebugName };

        InCommandBufferManager->RefreshFenceStatus(nullptr);

        // ALL THIS PARAGRAPH IS WRONG, SEE GOOGLE DOCS AND RE-WRITE
        
        // Dummy command, only used to 'wait and reset' the `ImageAcquiredSemaphore` before 'Present Commands' are executed,
        // needed because PresentKHR doesn't resets the passed semaphore (While QueueSubmit does it), 
        // this is based on the following experiment:
        
        // ---> Frame0
        // AcquireKHR(SignalSemaphore=ImageAcquiredSemaphore, SignalFence=ImageAcquiredFence)
        // PresentKHR(WaitSemaphore=ImageAcquiredSemaphore)
        // WaitAndReleaseFence(ImageAcquiredFence)

        // ---> Frame2
        // AcquireKHR(SignalSemaphore=ImageAcquiredSemaphore, SignalFence=ImageAcquiredFence)
        // Validation layer yells: Semaphore must not have any pending operations. The Vulkan spec states: If semaphore is not VK_NULL_HANDLE it must not have any uncompleted signal or wait operations pending (https://vulkan.lunarg.com/doc/view/1.3.283.0/windows/1.3-extensions/vkspec.html#VUID-vkAcquireNextImageKHR-semaphore-01779)
        // PresentKHR(WaitSemaphore=ImageAcquiredSemaphore)

        // Spec for vkQueuePresentKHR says https://registry.khronos.org/vulkan/specs/1.3-extensions/html/vkspec.html#vkQueuePresentKHR
        // The presentation command itself does not delay processing of subsequent commands on the queue.
        // However, presentation requests sent to a particular queue are always performed in order.
        // Exact presentation timing is controlled by the semantics of the presentation engine and native platform in use.

        // Also consider the not yet ratified device extension VK_EXT_swapchain_maintenance1
        // https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VK_EXT_swapchain_maintenance1.html
        // https://github.com/KhronosGroup/Vulkan-Docs/blob/main/proposals/VK_EXT_swapchain_maintenance1.adoc
        // which has the following Problem Statement:
        // It is not directly known when a semaphore used for presentation can be recycled.
        // With VK_KHR_swapchain, there is no way to provide feedback as to when a semaphore used for presentation
        // can be freed or recycled. The application would have to infer this information from when the fence
        // of the next call to vkAcquireNextImageKHR that returns the presented image’s index has been signaled.
        // This is needlessly complicated.

        // And for some reason the following also seems to fail:
        // ---> Frame0
        // AcquireKHR(SignalSemaphore=ImageAcquiredSemaphore, SignalFence=ImageAcquiredFence)
        // WaitAndReleaseFence(ImageAcquiredFence) // <<<<<<<<<<<<<< Host is blocked until image is acquired
        // PresentKHR(WaitSemaphore=ImageAcquiredSemaphore)

        // ---> Frame2
        // AcquireKHR(SignalSemaphore=ImageAcquiredSemaphore, SignalFence=ImageAcquiredFence)
        // Validation layer yells: Semaphore must not have any pending operations. The Vulkan spec states: If semaphore is not VK_NULL_HANDLE it must not have any uncompleted signal or wait operations pending (https://vulkan.lunarg.com/doc/view/1.3.283.0/windows/1.3-extensions/vkspec.html#VUID-vkAcquireNextImageKHR-semaphore-01779)
        // PresentKHR(WaitSemaphore=ImageAcquiredSemaphore)

        // So we can conclude that either my driver is buggy and it doesn't resets the awaited semaphore or
        // in general we can not expect PresentKHR to reset any awaited semaphore
        // for reference here is my spec:
        // NVIDIA GeForce RTX 3070
        // Driver Version: 555.99
        // Windows 10 Version 10.0.19045 Build 19045
        
        InCommandBufferManager->Init();
        
        InCommandBufferManager->GetCommandBuffer()->AddWaitSemaphore(VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, ImageAcquiredSemaphore);

        VkSemaphore SemaphoreHandle = ImageRenderedSemaphore->GetHandle();
        InCommandBufferManager->SubmitCommandBuffer(1, &SemaphoreHandle);
    }

    void DoPresent()
    {
        FScopedTimer Timer{ __FUNCTION__, DebugName };

        VkResult Results;
        const VkSemaphore SemaphoreHandle = ImageRenderedSemaphore->GetHandle();
        const VkPresentInfoKHR PresentInfo
        {
            VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
            nullptr,
            1, &SemaphoreHandle,
            1, &SwapChainHandle,
            &AcquiredImageIndex, &Results
        };
        VulkanRHI::vkQueuePresentKHR(Device->GetPresentQueue()->GetHandle(), &PresentInfo);
    }

    // void WaitImageAcquiredFence()
    // {
    //     FScopedTimer Timer{ __FUNCTION__, DebugName };
    //     Device->GetFenceManager().WaitAndReleaseFence(ImageAcquiredFence, UINT64_MAX);
    // }
    
    FVulkanDevice* Device;
    VulkanRHI::FSemaphore* ImageAcquiredSemaphore;
    VulkanRHI::FSemaphore* ImageRenderedSemaphore;
    VkSwapchainKHR SwapChainHandle;
    uint32_t AcquiredImageIndex;
    const char* DebugName;
};
