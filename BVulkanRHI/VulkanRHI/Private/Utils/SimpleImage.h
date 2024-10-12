#pragma once

#include "../VulkanDevice.h"

#define STB_IMAGE_IMPLEMENTATION
#include "Logs.h"
#include "SimpleBuffers.h"
#include "ThirdParty/stb_image.h"

struct FSimpleImage // NOLINT(cppcoreguidelines-special-member-functions)
{
    FSimpleImage(FVulkanDevice* InDevice, const char* InFileName)
        : Device(InDevice)
    {
        // 1. Load the image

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

        FSimpleResource ImageStagingBuffer{ Device };
        ImageStagingBuffer.AsBuffer()
            .SetDesiredAllocationSize(ImageSize)
            .SetUsage(VK_BUFFER_USAGE_TRANSFER_SRC_BIT)
            .SetDesiredMemoryProperties(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)
            .SetUsedByQueues({ Device->GetTransferQueue() })
            .Create();

        ImageStagingBuffer.PutData(Pixels, ImageSize);

        // 2. Unload image once in staging buffer
        stbi_image_free(Pixels);

        FSimpleResource Image{ Device };
        Image.AsImage()
            .SetImageSize(TexWidth, TexHeight)
            .SetImageFormat(VK_FORMAT_R8G8B8A8_SRGB)
            .SetImageUsage(VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT)
            .SetDesiredMemoryProperties(VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)
            .SetUsedByQueues({ Device->GetGraphicsQueue() })
            .Create();
    }

    ~FSimpleImage()
    {
        
    }
    
private:

    FVulkanDevice* Device;
};