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
        constexpr uint64_t NumDescriptorTypes = 3;
        constexpr uint64_t MaxDynamicTransforms = 16;

        constexpr VkDescriptorSetLayoutBinding Bindings[NumDescriptorTypes]
        {
            // Descriptor Binding point/slot that will represent the MVP matrix
            VkDescriptorSetLayoutBinding
            {
                2, // binding 2 because I can and feel powerful
                VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                1, 
                VK_SHADER_STAGE_VERTEX_BIT,
                nullptr
            },

            // Descriptor Binding point/slot that will represent an image and a sampler
            VkDescriptorSetLayoutBinding
            {
                4, // binding 4 because seems like a good random number
                VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                1,
                VK_SHADER_STAGE_FRAGMENT_BIT,
                nullptr
            },

            // Descriptor Binding point/slot that will represent an array of transformations matrices
            VkDescriptorSetLayoutBinding
            {
                8, // binding 8 because with little power it comes little responsibility
                VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
                // This binding will have the flag VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT, which means
                // that the following descriptor count represents an upper-bound limit on the size of the binding
                MaxDynamicTransforms,
                VK_SHADER_STAGE_VERTEX_BIT,
                nullptr
            }
        };

        // https://registry.khronos.org/vulkan/specs/latest/man/html/VkDescriptorSetLayoutBindingFlagsCreateInfoEXT.html
        // If the pNext chain of a VkDescriptorSetLayoutCreateInfo structure includes a
        // VkDescriptorSetLayoutBindingFlagsCreateInfo structure, then that structure
        // includes an array of flags, one for each descriptor set layout binding.
        VkDescriptorBindingFlagsEXT BindingFlags[NumDescriptorTypes]
        {
            0,
            0,
            // https://registry.khronos.org/vulkan/specs/latest/man/html/VkDescriptorBindingFlagBits.html
            VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT |
            VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT |
            VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT 
        };

        VkDescriptorSetLayoutBindingFlagsCreateInfoEXT BindingFlagsCreateInfo
        {
            VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO_EXT,
            nullptr,
            NumDescriptorTypes, // BindingCount
            BindingFlags
        };

        // The layout of a DescriptorSet that contains a single Descriptor  
        const VkDescriptorSetLayoutCreateInfo DescriptorSetLayoutCreateInfo
        {
            VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
            &BindingFlagsCreateInfo,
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
                1 + MaxDynamicTransforms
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

        // If the pNext chain of a VkDescriptorSetAllocateInfo structure includes a VkDescriptorSetVariableDescriptorCountAllocateInfo
        // structure, then that structure includes an array of descriptor counts for variable-sized descriptor bindings,
        // one for each descriptor set being allocated (Remember that only the last binding of a set can be variable-sized
        // and the actual size is set at allocation-time which is here).
        uint32_t ActualBindingSize = 2;
        VkDescriptorSetVariableDescriptorCountAllocateInfo VariableDescriptorCountAllocateInfo
        {
            VK_STRUCTURE_TYPE_DESCRIPTOR_SET_VARIABLE_DESCRIPTOR_COUNT_ALLOCATE_INFO,
        nullptr,
            1, // Only 1 set
            &ActualBindingSize // The variable-sized binding '8' which can have up to MaxDynamicTransforms elements, is going to have ActualBindingSize elements
        };

        // Create the DescriptorSetS and their respective Descriptor objects
        const VkDescriptorSetAllocateInfo DescriptorSetAllocateInfo
        {
            VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
            &VariableDescriptorCountAllocateInfo,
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

    void UpdateBindingForBackgroundMVP(const FSimpleResource* InSimpleResource) const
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

    void UpdateBindingForBackgroundImage(const FSimpleImage* SimpleImage) const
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

    template<class TransformType, size_t N>
    void UpdateBindingForInstanceTransforms(const FSimpleResource* AllTransforms) const
    {
        assert(AllTransforms->IsBuffer());

        VkDescriptorBufferInfo BufferInfos[N];
        for (size_t Index = 0; Index < N; ++Index)
        {
            // https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkDescriptorBufferInfo.html
            constexpr VkDeviceSize SizeOfTransform = sizeof(TransformType);
            BufferInfos[Index] = VkDescriptorBufferInfo
            {
                AllTransforms->GetBuffer(),
                SizeOfTransform * Index, // offset
                SizeOfTransform // from offset to SizeOfTransform
            };
        }

        // https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkWriteDescriptorSet.html
        const VkWriteDescriptorSet WriteDescriptorSet
        {
            VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            nullptr,
            DescriptorSets,
            8, // dstBinding,
            0, // dstArrayElement
            N, // descriptorCount,
            VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, // descriptorType
            nullptr, // pImageInfo
            BufferInfos, // pBufferInfo         
            nullptr // pBufferInfo
        };
        
        VulkanRHI::vkUpdateDescriptorSets(
            Device->GetInstanceHandle(),
            1, &WriteDescriptorSet, // pDescriptorWrites
            0, nullptr); // pDescriptorCopies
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
