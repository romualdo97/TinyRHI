#pragma once

#include "../VulkanDevice.h"
#include "../VulkanCommandBuffer.h"
#include "HostTimer.h"
#include "Logs.h"
#include <fstream>

#include "../../../GenericPlatform/GenericWindow.h"

struct FSimpleShader // NOLINT(cppcoreguidelines-special-member-functions)
{
    FSimpleShader(FVulkanDevice* InDevice, const char* InFileName)
        : Device(InDevice)
        , FileName(InFileName)
        , ShaderModule(VK_NULL_HANDLE)
    {
        constexpr uint64_t MaxFilePathSize = 128;
        char ShadersDir[MaxFilePathSize] = "Shaders/";
        if (strcat_s(ShadersDir, MaxFilePathSize, InFileName) != 0)
        {
            RHI_LOG_ERROR("Failed to deduct file path for shader %s", InFileName)
            assert(false);
        }

        std::ifstream ShaderFile(ShadersDir, std::ios::ate | std::ios::binary);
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

    VkShaderModule GetShaderModule() const { return ShaderModule; }

private:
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

struct FSimplePipeline // NOLINT(cppcoreguidelines-special-member-functions)
{
    FSimplePipeline(FVulkanDevice* InDevice, const uint32_t ViewportWidth, const uint32_t ViewportHeight)
        : Device(InDevice)
        , Pipeline(VK_NULL_HANDLE)
        , PipelineLayout(VK_NULL_HANDLE)
    {
        // Define the vertex shader stage
        FSimpleShader VertexShader{ Device, "HelloVertex.spv" };
        VkPipelineShaderStageCreateInfo VertexShaderStage
        {
            VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            nullptr,
            0,
            VK_SHADER_STAGE_VERTEX_BIT,
            VertexShader.GetShaderModule(),
            "main",
            nullptr
        };

        // Define the fragment shader stage
        FSimpleShader FragmentShader{ Device, "HelloFragment.spv" };
        VkPipelineShaderStageCreateInfo FragmentShaderStage
       {
           VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
           nullptr,
           0,
           VK_SHADER_STAGE_FRAGMENT_BIT,
           FragmentShader.GetShaderModule(),
           "main",
           nullptr
       };

        VkPipelineShaderStageCreateInfo ShaderStages[2]{ VertexShaderStage, FragmentShaderStage };

        // Define the dynamic states
        std::vector<VkDynamicState> DynamicState { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
        VkPipelineDynamicStateCreateInfo DynamicStateStateCreateInfo
        {
            VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
            nullptr,
            0,
            static_cast<uint32_t>(DynamicState.size()),
            DynamicState.data()
        };

        // Create the vertex input description
        VkPipelineVertexInputStateCreateInfo VertexInputStateCreateInfo
        {
            VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
            nullptr,
            0,
            0, nullptr,
            0, nullptr
        };

        // Input assembly
        VkPipelineInputAssemblyStateCreateInfo InputAssemblyStateCreateInfo
        {
            VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
            nullptr,
            0,
            VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
            VK_FALSE
        };

        // Viewport
        VkViewport Viewport
        {
            0, 0,
            static_cast<float>(ViewportWidth),
            static_cast<float>(ViewportHeight),
            0, 1
        };

        VkRect2D ScissorRect
        {
            VkOffset2D{ 0, 0 },
            VkExtent2D{ ViewportWidth, ViewportHeight }
        };
        
        VkPipelineViewportStateCreateInfo ViewportStateCreateInfo
        {
            VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
            nullptr,
            0,
            1, nullptr, // &Viewport, (Set dynamically)
            1, nullptr // &ScissorRect (Set dynamically)
        };
        
        // Rasterizer
        VkPipelineRasterizationStateCreateInfo RasterizationStateCreateInfo
        {
            VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
            nullptr,
            0,
            VK_FALSE,
            VK_FALSE, // If rasterizerDiscardEnable is set to VK_TRUE, then geometry never passes through the rasterizer stage. This basically disables any output to the framebuffer.
            VK_POLYGON_MODE_FILL, // Using any mode other than fill requires enabling a GPU feature.
            VK_CULL_MODE_BACK_BIT,
            VK_FRONT_FACE_CLOCKWISE,
            VK_FALSE, 0, 0, 0,
            1.0f
        };

        // Multisampling (needs more study)
        VkPipelineMultisampleStateCreateInfo MultisampleStateCreateInfo
        {
            VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
            nullptr,
            0,
            VK_SAMPLE_COUNT_1_BIT,
            VK_FALSE,
            1.0f,
            nullptr,
            VK_FALSE,
            VK_FALSE
        };

        // Color blend
        VkPipelineColorBlendAttachmentState ColorBlendAttachment
        {
            VK_FALSE,
            VK_BLEND_FACTOR_ONE,
            VK_BLEND_FACTOR_ZERO,
            VK_BLEND_OP_ADD,
            VK_BLEND_FACTOR_ONE,
            VK_BLEND_FACTOR_ZERO,
            VK_BLEND_OP_ADD,
            VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT   
        };

        VkPipelineColorBlendStateCreateInfo ColorBlendStateCreateInfo
        {
            VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
            nullptr,
            0,
            VK_FALSE,
            VK_LOGIC_OP_COPY,
            1, &ColorBlendAttachment,
            { 0.0f, 0.0f, 0.0f, 0.0f  } // blendConstants is a pointer to an array of four values used as the R, G, B, and A components of the blend constant that are used in blending, depending on the blend factor.
        };

        // Pipeline layout
        VkPipelineLayoutCreateInfo PipelineLayoutCreateInfo
        {
            VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
            nullptr,
            0,
            0, nullptr,
            0, nullptr
        };
        if (VulkanRHI::vkCreatePipelineLayout(Device->GetInstanceHandle(), &PipelineLayoutCreateInfo, nullptr, &PipelineLayout) != VK_SUCCESS)
        {
            RHI_LOG_ERROR("Failed to create pipeline layout\n")
            assert(false);
        }

        VkGraphicsPipelineCreateInfo PipelineCreateInfo
        {
            VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
            nullptr,
            0,
            2, ShaderStages,
            &VertexInputStateCreateInfo,
            &InputAssemblyStateCreateInfo,
            nullptr,
            &ViewportStateCreateInfo,
            &RasterizationStateCreateInfo,
            &MultisampleStateCreateInfo,
            nullptr,
            &ColorBlendStateCreateInfo,
            &DynamicStateStateCreateInfo,
            PipelineLayout,
            VK_NULL_HANDLE,
            0,
            VK_NULL_HANDLE,
            0
        };
        if (VulkanRHI::vkCreateGraphicsPipelines(Device->GetInstanceHandle(), VK_NULL_HANDLE, 1, &PipelineCreateInfo, nullptr, &Pipeline) != VK_SUCCESS)
        {
            RHI_LOG_ERROR("Failed to create graphic pipeline\n")
        }
    }

    ~FSimplePipeline()
    {
        VulkanRHI::vkDestroyPipeline(Device->GetInstanceHandle(), Pipeline, nullptr);
        VulkanRHI::vkDestroyPipelineLayout(Device->GetInstanceHandle(), PipelineLayout, nullptr);
    }

    FVulkanDevice* Device;
    VkPipeline Pipeline;
    VkPipelineLayout PipelineLayout;
};

/** Just an utility class to handle Acquire : Present experiments */
struct FAcquirePresentPair // NOLINT(cppcoreguidelines-special-member-functions)
{
    FAcquirePresentPair(FVulkanDevice* InDevice, FVulkanSwapChain* InSwapChain, const char* InDebugName = nullptr)
        : Device(InDevice)
        , SwapChain(InSwapChain)
        , ImageAcquiredSemaphore(new VulkanRHI::FSemaphore{ *Device })
        , ImageRenderedSemaphore(new VulkanRHI::FSemaphore{ *Device })
        , AcquiredImageIndex(UINT32_MAX)
        , DebugName(InDebugName)
    {
        ImageAcquiredSemaphore->AddRef();
        ImageRenderedSemaphore->AddRef();
        FSimplePipeline HelloPipeline{ InDevice, SwapChain->GetWidth(), SwapChain->GetHeight() };
        FGenericApp::RequestExit();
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
            SwapChain->GetHandle(),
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
            1, &SwapChain->GetHandle(),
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
    FVulkanSwapChain* SwapChain;
    VulkanRHI::FSemaphore* ImageAcquiredSemaphore;
    VulkanRHI::FSemaphore* ImageRenderedSemaphore;
    uint32_t AcquiredImageIndex;
    const char* DebugName;
};
