#pragma once

#include "Logs.h"
#include "SimpleImage.h"
#include "../VulkanDevice.h"

struct FSimpleDescriptorSetsManager // NOLINT(cppcoreguidelines-special-member-functions)
{
    FSimpleDescriptorSetsManager(FVulkanDevice* InDevice)
        : Device(InDevice)
        , DescriptorSetLayout(VK_NULL_HANDLE)
        , DescriptorPool(VK_NULL_HANDLE)
        , DescriptorSets()
    {
        constexpr uint64_t NumDescriptorTypes = 2;

        constexpr VkDescriptorSetLayoutBinding Bindings[NumDescriptorTypes] =
        {
            // Descriptor Binding point/slot that will represent the MVP matrix
            VkDescriptorSetLayoutBinding
            {
                2,
                VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                1, 
                VK_SHADER_STAGE_VERTEX_BIT,
                nullptr
            },

            // Descriptor Binding point/slot that will represent an image and a sampler
            VkDescriptorSetLayoutBinding
            {
                4,
                VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                1,
                VK_SHADER_STAGE_FRAGMENT_BIT,
                nullptr
            }
        };

        // The layout of a DescriptorSet that contains a single Descriptor  
        const VkDescriptorSetLayoutCreateInfo DescriptorSetLayoutCreateInfo
        {
            VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
            nullptr,
            0,
            NumDescriptorTypes, Bindings
        };

        // Create the Layout object, used to tell the pipeline their accessible resources and to create the DescriptorSet itself
        if (VulkanRHI::vkCreateDescriptorSetLayout(Device->GetInstanceHandle(), &DescriptorSetLayoutCreateInfo, nullptr, &DescriptorSetLayout) != VK_SUCCESS)
        {
            RHI_LOG_ERROR("Failed to create descriptor set layout\n")
            assert(false);
        }


        // The amount of Descriptors that the pool below will be able to allocate for a given Descriptor type
        constexpr VkDescriptorPoolSize DescriptorPoolSizes[NumDescriptorTypes]
        {
            VkDescriptorPoolSize
            {
                VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                1
            },
            VkDescriptorPoolSize
            {
                VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                1
            }
        };

        // Memory pool for creating Descriptors and DescriptorSets https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkDescriptorPoolCreateInfo.html
        const VkDescriptorPoolCreateInfo DescriptorPoolCreateInfo
        {
            VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
            nullptr,
            0,
            1, // Max allocatable DescriptorSets
            2, DescriptorPoolSizes
        };

        if (VulkanRHI::vkCreateDescriptorPool(Device->GetInstanceHandle(), &DescriptorPoolCreateInfo, nullptr, &DescriptorPool) != VK_SUCCESS)
        {
            RHI_LOG_ERROR("Failed to create descriptor set pool\n")
            assert(false);
        }

        // Create the DescriptorSetS and their respective Descriptor objects
        const VkDescriptorSetAllocateInfo DescriptorSetAllocateInfo
        {
            VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
            nullptr,
            DescriptorPool,
            1, &DescriptorSetLayout
        };

        if (VulkanRHI::vkAllocateDescriptorSets(Device->GetInstanceHandle(), &DescriptorSetAllocateInfo, &DescriptorSets) != VK_SUCCESS)
        {
            RHI_LOG_ERROR("Failed to create descriptor set pool\n")
            assert(false);
        }
    }
    
    ~FSimpleDescriptorSetsManager()
    {
        VulkanRHI::vkDestroyDescriptorSetLayout(Device->GetInstanceHandle(), DescriptorSetLayout, nullptr);
        VulkanRHI::vkDestroyDescriptorPool(Device->GetInstanceHandle(), DescriptorPool, nullptr);
    }

    void UpdateUniformBufferDescriptor(const FSimpleResource* InSimpleResource) const
    {
        assert(InSimpleResource->IsBuffer());

        // https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkDescriptorBufferInfo.html
        const VkDescriptorBufferInfo DescriptorBufferInfo
        {
            InSimpleResource->GetBuffer(),
            0, // offset
            VK_WHOLE_SIZE // from offset to end of buffer
        };

        // https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkWriteDescriptorSet.html
        const VkWriteDescriptorSet WriteDescriptorSet
        {
            VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            nullptr,
            DescriptorSets,
            2, // dstBinding,
            0, // dstArrayElement
            1, // descriptorCount
            VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, // descriptorType
            nullptr, // pImageInfo
            &DescriptorBufferInfo, // pBufferView         
            nullptr // pBufferInfo
        };
        
        VulkanRHI::vkUpdateDescriptorSets(Device->GetInstanceHandle(), 1, &WriteDescriptorSet, 0, nullptr);
    }

    void UpdateCombinedImageSamplerDescriptor(const FSimpleImage* SimpleImage) const
    {
        // https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkDescriptorImageInfo.html
        const VkDescriptorImageInfo DescriptorImageInfo
        {
            SimpleImage->GetSampler(),
            SimpleImage->GetImageView(),
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
        };

        // https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkWriteDescriptorSet.html
        const VkWriteDescriptorSet WriteDescriptorSet
        {
            VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            nullptr,
            DescriptorSets,
            4, // dstBinding,
            0, // dstArrayElement
            1, // descriptorCount
            VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, // descriptorType
            &DescriptorImageInfo, // pImageInfo
            nullptr, // pBufferView         
            nullptr // pBufferInfo
        };

        VulkanRHI::vkUpdateDescriptorSets(Device->GetInstanceHandle(), 1, &WriteDescriptorSet, 0, nullptr);
    }

    // The layout of all DescriptorSets that will be visible to the pipeline (currently a single Layout, this could be an array in future)
    const VkDescriptorSetLayout& GetLayout() const { return DescriptorSetLayout; }

    // The actual DescriptorSets
    const VkDescriptorSet& GetDescriptorSets() const { return DescriptorSets; }

private:
    FVulkanDevice* Device;
    VkDescriptorSetLayout DescriptorSetLayout;
    VkDescriptorPool DescriptorPool;
    VkDescriptorSet DescriptorSets;
};
