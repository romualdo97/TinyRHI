#pragma once

#include <vector>

#include "VulkanMemory.h"
#include "../VulkanDynamicRHI.h"
#include "../RHIDefinitions.h"

class FVulkanQueue;

class FVulkanPhysicalDeviceFeatures
{
public:
    void Query(VkPhysicalDevice PhysicalDevice, uint32_t APIVersion);

    VkPhysicalDeviceFeatures	     Core_1_0;
    VkPhysicalDeviceVulkan11Features Core_1_1;
private:
    // Anything above Core 1.1 cannot be assumed, they should only be used by the device at init time
    VkPhysicalDeviceVulkan12Features Core_1_2;
    VkPhysicalDeviceVulkan13Features Core_1_3;

    friend class FVulkanDevice;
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
    void CreateDevice(/*TArray<const ANSICHAR*>& DeviceLayers, FVulkanDeviceExtensionArray& UEExtensions*/);
    void PrepareForDestroy();
    void Destroy();
    void WaitUntilIdle();
    void SetupPresentQueue(VkSurfaceKHR Surface);

    VkPhysicalDevice GetPhysicalDevice() const { return Gpu; }
    VkDevice GetInstanceHandle() const { return Device; }
    FVulkanQueue* GetGraphicsQueue() const { return GfxQueue; }
    FVulkanQueue* GetTransferQueue() const { return TransferQueue; }
    FVulkanQueue* GetPresentQueue() const { return PresentQueue; }
    VulkanRHI::FDeferredDeletionQueue2& GetDeferredDeletionQueue() { return DeferredDeletionQueue; }
    VulkanRHI::FFenceManager& GetFenceManager() { return FenceManager; }

    const VkPhysicalDeviceLimits& GetLimits() const { return GpuProps.limits; }

    FVulkanCommandBufferManager* GetCommandBufferManager() const { return CommandBufferManager; }
    FVulkanCommandBufferManager* GetTransferCommandBufferManager() const { return TransferCommandBufferManager; }
    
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
    FVulkanCommandBufferManager* TransferCommandBufferManager; // Unreal don't seems to use the transfer queue, why? not much improvements?

    friend class FVulkanDynamicRHI;
};
