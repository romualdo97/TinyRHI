#pragma once

#include "../VulkanDevice.h"
#include "../VulkanCommandBuffer.h"
#include "HostTimer.h"
#include "Logs.h"
#include <fstream>

struct FSimpleShader
{
    FSimpleShader(FVulkanDevice* InDevice, const char* InFileName)
        : Device(InDevice)
        , FileName(InFileName)
        , ShaderModule(VK_NULL_HANDLE)
    {
        std::ifstream ShaderFile(FileName, std::ios::ate | std::ios::binary);

        if (!ShaderFile.is_open())
        {
            RHI_LOG_ERROR("Failed to open shader file %s\n", FileName)
            assert(false);
        }

        // The advantage of starting to read at the end of the file is that we can use the read position to determine the size of the file and allocate a buffer:
        const auto FileSize = ShaderFile.tellg();
        BinaryCode = std::vector<char>(FileSize);

        // After that, we can seek back to the beginning of the file and read all of the bytes at once:
        ShaderFile.seekg(0);
        ShaderFile.read(BinaryCode.data(), FileSize);

        // And finally close the file and return the bytes:
        ShaderFile.close();

        // Create the shader module
        CreateShaderModule();
    }

    ~FSimpleShader()
    {
        VulkanRHI::vkDestroyShaderModule(Device->GetInstanceHandle(), ShaderModule, nullptr);
        ShaderModule = VK_NULL_HANDLE;
    }
    
    void CreateShaderModule()
    {
        // The one catch is that the size of the bytecode is specified in bytes, but the bytecode pointer is a uint32_t pointer rather
        // than a char pointer. Therefore we will need to cast the pointer with reinterpret_cast as shown below.
        // When you perform a cast like this, you also need to ensure that the data satisfies the alignment requirements
        // of uint32_t. Lucky for us, the data is stored in an std::vector where the default allocator already ensures
        // that the data satisfies the worst case alignment requirements.
        VkShaderModuleCreateInfo createInfo{};
        createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        createInfo.codeSize = BinaryCode.size();
        createInfo.pCode = reinterpret_cast<const uint32_t*>(BinaryCode.data());
        
        if (VulkanRHI::vkCreateShaderModule(Device->GetInstanceHandle(), &createInfo, nullptr, &ShaderModule) != VK_SUCCESS)
        {
            RHI_LOG_ERROR("Failed to create shader module %s", FileName)
            assert(false);
        }
    }
    
private:
    FVulkanDevice* Device;
    const char* FileName;
    std::vector<char> BinaryCode;
    VkShaderModule ShaderModule;
};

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
        FSimpleShader Shader{ Device, "Shaders/HelloVertex.spv" };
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

        RHI_LOG("AcquiredImageIndex: %d\n", AcquiredImageIndex)
        
        if (InNanoSecondsTimeout != UINT64_MAX && Result == VK_TIMEOUT)
        {
            RHI_LOG_ERROR("Has failed waiting %llu nano seconds\n", InNanoSecondsTimeout)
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
