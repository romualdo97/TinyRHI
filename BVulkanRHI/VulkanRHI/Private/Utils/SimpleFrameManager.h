#pragma once

#include "../VulkanDevice.h"
#include "../VulkanCommandBuffer.h"
#include "HostTimer.h"
#include "Logs.h"
#include <fstream>

#include "SimpleResource.h"
#include "SimpleDescriptorSetsManager.h"
#include "SimpleImage.h"
#include "../VulkanViewport.h"

struct FSimpleShader // NOLINT(cppcoreguidelines-special-member-functions)
{
    FSimpleShader(FVulkanDevice* InDevice, const char* InFileName)
        : Device(InDevice)
        , FileName(InFileName)
        , ShaderModule(VK_NULL_HANDLE)
    {
        FScopedTimer Timer{ __FUNCTION__, InFileName };

        constexpr uint64_t MaxFilePathSize = 256;
        char ShadersDir[MaxFilePathSize] = "Assets/Shaders/";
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

class FSimplePipeline // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
    FSimplePipeline(FVulkanDevice* InDevice, FSimpleDescriptorSetsManager* InDescriptorSetManager, VkFormat InFormat)
        : Device(InDevice)
        , Pipeline(VK_NULL_HANDLE)
        , PipelineLayout(VK_NULL_HANDLE)
        , RenderPass(VK_NULL_HANDLE)
    {
        FScopedTimer Timer{ __FUNCTION__, "Created Graphics Pipeline" };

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
            1,
            &FVertex::GetBindingDescription(),
            static_cast<uint32_t>(FVertex::GetAttributeDescriptions().size()),
            FVertex::GetAttributeDescriptions().data()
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
        VkPipelineViewportStateCreateInfo ViewportStateCreateInfo
        {
            VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
            nullptr,
            0,
            1, nullptr, // &Viewport, (Set dynamically as command)
            1, nullptr // &ScissorRect (Set dynamically as command)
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
            1, &InDescriptorSetManager->GetLayout(),
            0, nullptr
        };
        if (VulkanRHI::vkCreatePipelineLayout(Device->GetInstanceHandle(), &PipelineLayoutCreateInfo, nullptr, &PipelineLayout) != VK_SUCCESS)
        {
            RHI_LOG_ERROR("Failed to create pipeline layout\n")
            assert(false);
        }

        // Describe the render pass attachment

        VkAttachmentDescription ColorAttachmentDescription
        {
            0,
            InFormat,
            VK_SAMPLE_COUNT_1_BIT,
            VK_ATTACHMENT_LOAD_OP_CLEAR,
            VK_ATTACHMENT_STORE_OP_STORE,
            VK_ATTACHMENT_LOAD_OP_DONT_CARE,
            VK_ATTACHMENT_STORE_OP_DONT_CARE,
            VK_IMAGE_LAYOUT_UNDEFINED, // Is the layout the attachment image subresource will be in when a render pass instance begins.
            VK_IMAGE_LAYOUT_PRESENT_SRC_KHR //  Is the layout the attachment image subresource will be transitioned to when a render pass instance ends.
        };

        VkAttachmentReference AttachmentReference
        {
            0, // Is either an integer value identifying an attachment at the corresponding index in VkRenderPassCreateInfo::pAttachments, or VK_ATTACHMENT_UNUSED to signify that this attachment is not used.
            VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL // Value specifying the layout the attachment uses during the sub pass.
        };

        // Describe the sub pass https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkSubpassDescription.html

        VkSubpassDescription SubpassDescription
        {
            0,
            VK_PIPELINE_BIND_POINT_GRAPHICS, // Specify the bind point of a pipeline object to a command buffer
            0,
            nullptr,
            1,
            &AttachmentReference,
            nullptr,
            nullptr,
            0,
            nullptr
        };

        // Create the Render Pass
        VkRenderPassCreateInfo RenderPassCreateInfo
        {
            VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
            nullptr,
            0,
            1, &ColorAttachmentDescription,
            1, &SubpassDescription,
            0, nullptr
        };
        if (VulkanRHI::vkCreateRenderPass(Device->GetInstanceHandle(), &RenderPassCreateInfo, nullptr, &RenderPass) != VK_SUCCESS)
        {
            RHI_LOG_ERROR("Failed to create render pass\n")
            assert(false);
            return;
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
            RenderPass,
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
        const VkDevice DeviceHandle = Device->GetInstanceHandle();
        VulkanRHI::vkDestroyRenderPass(DeviceHandle, RenderPass, nullptr);
        VulkanRHI::vkDestroyPipelineLayout(DeviceHandle, PipelineLayout, nullptr);
        VulkanRHI::vkDestroyPipeline(DeviceHandle, Pipeline, nullptr);
    }

    VkPipeline GetHandle() const { return Pipeline; }
    VkRenderPass GetRenderPass() const { return RenderPass; }
    VkPipelineLayout GetLayout() const { return PipelineLayout; }

private:
    FVulkanDevice* Device;
    VkPipeline Pipeline;
    VkPipelineLayout PipelineLayout;
    VkRenderPass RenderPass;
};

/** Just an utility class to handle Acquire : Present experiments */
struct FSimpleFrameManager // NOLINT(cppcoreguidelines-special-member-functions)
{
    FSimpleFrameManager(FVulkanDevice* InDevice, void* WindowHandle, VkFormat InFormat, const char* InDebugName = nullptr)
        : Device(InDevice)
        , Viewport(new FVulkanViewport{ InDevice, WindowHandle, 640, 480, false, InFormat })
        , DescriptorSetsManager(new FSimpleDescriptorSetsManager{ InDevice })
        , Pipeline(new FSimplePipeline{ Device, DescriptorSetsManager, Viewport->GetSwapchainImageFormat() })
        , ModelViewProjectionBuffer(new FSimpleResource{ InDevice })
        , Image(nullptr)
        , Mesh(nullptr)
        , DebugName(InDebugName)
    {
        Mesh = new FSimpleMesh{ Device };
        Mesh->SetVertices(
            /*InVertices:*/ { 
                /*Vertex:*/{
                    /*Position:*/{ -0.5f, -0.5f },
                    /*Color:*/{ 1.0f, 0.0f, 0.0f },
                    /*TextureCoord:*/ { 0.0, 0.0 }
                },
                /*Vertex:*/{
                    /*Position:*/{ 0.5f, -0.5f },
                    /*Color:*/{ 0.0f, 1.0f, 1.0f },
                    /*TextureCoord:*/ { 1.0, 0.0 }
                },
                /*Vertex:*/{
                    /*Position:*/{ 0.5f, 0.5f },
                    /*Color:*/{ 0.0f, 1.0f, 1.0f },
                    /*TextureCoord:*/ { 1.0, 1.0 }
                },
                /*Vertex:*/{
                    /*Position:*/{ -0.5f, 0.5f },
                    /*Color:*/{ 0.0f, 0.0f, 1.0f },
                    /*TextureCoord:*/ { 0.0, 1.0 }
                }
            })
            .SetIndices({ /* Triangle0: */ 0, 1, 2, /*Triangle1:*/ 2, 3, 0 })
            .Create(); // TODO: Multi-thread support

        // Create the Model View Projection buffer
        ModelViewProjectionBuffer->SetDesiredAllocationSize(sizeof(FModelViewProjectionMatrices))
            .SetUsage(VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)
            .SetUsedByQueues({ Device->GetGraphicsQueue() })
            .SetDesiredMemoryProperties(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)
            .Create();

        ModelViewProjectionBuffer->PutData(FModelViewProjectionMatrices{});
        DescriptorSetsManager->UpdateUniformBufferDescriptor(ModelViewProjectionBuffer);

        Image = new FSimpleImage{ Device, "galaxy.jpg" };
        DescriptorSetsManager->UpdateCombinedImageSamplerDescriptor(Image);
    }

    ~FSimpleFrameManager()
    {
        delete Viewport;
        Viewport = nullptr;
        
        delete DescriptorSetsManager;
        DescriptorSetsManager = nullptr;

        delete ModelViewProjectionBuffer;
        ModelViewProjectionBuffer = nullptr;

        delete Image;
        Image = nullptr;
        
        delete Mesh;
        Mesh = nullptr;

        delete Pipeline;
        Pipeline = nullptr;
    }

    void TickFrame() const
    {
        FScopedTimer Timer{ __FUNCTION__, DebugName };
        
        VulkanRHI::FSemaphore* ImageAcquiredSemaphore;
        const VkFramebuffer FrameBuffer = Viewport->AcquireCurrentFrameBuffer(Pipeline->GetRenderPass(), ImageAcquiredSemaphore);
        if (FrameBuffer == VK_NULL_HANDLE)
        {
            RHI_LOG_ERROR("Filed to acquire swap chain image")
            return;
        }

        const FVulkanCommandBufferManager* CommandBufferManager = Device->GetCommandBufferManager();
        FVulkanCmdBuffer* ActiveCommandBuffer = CommandBufferManager->GetCommandBuffer();
        const VkCommandBuffer CommandBufferHandle = ActiveCommandBuffer->GetHandle();

        // Command execution waits for ImageAcquiredSemaphore to be signaled
        ActiveCommandBuffer->AddWaitSemaphore(VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, ImageAcquiredSemaphore);

        // Begin command recording
        CommandBufferManager->Init();

        // Begin render pass
        VkClearValue ClearColorValue{ VkClearColorValue{ { 0.0f, 0.65f, 1.0f  } } };
        const VkRenderPassBeginInfo RenderPassBeginInfo
        {
            VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
            nullptr,
            Pipeline->GetRenderPass(),
            FrameBuffer,
            VkRect2D
            {
                VkOffset2D{ 0, 0, },
                VkExtent2D{ Viewport->GetSizeX(), Viewport->GetSizeY() }
            },
            1, &ClearColorValue
        };
        VulkanRHI::vkCmdBeginRenderPass(CommandBufferHandle, &RenderPassBeginInfo, VK_SUBPASS_CONTENTS_INLINE);

        // Bind cmd buffer to the graphics pipeline
        VulkanRHI::vkCmdBindPipeline(CommandBufferHandle, VK_PIPELINE_BIND_POINT_GRAPHICS, Pipeline->GetHandle());

        // Bind DescriptorSets into the pipeline
        VulkanRHI::vkCmdBindDescriptorSets(CommandBufferHandle, VK_PIPELINE_BIND_POINT_GRAPHICS, Pipeline->GetLayout(), 0, 1, &DescriptorSetsManager->GetDescriptorSets(), 0, nullptr);

        // Set viewport dynamically
        const VkViewport VulkanViewport
        {
            0, 0,
            static_cast<float>(Viewport->GetSizeX()),
            static_cast<float>(Viewport->GetSizeY()),
            0, 1
        };
        VulkanRHI::vkCmdSetViewport(CommandBufferHandle, 0, 1, &VulkanViewport);

        // Set scissor dynamically        
        const VkRect2D ScissorRect
        {
            VkOffset2D{ 0, 0 },
            VkExtent2D{ Viewport->GetSizeX(), Viewport->GetSizeY() }
        };
        VulkanRHI::vkCmdSetScissor(CommandBufferHandle, 0, 1, &ScissorRect);

        // Bind vertex buffer
        constexpr VkDeviceSize Offset = 0;
        VulkanRHI::vkCmdBindVertexBuffers(CommandBufferHandle, 0, 1, &Mesh->GetBuffer(), &Offset);

        // Bind index buffer
        VulkanRHI::vkCmdBindIndexBuffer(CommandBufferHandle, Mesh->GetBuffer(), Mesh->GetVertexBufferSize(), VK_INDEX_TYPE_UINT16);

        // Draw a triangle!!!
        VulkanRHI::vkCmdDrawIndexed(CommandBufferHandle, 6, 1, 0, 0, 0);
        // VulkanRHI::vkCmdDraw(CommandBufferHandle, 3, 1, 0, 0);

        // End render pass
        VulkanRHI::vkCmdEndRenderPass(CommandBufferHandle);

        // End command recording and present the rendered frame
        Viewport->Present(ActiveCommandBuffer, Device->GetGraphicsQueue(), Device->GetPresentQueue(), false);
    }

    FVulkanDevice* Device;
    FVulkanViewport* Viewport;
    FSimpleDescriptorSetsManager* DescriptorSetsManager;
    FSimplePipeline* Pipeline;
    FSimpleResource* ModelViewProjectionBuffer;
    FSimpleImage* Image;
    FSimpleMesh* Mesh;
    const char* DebugName;
};
