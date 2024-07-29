#pragma once

#include "../VulkanDevice.h"
#include "../VulkanCommandBuffer.h"
#include "HostTimer.h"
#include "Logs.h"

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

        RHI_LOG("AcquiredImageIndex: %d\n", AcquiredImageIndex);
        
        if (InNanoSecondsTimeout != UINT64_MAX && Result == VK_TIMEOUT)
        {
            RHI_LOG_ERROR("Has failed waiting %llu nano seconds\n", InNanoSecondsTimeout);
        }
    }

    void DoSubmit(const FVulkanCommandBufferManager* InCommandBufferManager) const
    {
        FScopedTimer Timer{ __FUNCTION__, DebugName };

        InCommandBufferManager->RefreshFenceStatus(nullptr);
        
        // Dummy command, only used to 'wait host' until `ImageAcquiredSemaphore` has been reset, by waiting on Command->Fence 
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
