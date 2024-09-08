#pragma once

#include "../VulkanDevice.h"

#include <array>

struct FVertex
{
    float Position[2];
    float Color[3];

    static const VkVertexInputBindingDescription& GetBindingDescription()
    {
        static VkVertexInputBindingDescription BindingDescription
        {
            0,
            sizeof(FVertex),
            VK_VERTEX_INPUT_RATE_VERTEX
        };
        return BindingDescription;
    }

    static const std::array<VkVertexInputAttributeDescription, 2>& GetAttributeDescriptions()
    {        
        static std::array<VkVertexInputAttributeDescription, 2> AttributeDescriptions
        {
            // Position
            VkVertexInputAttributeDescription
            {
                0,
                0,
                VK_FORMAT_R32G32_SFLOAT,
                offsetof(FVertex, Position)
            },

            // Color
            VkVertexInputAttributeDescription
            {
                1,
                0,
                VK_FORMAT_R32G32B32_SFLOAT,
                offsetof(FVertex, Color)
            }
        };

        return AttributeDescriptions;
    }
};

struct FSimpleVertexBuffer // NOLINT(cppcoreguidelines-special-member-functions)
{
    FSimpleVertexBuffer(FVulkanDevice* InDevice, std::vector<FVertex>&& InVertices)
        : Device(InDevice)
        , Vertices(std::move(InVertices))
        , Buffer(VK_NULL_HANDLE)
        , BufferOffset(0)
        , MemoryRequirements()
        , DeviceMemory(VK_NULL_HANDLE)
    {
        const VkBufferCreateInfo BufferCreateInfo
        {
            VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            nullptr,
            0,
            GetRequestedAllocationSize(),
            VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
            VK_SHARING_MODE_EXCLUSIVE, 0, nullptr
        };

        if (VulkanRHI::vkCreateBuffer(Device->GetInstanceHandle(), &BufferCreateInfo, nullptr, &Buffer))
        {
            RHI_LOG_ERROR("[%hs] Failed to create Vertex Buffer", __FUNCTION__)
            return;
        }

        // Get the memory requirements for the not yet allocated buffer
        VulkanRHI::vkGetBufferMemoryRequirements(Device->GetInstanceHandle(), Buffer, &MemoryRequirements);

        // Allocate the buffer memory
        AllocateMemory();

        // Make memory available to the host memory domain, such that they can be made available to the device memory domain
        FlushVertices();
    }

    const VkBuffer& GetBuffer() const { return Buffer; }
    const VkDeviceSize& GetBufferOffset() const { return BufferOffset; }
    
    uint32_t TotalVertices() const { return static_cast<uint32_t>(Vertices.size()); }

    ~FSimpleVertexBuffer()
    {
        VulkanRHI::vkDestroyBuffer(Device->GetInstanceHandle(), Buffer, nullptr);
        VulkanRHI::vkFreeMemory(Device->GetInstanceHandle(), DeviceMemory, nullptr);
    }

private:

    VkDeviceSize GetRequestedAllocationSize() const
    {
        return sizeof(FVertex) * Vertices.size();
    }

    void AllocateMemory()
    {
        const VkMemoryAllocateInfo AllocateInfo
        {
            VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
            nullptr,
            MemoryRequirements.size,
            SelectMemoryTypeIndex(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)
        };

        if (VulkanRHI::vkAllocateMemory(Device->GetInstanceHandle(), &AllocateInfo, nullptr, &DeviceMemory) != VK_SUCCESS)
        {
            RHI_LOG_ERROR("[%hs] Failed to allocate buffer memory", __FUNCTION__)
            assert(false);
            return;
        }

        VulkanRHI::vkBindBufferMemory(Device->GetInstanceHandle(), Buffer, DeviceMemory, 0);
    }
    
    uint32_t SelectMemoryTypeIndex(const uint32_t DesiredMemoryProperties) const
    {
        // Query info about the available heaps of memory and the possible allocate-able types inside those heaps
        // https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkPhysicalDeviceMemoryProperties.html
        VkPhysicalDeviceMemoryProperties AvailablePhysicalMemoryProperties;
        VulkanRHI::vkGetPhysicalDeviceMemoryProperties(Device->GetPhysicalDevice(), &AvailablePhysicalMemoryProperties);

        // Select a memory type based on a set of desired properties
        // https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkMemoryPropertyFlagBits.html
        for (uint32_t Index = 0; Index < AvailablePhysicalMemoryProperties.memoryTypeCount; ++Index)
        {
            // MemoryRequirements.memoryTypeBits is a bitmask and contains one bit set for every supported memory type
            // for the resource. Bit i is set if and only if the memory type i in the VkPhysicalDeviceMemoryProperties
            // structure for the physical device is supported for the resource.
            if ((MemoryRequirements.memoryTypeBits & Index << 1) == 0)
            {
                continue;
            }
            
            if ((AvailablePhysicalMemoryProperties.memoryTypes[Index].propertyFlags & DesiredMemoryProperties) == DesiredMemoryProperties)
            {
                // Allocations using a particular memory type will consume resources from the heap
                // indicated by that memory type's heap index
                // https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkPhysicalDeviceMemoryProperties.html
                return Index;
            }
        }

        RHI_LOG_ERROR("[%hs] Failed to select a memory heap", __FUNCTION__);
        assert(false);
        return UINT32_MAX;
    }

    void FlushVertices() const
    {
        // The allocation size originally requested when the buffer was created (not the one returned by vkGetBufferMemoryRequirements)
        const VkDeviceSize RequestedAllocationSize = GetRequestedAllocationSize();

        // HostMemory is a pointer to a void* variable in which a host-accessible pointer to the beginning of the mapped range
        // is returned. This pointer minus offset must be aligned to at least VkPhysicalDeviceLimits::minMemoryMapAlignment
        void* HostMemory = nullptr;
        if (VulkanRHI::vkMapMemory(Device->GetInstanceHandle(), DeviceMemory, 0, RequestedAllocationSize, 0, &HostMemory) != VK_SUCCESS)
        {
            RHI_LOG_ERROR("[%hs] Error mapping GPU and CPU memory", __FUNCTION__)
            assert(false);
            return;
        }

        // Put the vertex data into the mapped memory
        // No need to call vkFlushMappedMemoryRanges because of VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, I assume that at some point before or during vKSubmit call
        // the implementation will guarantee that the data copied into HostMemory is available in the Main Memory (RAM), in other words available to the host memory domain
        // such that they can be made available to the device memory domain, does this means that we're writing to uncached memory?
        // https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkMemoryPropertyFlagBits.html
        // https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/vkFlushMappedMemoryRanges.html
        // https://stackoverflow.com/questions/45017121/are-host-cached-bit-and-host-coherent-bit-contradicting-each-other
        // -- Cached/coherent memory effectively means that the GPU can see the CPU's caches.
        // -- This often happens on architectures where the GPU and the CPU are sitting on
        // -- the same chip. The GPU is effectively just another core on the CPU's die, with
        // -- access to the CPU's core.
        // https://vulkan-tutorial.com/en/Vertex_buffers/Vertex_buffer_creation
        // https://registry.khronos.org/vulkan/specs/1.3-extensions/html/chap7.html#synchronization-submission-host-writes
        // -- Flushing memory ranges or using a coherent memory heap means that the driver will be
        // -- aware of our writes to the buffer, but it doesn't mean that they are actually visible on
        // -- the GPU yet. The transfer of data to the GPU is an operation that happens in the
        // -- background and the specification simply tells us that it is guaranteed to be complete as
        // -- of the next call to vkQueueSubmit.
        memcpy(HostMemory, Vertices.data(), RequestedAllocationSize);

        // Unmap the memory now
        VulkanRHI::vkUnmapMemory(Device->GetInstanceHandle(), DeviceMemory);
    }

private:

    FVulkanDevice* Device;
    std::vector<FVertex> Vertices;
    VkBuffer Buffer;
    VkDeviceSize BufferOffset;
    VkMemoryRequirements MemoryRequirements;
    VkDeviceMemory DeviceMemory;
};
