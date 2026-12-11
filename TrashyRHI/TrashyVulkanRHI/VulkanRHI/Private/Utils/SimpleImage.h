#pragma once

#include "../VulkanDevice.h"

#include "Logs.h"
#include "SimpleResource.h"
#include "../VulkanCommandBuffer.h"

#define STB_IMAGE_IMPLEMENTATION
#include "ThirdParty/stb_image.h"

class FVulkanCmdBuffer;

struct FSimpleImage // NOLINT(cppcoreguidelines-special-member-functions)
{
    FSimpleImage(FVulkanDevice* InDevice, const char* InFileName)
        : Device(InDevice)
        , StagingBuffer(nullptr)
        , Image(nullptr)
        , ImageView(VK_NULL_HANDLE)
        , Sampler(VK_NULL_HANDLE)
    {
        // 1. Load the image into an staging buffer

        constexpr uint64_t MaxFilePathSize = 256;
        char ImagePath[MaxFilePathSize] = "Assets/Images/";
        if (strcat_s(ImagePath, MaxFilePathSize, InFileName) != 0)
        {
            RHI_LOG_ERROR("Failed to deduct file path for image %s", InFileName)
            assert(false);
        }

        int TexWidth, TexHeight, TexChannels;
        stbi_uc* Pixels = stbi_load(ImagePath, &TexWidth, &TexHeight, &TexChannels, STBI_rgb_alpha);
        const VkDeviceSize ImageSize = static_cast<VkDeviceSize>(TexWidth) * TexHeight * 4;
        if (!Pixels)
        {
            RHI_LOG_ERROR("Failed to load image %s", InFileName)
            assert(false);
        }

        StagingBuffer = new FSimpleResource{ Device };
        StagingBuffer->AsBuffer()
            .SetDesiredAllocationSize(ImageSize)
            .SetUsage(VK_BUFFER_USAGE_TRANSFER_SRC_BIT)
            .SetDesiredMemoryProperties(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)
            .SetUsedByQueues({ Device->GetTransferQueue() })
            .Create();

        StagingBuffer->PutData(Pixels, ImageSize);
        stbi_image_free(Pixels);

        // 2. Image resource in the GPU

        Image = new FSimpleResource{ Device };
        Image->AsImage()
            .SetImageSize(TexWidth, TexHeight)
            .SetImageFormat(VK_FORMAT_R8G8B8A8_SRGB)
            .SetImageUsage(VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT)
            .SetDesiredMemoryProperties(VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)
            .SetUsedByQueues({ Device->GetGraphicsQueue() })
            .Create();

        UploadImage();
        CreateSampler();
        CreateImageView();
    }

    ~FSimpleImage()
    {
        VulkanRHI::vkDestroySampler(Device->GetInstanceHandle(), Sampler, nullptr);

        VulkanRHI::vkDestroyImageView(Device->GetInstanceHandle(), ImageView, nullptr);

        delete StagingBuffer;
        StagingBuffer = nullptr;
        
        delete Image;
        Image = nullptr;
    }

    const VkImageView& GetImageView() const { return ImageView; }
    const VkSampler& GetSampler() const { return Sampler; }

private:
    void UploadImage()
    {
        // Move from CPU to GPU
        // =============================================================
        
        // Get the command buffer manager used for transfer operations
        const FVulkanCommandBufferManager* CmdBufferManager = Device->GetCommandBufferManager();

        // Begin recording
        const FVulkanCmdBuffer* CommandBuffer = CmdBufferManager->GetCommandBuffer();
        CmdBufferManager->Init();

        // Cmd: Transition image layout from undefined to transfer dst https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkImageSubresourceRange.html
        constexpr VkImageSubresourceRange ImageSubresourceRange
        {
            VK_IMAGE_ASPECT_COLOR_BIT,
            0, 1,
            0, 1
        };
        
        const VkImageMemoryBarrier BarrierFromUndefinedToTransferDst
        {
            VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
            nullptr,
            0,
            VK_ACCESS_TRANSFER_WRITE_BIT,
            VK_IMAGE_LAYOUT_UNDEFINED,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            VK_QUEUE_FAMILY_IGNORED,
            VK_QUEUE_FAMILY_IGNORED,
            Image->GetImage(),
            ImageSubresourceRange
        };
        VulkanRHI::vkCmdPipelineBarrier(
            CommandBuffer->GetHandle(),
            VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
            VK_PIPELINE_STAGE_TRANSFER_BIT,
            0,
            0, nullptr,
            0, nullptr,
            1, &BarrierFromUndefinedToTransferDst);

        // Cmd: Copy staging buffer into image https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkBufferImageCopy.html
        VkBufferImageCopy BufferImageCopy;
        BufferImageCopy.bufferOffset = 0;
        BufferImageCopy.bufferRowLength = BufferImageCopy.bufferImageHeight = 0; // bufferRowLength, bufferImageHeight, used for padding, 0 indicated tightly packed
        BufferImageCopy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        BufferImageCopy.imageSubresource.mipLevel = 0;
        BufferImageCopy.imageSubresource.baseArrayLayer = 0;
        BufferImageCopy.imageSubresource.layerCount = 1;
        BufferImageCopy.imageOffset = {0, 0, 0};
        BufferImageCopy.imageExtent = {
            Image->GetImageWidth(),
            Image->GetImageHeight(),
            1
        };

        VulkanRHI::vkCmdCopyBufferToImage(
            CommandBuffer->GetHandle(),
            StagingBuffer->GetBuffer(),
            Image->GetImage(),
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            1,
            &BufferImageCopy
        );

        // Cmd: Transition image layout from transfer dst to shader read https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkImageSubresourceRange.html
        const VkImageMemoryBarrier BarrierFromTransferDstToShaderRead
        {
            VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
            nullptr,
            VK_ACCESS_TRANSFER_WRITE_BIT,
            VK_ACCESS_SHADER_READ_BIT,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            VK_QUEUE_FAMILY_IGNORED,
            VK_QUEUE_FAMILY_IGNORED,
            Image->GetImage(),
            ImageSubresourceRange
        };
        VulkanRHI::vkCmdPipelineBarrier(
            CommandBuffer->GetHandle(),
            VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
            0,
            0, nullptr,
            0, nullptr,
            1, &BarrierFromTransferDstToShaderRead);

        // End recording and submit command buffer into queue
        CmdBufferManager->SubmitCommandBuffer();

        // Stall until transfer completed so it's safe to use the GPU buffer
        VulkanRHI::vkQueueWaitIdle(Device->GetGraphicsQueue()->GetHandle());
        CmdBufferManager->RefreshFenceStatus(nullptr);

        // Cleanup
        // =============================================================

        delete StagingBuffer;
        StagingBuffer = nullptr;
    }

    void CreateImageView()
    {
        constexpr VkImageSubresourceRange ImageSubresourceRange
        {
            VK_IMAGE_ASPECT_COLOR_BIT,
            0, 1,
            0, 1
        };

        const VkImageViewCreateInfo ImageViewCreateInfo
        {
            VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            nullptr,
            0,
            Image->GetImage(),
            VK_IMAGE_VIEW_TYPE_2D,
            VK_FORMAT_R8G8B8A8_SRGB,
            { VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY , VK_COMPONENT_SWIZZLE_IDENTITY  },
            ImageSubresourceRange
        };

        if (VulkanRHI::vkCreateImageView(Device->GetInstanceHandle(), &ImageViewCreateInfo, nullptr, &ImageView) != VK_SUCCESS)
        {
            RHI_LOG_ERROR("Failed to create image view")
            assert(false);
        }
    }

    void CreateSampler()
    {
        VkSamplerCreateInfo SamplerInfo;
        SamplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        SamplerInfo.pNext = nullptr;
        SamplerInfo.flags = 0;
        SamplerInfo.magFilter = VK_FILTER_LINEAR;
        SamplerInfo.minFilter = VK_FILTER_LINEAR;

        SamplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
        SamplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
        SamplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;

        SamplerInfo.anisotropyEnable = false;

        VkPhysicalDeviceProperties Properties{};
        VulkanRHI::vkGetPhysicalDeviceProperties(Device->GetPhysicalHandle(), &Properties);

        SamplerInfo.maxAnisotropy = 0;//Properties.limits.maxSamplerAnisotropy;

        SamplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK;
        SamplerInfo.unnormalizedCoordinates = VK_FALSE;
        SamplerInfo.compareEnable = VK_FALSE;
        SamplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;
        SamplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
        SamplerInfo.mipLodBias = 0.0f;
        SamplerInfo.minLod = 0.0f;
        SamplerInfo.maxLod = 0.0f;

        if (VulkanRHI::vkCreateSampler(Device->GetInstanceHandle(), &SamplerInfo, nullptr, &Sampler) != VK_SUCCESS)
        {
            RHI_LOG_ERROR("Failed to create sampler")
            assert(false);
        }
    }
    
private:
    FVulkanDevice* Device;
    FSimpleResource* StagingBuffer;
    FSimpleResource* Image;
    VkImageView ImageView;
    VkSampler Sampler;
};
