#pragma once
#include <cstdint>
#include <vector>
#include <vulkan_core.h>

#include "HostTimer.h"
#include "SimpleDescriptorSetsManager.h"
#include "SimpleResource.h"
#include "SimpleShader.h"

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
