// #pragma once
//
// #include "../VulkanDevice.h"
// #include "../VulkanCommandBuffer.h"
// #include "HostTimer.h"
// #include "Logs.h"
// #include <fstream>
//
// #include "../../../GenericPlatform/GenericWindow.h"
//
// struct FSimpleShader // NOLINT(cppcoreguidelines-special-member-functions)
// {
//     FSimpleShader(FVulkanDevice* InDevice, const char* InFileName)
//         : Device(InDevice)
//         , FileName(InFileName)
//         , ShaderModule(VK_NULL_HANDLE)
//     {
//         FScopedTimer Timer{ __FUNCTION__, InFileName };
//
//         constexpr uint64_t MaxFilePathSize = 128;
//         char ShadersDir[MaxFilePathSize] = "Shaders/";
//         if (strcat_s(ShadersDir, MaxFilePathSize, InFileName) != 0)
//         {
//             RHI_LOG_ERROR("Failed to deduct file path for shader %s", InFileName)
//             assert(false);
//         }
//
//         std::ifstream ShaderFile(ShadersDir, std::ios::ate | std::ios::binary);
//         if (!ShaderFile.is_open())
//         {
//             RHI_LOG_ERROR("Failed to open shader file %s\n", FileName)
//             assert(false);
//         }
//
//         // The advantage of starting to read at the end of the file is that we can use the read position to determine the size of the file and allocate a buffer:
//         const auto FileSize = ShaderFile.tellg();
//         BinaryCode = std::vector<char>(FileSize);
//
//         // After that, we can seek back to the beginning of the file and read all of the bytes at once:
//         ShaderFile.seekg(0);
//         ShaderFile.read(BinaryCode.data(), FileSize);
//
//         // And finally close the file and return the bytes:
//         ShaderFile.close();
//
//         // Create the shader module
//         CreateShaderModule();
//     }
//
//     ~FSimpleShader()
//     {
//         VulkanRHI::vkDestroyShaderModule(Device->GetInstanceHandle(), ShaderModule, nullptr);
//         ShaderModule = VK_NULL_HANDLE;
//     }
//
//     VkShaderModule GetShaderModule() const { return ShaderModule; }
//
// private:
//     void CreateShaderModule()
//     {
//         // The one catch is that the size of the bytecode is specified in bytes, but the bytecode pointer is a uint32_t pointer rather
//         // than a char pointer. Therefore we will need to cast the pointer with reinterpret_cast as shown below.
//         // When you perform a cast like this, you also need to ensure that the data satisfies the alignment requirements
//         // of uint32_t. Lucky for us, the data is stored in an std::vector where the default allocator already ensures
//         // that the data satisfies the worst case alignment requirements.
//         VkShaderModuleCreateInfo createInfo{};
//         createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
//         createInfo.codeSize = BinaryCode.size();
//         createInfo.pCode = reinterpret_cast<const uint32_t*>(BinaryCode.data());
//         
//         if (VulkanRHI::vkCreateShaderModule(Device->GetInstanceHandle(), &createInfo, nullptr, &ShaderModule) != VK_SUCCESS)
//         {
//             RHI_LOG_ERROR("Failed to create shader module %s", FileName)
//             assert(false);
//         }
//     }
//     
// private:
//     FVulkanDevice* Device;
//     const char* FileName;
//     std::vector<char> BinaryCode;
//     VkShaderModule ShaderModule;
// };
//
// class FSimplePipeline // NOLINT(cppcoreguidelines-special-member-functions)
// {
// public:
//     FSimplePipeline(FVulkanDevice* InDevice, VkFormat InFormat)
//         : Device(InDevice)
//         , Pipeline(VK_NULL_HANDLE)
//         , PipelineLayout(VK_NULL_HANDLE)
//         , RenderPass(VK_NULL_HANDLE)
//     {
//         FScopedTimer Timer{ __FUNCTION__, "Created Graphics Pipeline" };
//
//         // Define the vertex shader stage
//         FSimpleShader VertexShader{ Device, "HelloVertex.spv" };
//         VkPipelineShaderStageCreateInfo VertexShaderStage
//         {
//             VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
//             nullptr,
//             0,
//             VK_SHADER_STAGE_VERTEX_BIT,
//             VertexShader.GetShaderModule(),
//             "main",
//             nullptr
//         };
//
//         // Define the fragment shader stage
//         FSimpleShader FragmentShader{ Device, "HelloFragment.spv" };
//         VkPipelineShaderStageCreateInfo FragmentShaderStage
//        {
//            VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
//            nullptr,
//            0,
//            VK_SHADER_STAGE_FRAGMENT_BIT,
//            FragmentShader.GetShaderModule(),
//            "main",
//            nullptr
//        };
//
//         VkPipelineShaderStageCreateInfo ShaderStages[2]{ VertexShaderStage, FragmentShaderStage };
//
//         // Define the dynamic states
//         std::vector<VkDynamicState> DynamicState { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
//         VkPipelineDynamicStateCreateInfo DynamicStateStateCreateInfo
//         {
//             VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
//             nullptr,
//             0,
//             static_cast<uint32_t>(DynamicState.size()),
//             DynamicState.data()
//         };
//
//         // Create the vertex input description
//         VkPipelineVertexInputStateCreateInfo VertexInputStateCreateInfo
//         {
//             VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
//             nullptr,
//             0,
//             0, nullptr,
//             0, nullptr
//         };
//
//         // Input assembly
//         VkPipelineInputAssemblyStateCreateInfo InputAssemblyStateCreateInfo
//         {
//             VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
//             nullptr,
//             0,
//             VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
//             VK_FALSE
//         };
//
//         // Viewport
//         VkPipelineViewportStateCreateInfo ViewportStateCreateInfo
//         {
//             VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
//             nullptr,
//             0,
//             1, nullptr, // &Viewport, (Set dynamically as command)
//             1, nullptr // &ScissorRect (Set dynamically as command)
//         };
//         
//         // Rasterizer
//         VkPipelineRasterizationStateCreateInfo RasterizationStateCreateInfo
//         {
//             VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
//             nullptr,
//             0,
//             VK_FALSE,
//             VK_FALSE, // If rasterizerDiscardEnable is set to VK_TRUE, then geometry never passes through the rasterizer stage. This basically disables any output to the framebuffer.
//             VK_POLYGON_MODE_FILL, // Using any mode other than fill requires enabling a GPU feature.
//             VK_CULL_MODE_BACK_BIT,
//             VK_FRONT_FACE_CLOCKWISE,
//             VK_FALSE, 0, 0, 0,
//             1.0f
//         };
//
//         // Multisampling (needs more study)
//         VkPipelineMultisampleStateCreateInfo MultisampleStateCreateInfo
//         {
//             VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
//             nullptr,
//             0,
//             VK_SAMPLE_COUNT_1_BIT,
//             VK_FALSE,
//             1.0f,
//             nullptr,
//             VK_FALSE,
//             VK_FALSE
//         };
//
//         // Color blend
//         VkPipelineColorBlendAttachmentState ColorBlendAttachment
//         {
//             VK_FALSE,
//             VK_BLEND_FACTOR_ONE,
//             VK_BLEND_FACTOR_ZERO,
//             VK_BLEND_OP_ADD,
//             VK_BLEND_FACTOR_ONE,
//             VK_BLEND_FACTOR_ZERO,
//             VK_BLEND_OP_ADD,
//             VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT   
//         };
//
//         VkPipelineColorBlendStateCreateInfo ColorBlendStateCreateInfo
//         {
//             VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
//             nullptr,
//             0,
//             VK_FALSE,
//             VK_LOGIC_OP_COPY,
//             1, &ColorBlendAttachment,
//             { 0.0f, 0.0f, 0.0f, 0.0f  } // blendConstants is a pointer to an array of four values used as the R, G, B, and A components of the blend constant that are used in blending, depending on the blend factor.
//         };
//
//         // Pipeline layout
//         VkPipelineLayoutCreateInfo PipelineLayoutCreateInfo
//         {
//             VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
//             nullptr,
//             0,
//             0, nullptr,
//             0, nullptr
//         };
//         if (VulkanRHI::vkCreatePipelineLayout(Device->GetInstanceHandle(), &PipelineLayoutCreateInfo, nullptr, &PipelineLayout) != VK_SUCCESS)
//         {
//             RHI_LOG_ERROR("Failed to create pipeline layout\n")
//             assert(false);
//         }
//
//         // Describe the render pass attachment
//
//         VkAttachmentDescription ColorAttachmentDescription
//         {
//             0,
//             InFormat,
//             VK_SAMPLE_COUNT_1_BIT,
//             VK_ATTACHMENT_LOAD_OP_CLEAR,
//             VK_ATTACHMENT_STORE_OP_STORE,
//             VK_ATTACHMENT_LOAD_OP_DONT_CARE,
//             VK_ATTACHMENT_STORE_OP_DONT_CARE,
//             VK_IMAGE_LAYOUT_UNDEFINED, // Is the layout the attachment image subresource will be in when a render pass instance begins.
//             VK_IMAGE_LAYOUT_PRESENT_SRC_KHR //  Is the layout the attachment image subresource will be transitioned to when a render pass instance ends.
//         };
//
//         VkAttachmentReference AttachmentReference
//         {
//             0, // Is either an integer value identifying an attachment at the corresponding index in VkRenderPassCreateInfo::pAttachments, or VK_ATTACHMENT_UNUSED to signify that this attachment is not used.
//             VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL // Value specifying the layout the attachment uses during the sub pass.
//         };
//
//         // Describe the sub pass https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkSubpassDescription.html
//
//         VkSubpassDescription SubpassDescription
//         {
//             0,
//             VK_PIPELINE_BIND_POINT_GRAPHICS, // Specify the bind point of a pipeline object to a command buffer
//             0,
//             nullptr,
//             1,
//             &AttachmentReference,
//             nullptr,
//             nullptr,
//             0,
//             nullptr
//         };
//
//         // Create the Render Pass
//         VkRenderPassCreateInfo RenderPassCreateInfo
//         {
//             VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
//             nullptr,
//             0,
//             1, &ColorAttachmentDescription,
//             1, &SubpassDescription,
//             0, nullptr
//         };
//         if (VulkanRHI::vkCreateRenderPass(Device->GetInstanceHandle(), &RenderPassCreateInfo, nullptr, &RenderPass) != VK_SUCCESS)
//         {
//             RHI_LOG_ERROR("Failed to create render pass\n")
//             assert(false);
//             return;
//         }
//         
//         VkGraphicsPipelineCreateInfo PipelineCreateInfo
//         {
//             VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
//             nullptr,
//             0,
//             2, ShaderStages,
//             &VertexInputStateCreateInfo,
//             &InputAssemblyStateCreateInfo,
//             nullptr,
//             &ViewportStateCreateInfo,
//             &RasterizationStateCreateInfo,
//             &MultisampleStateCreateInfo,
//             nullptr,
//             &ColorBlendStateCreateInfo,
//             &DynamicStateStateCreateInfo,
//             PipelineLayout,
//             RenderPass,
//             0,
//             VK_NULL_HANDLE,
//             0
//         };
//         if (VulkanRHI::vkCreateGraphicsPipelines(Device->GetInstanceHandle(), VK_NULL_HANDLE, 1, &PipelineCreateInfo, nullptr, &Pipeline) != VK_SUCCESS)
//         {
//             RHI_LOG_ERROR("Failed to create graphic pipeline\n")
//         }
//     }
//
//     ~FSimplePipeline()
//     {
//         const VkDevice DeviceHandle = Device->GetInstanceHandle();
//         VulkanRHI::vkDestroyRenderPass(DeviceHandle, RenderPass, nullptr);
//         VulkanRHI::vkDestroyPipelineLayout(DeviceHandle, PipelineLayout, nullptr);
//         VulkanRHI::vkDestroyPipeline(DeviceHandle, Pipeline, nullptr);
//     }
//
//     VkPipeline GetHandle() const { return Pipeline; }
//     VkRenderPass GetRenderPass() const { return RenderPass; }
//
// private:
//     FVulkanDevice* Device;
//     VkPipeline Pipeline;
//     VkPipelineLayout PipelineLayout;
//     VkRenderPass RenderPass;
// };
//
// class FSimpleFrameBuffers // NOLINT(cppcoreguidelines-special-member-functions)
// {
// public:
//     FSimpleFrameBuffers(FVulkanDevice* InDevice, FVulkanSwapChain* InSwapChain, const std::vector<VkImage>& InImages, VkRenderPass InRenderPass)
//         : Device(InDevice)
//         , SwapChain(InSwapChain)
//     {
//         // FScopedTimer Timer{ __FUNCTION__, "Created Frame Buffer" };
//         //
//         // // Create image views
//         // for (const VkImage& Image : InImages)
//         // {
//         //     VkImageView ImageView = CreateImageView(Image);
//         //     ImageViews.push_back(ImageView);
//         //
//         //     VkFramebufferCreateInfo FrameBufferCreateInfo
//         //     {
//         //         VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
//         //         nullptr,
//         //         0,
//         //         InRenderPass,
//         //         1, &ImageView,
//         //         SwapChain->GetWidth(),
//         //         SwapChain->GetHeight(),
//         //         1
//         //     };
//         //
//         //     VkFramebuffer Framebuffer;
//         //     if (VulkanRHI::vkCreateFramebuffer(Device->GetInstanceHandle(), &FrameBufferCreateInfo, nullptr, &Framebuffer) != VK_SUCCESS)
//         //     {
//         //         RHI_LOG_ERROR("Failed to create framebuffer")
//         //         assert(false);
//         //         return;
//         //     }
//         //
//         //     FrameBuffers.push_back(Framebuffer);            
//         // }        
//     }
//
//     ~FSimpleFrameBuffers()
//     {
//         // for (uint64_t Index = 0; Index < FrameBuffers.size(); Index++)
//         // {
//         //     VulkanRHI::vkDestroyImageView(Device->GetInstanceHandle(), ImageViews[Index], nullptr);
//         //     VulkanRHI::vkDestroyFramebuffer(Device->GetInstanceHandle(), FrameBuffers[Index], nullptr);
//         // }
//     }
//
//     VkFramebuffer GetFrameBufferByAcquiredImageIndex(const uint32_t ImageIndex) const
//     {
//         return FrameBuffers[ImageIndex];
//     }
//     
// private:
//     VkImageView CreateImageView(const VkImage& Image) const
//     {
//         // constexpr VkImageSubresourceRange ImageSubresourceRange
//         // {
//         //     VK_IMAGE_ASPECT_COLOR_BIT,
//         //     0, 1,
//         //     0, 1
//         // };
//         //
//         // const VkImageViewCreateInfo ImageViewCreateInfo
//         // {
//         //     VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
//         //     nullptr,
//         //     0,
//         //     Image,
//         //     VK_IMAGE_VIEW_TYPE_2D,
//         //     SwapChain->GetFormat(),
//         //     { VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY , VK_COMPONENT_SWIZZLE_IDENTITY  },
//         //     ImageSubresourceRange
//         // };
//         //
//         // VkImageView ImageView;
//         // if (VulkanRHI::vkCreateImageView(Device->GetInstanceHandle(), &ImageViewCreateInfo, nullptr, &ImageView) != VK_SUCCESS)
//         // {
//         //     RHI_LOG_ERROR("Failed to create image view")
//         //     assert(false);
//         //     return VK_NULL_HANDLE;
//         // }
//         //
//         // return ImageView;
//     }
//     
// private:
//     FVulkanDevice* Device;
//     FVulkanSwapChain* SwapChain;
//     std::vector<VkImageView> ImageViews;
//     std::vector<VkFramebuffer> FrameBuffers;
// };
//
// /** Just an utility class to handle Acquire : Present experiments */
// struct FSimpleFrameManager // NOLINT(cppcoreguidelines-special-member-functions)
// {
//     FSimpleFrameManager(FVulkanDevice* InDevice, FVulkanSwapChain* InSwapChain, const std::vector<VkImage>& InImages, const char* InDebugName = nullptr)
//         : Device(InDevice)
//         , SwapChain(InSwapChain)
//         , ImageAcquiredSemaphore(new VulkanRHI::FSemaphore{ *Device })
//         , ImageRenderedSemaphore(new VulkanRHI::FSemaphore{ *Device })
//         , AcquiredImageIndex(UINT32_MAX)
//         , Pipeline(new FSimplePipeline{ Device, SwapChain->GetFormat() })
//         , FrameBuffers(new FSimpleFrameBuffers{ Device, SwapChain, InImages, Pipeline->GetRenderPass() })
//         , DebugName(InDebugName)
//     {
//         // Add a ref so we can re-use the semaphores
//         ImageAcquiredSemaphore->AddRef();
//         ImageRenderedSemaphore->AddRef();
//         // FGenericApp::RequestExit();
//     }
//
//     ~FSimpleFrameManager()
//     {
//         ImageAcquiredSemaphore->Release();
//         ImageRenderedSemaphore->Release();
//         delete FrameBuffers;
//         delete Pipeline;
//     }
//
//     void DoAcquire(uint64_t InNanoSecondsTimeout = UINT64_MAX)
//     {
//         FScopedTimer Timer{ __FUNCTION__, DebugName };
//         
//         const VkSemaphore SemaphoreHandle = ImageAcquiredSemaphore->GetHandle();
//         const VkResult Result = VulkanRHI::vkAcquireNextImageKHR(
//             Device->GetInstanceHandle(),
//             SwapChain->GetHandle(),
//             InNanoSecondsTimeout,
//             SemaphoreHandle, // Signaled when an image is available
//             VK_NULL_HANDLE, // Signaled when an image is available
//             &AcquiredImageIndex);
//
//         if (Result != VK_SUCCESS)
//         {
//             // FGenericApp::RequestExit();
//             AcquiredImageIndex = -1;
//             return;
//         }
//         
//         RHI_LOG("AcquiredImageIndex: %d\n", AcquiredImageIndex)
//         
//         if (InNanoSecondsTimeout != UINT64_MAX && Result == VK_TIMEOUT)
//         {
//             RHI_LOG_ERROR("Has failed waiting %llu nano seconds\n", InNanoSecondsTimeout)
//         }
//     }
//
//     void DoSubmit(const FVulkanCommandBufferManager* InCommandBufferManager) const
//     {
//         FScopedTimer Timer{ __FUNCTION__, DebugName };
//
//         if (AcquiredImageIndex == UINT32_MAX)
//         {
//             return;
//         }
//         
//         InCommandBufferManager->RefreshFenceStatus(nullptr);
//
//         // Begin command recording
//         InCommandBufferManager->Init();
//
//         // Command waits ImageAcquiredSemaphore to be signaled
//         InCommandBufferManager->GetCommandBuffer()->AddWaitSemaphore(VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, ImageAcquiredSemaphore);
//
//         // Get command buffer handle, this will be moved into FVulkanCommandBufferManager
//         const VkCommandBuffer CommandBufferHandle = InCommandBufferManager->GetCommandBuffer()->GetHandle();
//
//         // Begin render pass
//         VkClearValue ClearColorValue{ VkClearColorValue{ { 0.0f, 0.65f, 1.0f  } } };
//         const VkRenderPassBeginInfo RenderPassBeginInfo
//         {
//             VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
//             nullptr,
//             Pipeline->GetRenderPass(),
//             FrameBuffers->GetFrameBufferByAcquiredImageIndex(AcquiredImageIndex),
//             VkRect2D
//             {
//                 VkOffset2D{ 0, 0, },
//                 VkExtent2D{ SwapChain->GetWidth(), SwapChain->GetHeight() }
//             },
//             1, &ClearColorValue
//         };
//         VulkanRHI::vkCmdBeginRenderPass(CommandBufferHandle, &RenderPassBeginInfo, VK_SUBPASS_CONTENTS_INLINE);
//
//         // Bind cmd buffer to the graphics pipeline
//         VulkanRHI::vkCmdBindPipeline(CommandBufferHandle, VK_PIPELINE_BIND_POINT_GRAPHICS, Pipeline->GetHandle());
//
//         // Set viewport dynamically
//         const VkViewport Viewport
//         {
//             0, 0,
//             static_cast<float>(SwapChain->GetWidth()),
//             static_cast<float>(SwapChain->GetHeight()),
//             0, 1
//         };
//         VulkanRHI::vkCmdSetViewport(CommandBufferHandle, 0, 1, &Viewport);
//
//         // Set scissor dynamically        
//         const VkRect2D ScissorRect
//         {
//             VkOffset2D{ 0, 0 },
//             VkExtent2D{ SwapChain->GetWidth(), SwapChain->GetHeight() }
//         };
//         VulkanRHI::vkCmdSetScissor(CommandBufferHandle, 0, 1, &ScissorRect);
//         
//         // Draw a triangle!!!
//         VulkanRHI::vkCmdDraw(CommandBufferHandle, 3, 1, 0, 0);
//         
//         // End render pass
//         VulkanRHI::vkCmdEndRenderPass(CommandBufferHandle);
//         
//         // End command recording and submit to queue
//         VkSemaphore SemaphoreHandle = ImageRenderedSemaphore->GetHandle();
//         InCommandBufferManager->SubmitCommandBuffer(1, &SemaphoreHandle);
//     }
//
//     void DoPresent()
//     {
//         FScopedTimer Timer{ __FUNCTION__, DebugName };
//
//         if (AcquiredImageIndex == UINT32_MAX)
//         {
//             return;
//         }
//         
//         VkResult Results;
//         const VkSemaphore SemaphoreHandle = ImageRenderedSemaphore->GetHandle();
//         const VkPresentInfoKHR PresentInfo
//         {
//             VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
//             nullptr,
//             1, &SemaphoreHandle,
//             1, &SwapChain->GetHandle(),
//             &AcquiredImageIndex, &Results
//         };
//         VulkanRHI::vkQueuePresentKHR(Device->GetPresentQueue()->GetHandle(), &PresentInfo);
//     }
//
//     // void WaitImageAcquiredFence()
//     // {
//     //     FScopedTimer Timer{ __FUNCTION__, DebugName };
//     //     Device->GetFenceManager().WaitAndReleaseFence(ImageAcquiredFence, UINT64_MAX);
//     // }
//     
//     FVulkanDevice* Device;
//     FVulkanSwapChain* SwapChain;
//     VulkanRHI::FSemaphore* ImageAcquiredSemaphore;
//     VulkanRHI::FSemaphore* ImageRenderedSemaphore;
//     uint32_t AcquiredImageIndex;
//     FSimplePipeline* Pipeline;
//     FSimpleFrameBuffers* FrameBuffers;
//     const char* DebugName;
// };
