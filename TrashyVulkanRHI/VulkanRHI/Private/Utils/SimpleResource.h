#pragma once

#include <array>
#include "../VulkanDevice.h"

struct FVertex
{
    float Position[2];
    float Color[3];
    float TextureCoord[2];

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

    static const std::array<VkVertexInputAttributeDescription, 3>& GetAttributeDescriptions()
    {        
        static std::array<VkVertexInputAttributeDescription, 3> AttributeDescriptions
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
            },

            // Texture Coord
            VkVertexInputAttributeDescription
            {
                2,
                0,
                VK_FORMAT_R32G32_SFLOAT,
                offsetof(FVertex, TextureCoord)
            }
        };

        return AttributeDescriptions;
    }
};

// In Vulkan, matrices are stored in column-major order by default, meaning the elements of each column are stored consecutively in memory, 
struct FSimpleMatrix
{
    FSimpleMatrix& SetPosition2D(const float X, const float Y)
    {
        Data[4 * 3 + 0] = X; // 4-th column, component x
        Data[4 * 3 + 1] = Y; // 4-th column, component y
        return *this;
    }

    FSimpleMatrix& SetScale2D(const float X, const float Y)
    {
        Data[4 * 0 + 0] = X; // 1-st column, component x
        Data[4 * 1 + 1] = Y; // 2-nd column, component y
        return *this;
    }

    float Data[16]
    {
        1, 0, 0, 0, // Column 1
        0, 1, 0, 0, // Column 2
        0, 0, 1, 0, // Column 3
        0, 0, 0, 1  // Column 4
    };
};

struct FSimpleResource // NOLINT(cppcoreguidelines-special-member-functions)
{
    FSimpleResource(FVulkanDevice* InDevice)
        : Device(InDevice)
        , Buffer(VK_NULL_HANDLE)
        , Image(VK_NULL_HANDLE)
        , DeviceMemory(VK_NULL_HANDLE)
        , HostMappedMemory(nullptr)
    {}

    FSimpleResource& AsBuffer()
    {
        BuildParams.bIsImage = false;
        return *this;
    }

    FSimpleResource& SetDesiredAllocationSize(VkDeviceSize InSize)
    {
        BuildParams.DesiredAllocationSize = InSize;
        return *this;
    }

    FSimpleResource& SetUsage(VkBufferUsageFlags InUsage)
    {
        BuildParams.BufferUsage = InUsage;
        return *this;
    }

    FSimpleResource& SetUsedByQueues(std::initializer_list<FVulkanQueue*> InQueues)
    {
        BuildParams.UsedByQueues = InQueues;
        return *this;
    }

    FSimpleResource& SetDesiredMemoryProperties(VkMemoryPropertyFlags InProperties)
    {
        BuildParams.DesiredMemoryProperties = InProperties;
        return *this;
    }

    FSimpleResource& AsImage()
    {
        BuildParams.bIsImage = true;
        return *this;
    }

    FSimpleResource& SetImageSize(uint32_t InWidth, uint32_t InHeight)
    {
        constexpr uint32_t Depth = 1;
        BuildParams.ImageExtent = VkExtent3D
        {
            InWidth,
            InHeight,
            Depth
        };
        return *this;
    }

    FSimpleResource& SetImageUsage(VkImageUsageFlags InImageUsage)
    {
        BuildParams.ImageUsage = InImageUsage;
        return *this;
    }

    FSimpleResource& SetImageFormat(VkFormat InFormat)
    {
        BuildParams.ImageFormat = InFormat;
        return *this;
    }

    FSimpleResource& SetImageTiling(VkImageTiling InTiling)
    {
        BuildParams.ImageTiling = InTiling;
        return *this;
    }

    FSimpleResource& SetImageInitialLayout(VkImageLayout InInitialLayout)
    {
        BuildParams.ImageInitialLayout = InInitialLayout;
        return *this;
    }

    void Create()
    {
        if (BuildParams.bIsImage)
        {
            CreateImage();
        }
        else
        {
            CreateBuffer();            
        }

        AllocateMemory();
    }

    const VkBuffer& GetBuffer() const { return Buffer; }
    const VkImage& GetImage() const { return Image; }
    VkDeviceMemory GetDeviceMemory() const { return DeviceMemory; }

    bool IsImage() const { return BuildParams.bIsImage; }
    bool IsBuffer() const { return !BuildParams.bIsImage; }
    uint32_t GetImageWidth() const { return BuildParams.ImageExtent.width; }
    uint32_t GetImageHeight() const { return BuildParams.ImageExtent.height; }

    template<class Type = void*>
    Type* MapMemory(uint64_t InDeviceMemoryOffset = 0)
    {
        if ((BuildParams.DesiredMemoryProperties & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) != VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)
        {
            RHI_LOG_ERROR("[%hs] Cannot map memory because is not visible to host", __FUNCTION__)
            return nullptr;
        }
        
        if (VulkanRHI::vkMapMemory(Device->GetInstanceHandle(), DeviceMemory, InDeviceMemoryOffset, BuildParams.DesiredAllocationSize, 0, &HostMappedMemory) != VK_SUCCESS)
        {
            RHI_LOG_ERROR("[%hs] Error mapping GPU and CPU memory", __FUNCTION__)
            return nullptr;
        }

        return static_cast<Type*>(HostMappedMemory);
    }

    template<class Type>
    void PutData(Type InData, bool bAutoUnmap = true)
    {
        PutDataInternal(&InData, sizeof(Type), bAutoUnmap);
    }

    template<class Type>
    void PutData(Type* InData, uint64_t NumElements, bool bAutoUnmap = true)
    {
        PutDataInternal(InData, sizeof(Type) * NumElements, bAutoUnmap);
    }

    void UnmapMemory()
    {
        VulkanRHI::vkUnmapMemory(Device->GetInstanceHandle(), DeviceMemory);
        HostMappedMemory = nullptr;
    }
    
    ~FSimpleResource()
    {
        if (HostMappedMemory)
        {
            UnmapMemory();
        }

        const VkDevice DeviceHandle = Device->GetInstanceHandle();
        if (BuildParams.bIsImage)
        {
            VulkanRHI::vkDestroyImage(DeviceHandle, Image, nullptr);
        }
        else
        {
            VulkanRHI::vkDestroyBuffer(DeviceHandle, Buffer, nullptr);            
        }

        VulkanRHI::vkFreeMemory(DeviceHandle, DeviceMemory, nullptr);
    }

private:
    struct FBuildParams
    {
        // Resource represents an image or a buffer
        bool bIsImage{ false };

        // VkBufferCreateInfo https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkBufferCreateInfo.html
        VkDeviceSize DesiredAllocationSize{ 0 };
        VkBufferUsageFlags BufferUsage{ 0 };

        // VkImageCreateInfo https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkImageCreateInfo.html
        VkImageUsageFlags ImageUsage{ 0 };
        VkExtent3D ImageExtent{};
        VkFormat ImageFormat{};
        VkImageTiling ImageTiling{};
        VkImageLayout ImageInitialLayout{ VK_IMAGE_LAYOUT_UNDEFINED };

        // VkMemoryAllocateInfo https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkMemoryAllocateInfo.html
        VkMemoryPropertyFlags DesiredMemoryProperties{ 0 };

        // Queues using this resource
        std::vector<FVulkanQueue*> UsedByQueues{};
    };

    struct FQueuesSharingModeInfo
    {
        VkSharingMode SharingMode;
        uint32_t QueueFamilyIndexCount;
        std::vector<uint32_t> QueueFamilyIndices;
    };

    void PutDataInternal(const void* InData, uint64_t BytesToCopy, bool bAutoUnmap = true)
    {
        if (!HostMappedMemory)
        {
            MapMemory();
        }

        memcpy(HostMappedMemory, InData, BytesToCopy);

        if (bAutoUnmap)
        {
            UnmapMemory();
        }
    }

    void CreateBuffer()
    {
        FQueuesSharingModeInfo SharingInfo = GetQueuesSharingModeInfo();

        const VkBufferCreateInfo BufferCreateInfo
        {
            VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            nullptr,
            0,
            BuildParams.DesiredAllocationSize,
            BuildParams.BufferUsage,
            SharingInfo.SharingMode,
            SharingInfo.QueueFamilyIndexCount,
            SharingInfo.QueueFamilyIndices.data()
        };

        if (VulkanRHI::vkCreateBuffer(Device->GetInstanceHandle(), &BufferCreateInfo, nullptr, &Buffer) != VK_SUCCESS)
        {
            RHI_LOG_ERROR("[%hs] Failed to create Buffer", __FUNCTION__)
            assert(false);
        }
    }

    void CreateImage()
    {
        FQueuesSharingModeInfo SharingInfo = GetQueuesSharingModeInfo();

        const VkImageCreateInfo ImageCreateInfo
        {
            VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
            nullptr,
            0,
            VK_IMAGE_TYPE_2D,
            BuildParams.ImageFormat,
            BuildParams.ImageExtent,
            1, // MipLevels
            1, // ArrayLayers
            VK_SAMPLE_COUNT_1_BIT, // Samples
            BuildParams.ImageTiling,
            BuildParams.ImageUsage,
            SharingInfo.SharingMode,
            SharingInfo.QueueFamilyIndexCount,
            SharingInfo.QueueFamilyIndices.data(),
            BuildParams.ImageInitialLayout
        };

        if (VulkanRHI::vkCreateImage(Device->GetInstanceHandle(), &ImageCreateInfo, nullptr, &Image) != VK_SUCCESS)
        {
            RHI_LOG_ERROR("[%hs] Failed to create Image", __FUNCTION__)
            assert(false);
        }
    }

    FQueuesSharingModeInfo GetQueuesSharingModeInfo() const
    {
        assert(!BuildParams.UsedByQueues.empty());

        const VkSharingMode SharingMode = BuildParams.UsedByQueues.size() > 1 ? VK_SHARING_MODE_CONCURRENT : VK_SHARING_MODE_EXCLUSIVE;

        uint32_t NumOfQueuesSharing = 0;
        std::vector<uint32_t> QueuesSharing{};
        if (SharingMode == VK_SHARING_MODE_CONCURRENT)
        {
            NumOfQueuesSharing = static_cast<uint32_t>(BuildParams.UsedByQueues.size());
            for (uint32_t i = 0; i < NumOfQueuesSharing; ++i)
            {
                QueuesSharing.emplace_back(BuildParams.UsedByQueues[i]->GetFamilyIndex());
            }
        }

        return FQueuesSharingModeInfo
        {
            SharingMode,
            NumOfQueuesSharing,
            std::move(QueuesSharing)
        };
    }
    
    void AllocateMemory()
    {
        const VkDevice DeviceHandle = Device->GetInstanceHandle();

        // Get the memory requirements for the not yet allocated buffer
        VkMemoryRequirements MemoryRequirements;
        if (BuildParams.bIsImage)
        {
            VulkanRHI::vkGetImageMemoryRequirements(DeviceHandle, Image, &MemoryRequirements);
        }
        else
        {
            VulkanRHI::vkGetBufferMemoryRequirements(DeviceHandle, Buffer, &MemoryRequirements);            
        }

        const VkMemoryAllocateInfo AllocateInfo
        {
            VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
            nullptr,
            MemoryRequirements.size,
            SelectMemoryTypeIndex(MemoryRequirements, BuildParams.DesiredMemoryProperties)
        };

        if (VulkanRHI::vkAllocateMemory(DeviceHandle, &AllocateInfo, nullptr, &DeviceMemory) != VK_SUCCESS)
        {
            RHI_LOG_ERROR("[%hs] Failed to allocate memory", __FUNCTION__)
            assert(false);
            return;
        }

        if (BuildParams.bIsImage)
        {
            VulkanRHI::vkBindImageMemory(DeviceHandle, Image, DeviceMemory, 0);
        }
        else
        {
            VulkanRHI::vkBindBufferMemory(DeviceHandle, Buffer, DeviceMemory, 0);            
        }
    }

    uint32_t SelectMemoryTypeIndex(const VkMemoryRequirements& MemoryRequirements, const VkMemoryPropertyFlags DesiredMemoryProperties) const
    {
        // Query info about the available heaps of memory and the possible allocate-able types inside those heaps
        // https://registry.khronos.org/vulkan/specs/1.3-extensions/man/html/VkPhysicalDeviceMemoryProperties.html
        VkPhysicalDeviceMemoryProperties AvailablePhysicalMemoryProperties;
        VulkanRHI::vkGetPhysicalDeviceMemoryProperties(Device->GetPhysicalHandle(), &AvailablePhysicalMemoryProperties);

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

private:
    FVulkanDevice* Device;
    FBuildParams BuildParams;

    VkBuffer Buffer;
    VkImage Image;

    VkDeviceMemory DeviceMemory;
    void* HostMappedMemory;
};

struct FSimpleMesh // NOLINT(cppcoreguidelines-special-member-functions)
{
    FSimpleMesh(FVulkanDevice* InDevice)
        : Device(InDevice)
        , StagingBuffer(new FSimpleResource{ Device })
        , GpuBuffer(new FSimpleResource{ Device })
    {}

    FSimpleMesh& SetVertices(std::initializer_list<FVertex> InVertices)
    {
        Vertices = InVertices;
        return *this;
    }

    FSimpleMesh& SetIndices(std::initializer_list<uint16_t> InIndices)
    {
        Indices = InIndices;
        return *this;
    }

    void Create()
    {
        assert(StagingBuffer);
        assert(!Vertices.empty() && !Indices.empty());

        // CPU accessible buffer
        const VkDeviceSize DesiredAllocationSize = GetVertexBufferSize() + GetIndexBufferSize();
        StagingBuffer->SetDesiredAllocationSize(DesiredAllocationSize)
            .SetUsage(VK_BUFFER_USAGE_TRANSFER_SRC_BIT)
            .SetUsedByQueues({ Device->GetGraphicsQueue(), Device->GetTransferQueue() })
            .SetDesiredMemoryProperties(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)
            .Create();

        // Stores data in GPU memory for optimal access and keep vertices and indices in the same buffer for cache friendly
        GpuBuffer->SetDesiredAllocationSize(DesiredAllocationSize)
            .SetUsage(VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT)
            .SetUsedByQueues({ Device->GetGraphicsQueue() })
            .SetDesiredMemoryProperties(VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)
            .Create();

        // Move vertices and indices into I/O mapped memory
        UploadStagingBuffer(DesiredAllocationSize);
    }

    uint64_t GetVertexBufferSize() const { return sizeof(FVertex) * Vertices.size(); }
    uint64_t GetIndexBufferSize() const { return sizeof(uint16_t) * Indices.size(); }

    const VkBuffer& GetBuffer() const { return GpuBuffer->GetBuffer(); }

    ~FSimpleMesh()
    {
        delete StagingBuffer;
        StagingBuffer = nullptr;

        delete GpuBuffer;
        GpuBuffer = nullptr;
    }

private:
    void UploadStagingBuffer(const VkDeviceSize DesiredAllocationSize)
    {
        // Move vertices into host mappable memory
        // =============================================================

        // HostMemory is a pointer to a void* variable in which a host-accessible pointer to the beginning of the mapped range
        // is returned. This pointer minus offset must be aligned to at least VkPhysicalDeviceLimits::minMemoryMapAlignment
        void* HostMemory = StagingBuffer->MapMemory();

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
        // -- of the next call to vkQueueSubmit
        memcpy(HostMemory, Vertices.data(), GetVertexBufferSize());
        memcpy(static_cast<FVertex*>(HostMemory) + Vertices.size(), Indices.data(), GetIndexBufferSize());

        // Unmap the memory now
        StagingBuffer->UnmapMemory();

        // Move from CPU to GPU
        // =============================================================
        
        // Get the command buffer manager used for transfer operations
        const FVulkanCommandBufferManager* TransferCmdBufferManager = Device->GetTransferCommandBufferManager();

        // Begin recording
        const FVulkanCmdBuffer* CmdBuffer = TransferCmdBufferManager->GetCommandBuffer();
        TransferCmdBufferManager->Init();

        // Transfer from host to device
        const VkBufferCopy CopyRegion
        {
            0, // srcOffset
            0, // dstOffset
            DesiredAllocationSize
        };
        VulkanRHI::vkCmdCopyBuffer(CmdBuffer->GetHandle(), StagingBuffer->GetBuffer(), GpuBuffer->GetBuffer(), 1, &CopyRegion);

        // End recording and submit command buffer into queue
        TransferCmdBufferManager->SubmitCommandBuffer();

        // Stall until transfer completed so it's safe to use the GPU buffer
        VulkanRHI::vkQueueWaitIdle(Device->GetTransferQueue()->GetHandle());
        TransferCmdBufferManager->RefreshFenceStatus(nullptr);

        // Cleanup
        // =============================================================

        delete StagingBuffer;
        StagingBuffer = nullptr;
    }

private:
    FVulkanDevice* Device;
    FSimpleResource* StagingBuffer; // CPU visible memory where we prepare data for transfer/upload into GPU
    FSimpleResource* GpuBuffer; // Buffer in device memory so it's optimal for GPU

    // Mesh data
    std::vector<FVertex> Vertices;
    std::vector<uint16_t> Indices;
};
