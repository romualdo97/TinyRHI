#pragma once

#include <vector>

#include "VulkanMemory.h"
#include "../VulkanDynamicRHI.h"
#include "../RHIDefinitions.h"

class FVulkanQueue;

/**
 * Optional device extensions that are supported and activated
 */
struct FOptionalVulkanDeviceExtensions
{
    struct FActivatedExtensions
    {
        // Promoted to 1.2
        uint64_t HasEXTDescriptorIndexing : 1; // https://registry.khronos.org/vulkan/specs/latest/man/html/VK_EXT_descriptor_indexing.html
    };

    union
    {
        FActivatedExtensions Activated; // The list of activated extensions
        uint64_t Packed; // Bitfield of enabled extensions
    };

    FOptionalVulkanDeviceExtensions()
        : Packed(0)
    {
        static_assert(sizeof(FOptionalVulkanDeviceExtensions) == sizeof(Packed), "Size of member Packed is not enough, more bits needed for Packed!");
    }
};

/** Query the implementation's supported features from Vulkan 1.0, 1.2, and 1.3 */
class FVulkanPhysicalDeviceFeatures
{
public:
    void Query(VkPhysicalDevice PhysicalDevice, uint32_t APIVersion);

private:
    // TODO: Romu, make this private in Unreal code
    VkPhysicalDeviceFeatures	     Core10;
    VkPhysicalDeviceVulkan11Features Core11;

    // Anything above Core 1.1 cannot be assumed, they should only be used by the device at init time
    VkPhysicalDeviceVulkan12Features Core12;
    VkPhysicalDeviceVulkan13Features Core13;

    friend class FVulkanDevice;
    friend class FVulkanGenericPlatform;
};

/** All the features and properties (a.k.a limits) we need to keep around from extension initialization */
struct FOptionalVulkanDeviceExtensionProperties
{
    FOptionalVulkanDeviceExtensionProperties()
    {
        std::memset(this, 0, sizeof(FOptionalVulkanDeviceExtensionProperties));
    }

    // VkPhysicalDeviceDriverPropertiesKHR PhysicalDeviceDriverProperties;

    VkPhysicalDeviceDescriptorBufferPropertiesEXT DescriptorBufferProps;
    // VkPhysicalDeviceSubgroupSizeControlPropertiesEXT SubgroupSizeControlProperties;

    // VkPhysicalDeviceAccelerationStructurePropertiesKHR AccelerationStructureProps;
    // VkPhysicalDeviceRayTracingPipelinePropertiesKHR RayTracingPipelineProps;

    // VkPhysicalDeviceFragmentShadingRateFeaturesKHR FragmentShadingRateFeatures;
    // VkPhysicalDeviceFragmentDensityMapFeaturesEXT FragmentDensityMapFeatures;
    // VkPhysicalDeviceFragmentDensityMap2FeaturesEXT FragmentDensityMap2Features;

    // VkPhysicalDeviceFragmentShaderBarycentricPropertiesKHR FragmentShaderBarycentricProps;
    // VkPhysicalDeviceComputeShaderDerivativesFeaturesNV ComputeShaderDerivativesFeatures;

    // VkPhysicalDeviceMeshShaderPropertiesEXT MeshShaderProperties;
};

namespace VulkanRHI
{
    class FDeferredDeletionQueue2 : public FDeviceChild // NOLINT(cppcoreguidelines-special-member-functions)
    {
    public:
        FDeferredDeletionQueue2(FVulkanDevice* InDevice);
        ~FDeferredDeletionQueue2();
        
        enum class EType
        {
            Semaphore
        };
        
        template <typename T>
        void EnqueueResource(EType Type, T Handle)
        {
            static_assert(sizeof(T) <= sizeof(uint64_t), "Vulkan resource handle type size too large.");
            EnqueueGenericResource(Type, (uint64_t)Handle);
        }
        
        void ReleaseResources(bool bDeleteImmediately = false);
        void Clear();
        
    private:
        void EnqueueGenericResource(EType Type, uint64_t Handle);

        struct FEntry
        {
            bool operator==(const FEntry& Other) const { return StructureType == Other.StructureType && Handle == Other.Handle; }
            
            EType StructureType;
            // uint32 FrameNumber;
            // uint64 FenceCounter;
            // FVulkanCmdBuffer* CmdBuffer;
            
            uint64_t Handle;
            // FVulkanAllocation Allocation;
            // FDeviceMemoryAllocation* DeviceMemoryAllocation;
        };
        
        // FCriticalSection CS; // TODO: Multi-thread
        std::vector<FEntry> Entries;
    };
}

class FVulkanDevice  // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
    FVulkanDevice(FVulkanDynamicRHI* InRHI, VkPhysicalDevice InGpu);
    ~FVulkanDevice();

    void InitGPU();
    void CreateDevice(FVulkanDeviceExtensionArray& UEExtensions); /*TArray<const ANSICHAR*>& DeviceLayers, this is deprecated by Vulkan*/
    void PrepareForDestroy();
    void Destroy();
    void WaitUntilIdle();
    void SetupPresentQueue(VkSurfaceKHR Surface);

    VkPhysicalDevice GetPhysicalHandle() const { return Gpu; }
    VkDevice GetInstanceHandle() const { return Device; }
    FVulkanQueue* GetGraphicsQueue() const { return GfxQueue; }
    FVulkanQueue* GetTransferQueue() const { return TransferQueue; }
    FVulkanQueue* GetPresentQueue() const { return PresentQueue; }
    VulkanRHI::FDeferredDeletionQueue2& GetDeferredDeletionQueue() { return DeferredDeletionQueue; }
    VulkanRHI::FFenceManager& GetFenceManager() { return FenceManager; }

    const VkPhysicalDeviceLimits& GetLimits() const { return GpuProps.limits; }

    FVulkanCommandBufferManager* GetCommandBufferManager() const { return CommandBufferManager; }
    FVulkanCommandBufferManager* GetTransferCommandBufferManager() const { return TransferCommandBufferManager; }

    const FOptionalVulkanDeviceExtensions& GetOptionalExtensions() const { return OptionalDeviceExtensions; }
    const FOptionalVulkanDeviceExtensionProperties& GetOptionalExtensionProperties() const { return OptionalDeviceExtensionProperties; }
    const std::vector<const char*>& GetDeviceExtensions() const { return DeviceExtensions; }

private:
    VkDevice Device;
    VkPhysicalDevice Gpu;
    VkPhysicalDeviceProperties GpuProps;

    VulkanRHI::FDeferredDeletionQueue2 DeferredDeletionQueue;

    VulkanRHI::FFenceManager FenceManager;
    
    FVulkanQueue* GfxQueue;
    FVulkanQueue* TransferQueue;
    FVulkanQueue* PresentQueue;

    EGpuVendorId VendorId = EGpuVendorId::NotQueried;
    FVulkanPhysicalDeviceFeatures PhysicalDeviceFeatures;
    std::vector<VkQueueFamilyProperties> QueueFamilyProps;
    FVulkanDynamicRHI* RHI = nullptr;

    FVulkanCommandBufferManager* CommandBufferManager; // Unreal stores this object in an FVulkanCommandListContext object
    FVulkanCommandBufferManager* TransferCommandBufferManager; // Unreal don't seem to use the transfer queue, why? no improvements?

    FOptionalVulkanDeviceExtensions	OptionalDeviceExtensions; // Activated optional extensions
    FOptionalVulkanDeviceExtensionProperties OptionalDeviceExtensionProperties; // Implementation's limits provided for the activated optional extensions
    std::vector<const char*> DeviceExtensions; // Name of the activated extensions
    
    friend class FVulkanDynamicRHI;
};
