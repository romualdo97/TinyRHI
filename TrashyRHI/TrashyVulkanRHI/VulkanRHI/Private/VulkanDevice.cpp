#include "vulkan/vk_enum_string_helper.h"
#include "VulkanDevice.h"
#include "VulkanCommandsDirect.h"
#include "VulkanExtensions.h"
#include "VulkanQueue.h"
#include "Utils/Logs.h"
#include <cassert>

#include "VulkanCommandBuffer.h"

static std::string QueueFamilyFlagsToString(const VkQueueFlags& QueueFlags)
{
    std::string Out;
    if (QueueFlags & VK_QUEUE_GRAPHICS_BIT)
    {
        Out += "VK_QUEUE_GRAPHICS_BIT ";
    }
    if (QueueFlags & VK_QUEUE_COMPUTE_BIT)
    {
        Out += "VK_QUEUE_COMPUTE_BIT ";
    }
    if (QueueFlags & VK_QUEUE_TRANSFER_BIT)
    {
        Out += "VK_QUEUE_TRANSFER_BIT ";
    }
    if (QueueFlags & VK_QUEUE_SPARSE_BINDING_BIT)
    {
        Out += "VK_QUEUE_SPARSE_BINDING_BIT ";
    }
    if (QueueFlags & VK_QUEUE_VIDEO_DECODE_BIT_KHR)
    {
        Out += "VK_QUEUE_VIDEO_DECODE_BIT_KHR ";
    }
    if (QueueFlags & VK_QUEUE_VIDEO_ENCODE_BIT_KHR)
    {
        Out += "VK_QUEUE_VIDEO_ENCODE_BIT_KHR ";
    }
    if (QueueFlags & VK_QUEUE_OPTICAL_FLOW_BIT_NV)
    {
        Out += "VK_QUEUE_OPTICAL_FLOW_BIT_NV, ";
    }
    if (QueueFlags & VK_QUEUE_PROTECTED_BIT)
    {
        Out += "VK_QUEUE_PROTECTED_BIT ";
    }
    return Out;
}

void FVulkanPhysicalDeviceFeatures::Query(VkPhysicalDevice PhysicalDevice, uint32_t APIVersion)
{
    VkPhysicalDeviceFeatures2 PhysicalDeviceFeatures2;
    PhysicalDeviceFeatures2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;

    // Try get features from 1.1
    PhysicalDeviceFeatures2.pNext = &Core11;
    Core11.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;

    // Try get features from 1.2
    if (APIVersion >= VK_API_VERSION_1_2)
    {
        Core11.pNext = &Core12;
        Core12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
    }
    
    // Try get features from 1.3
    if (APIVersion >= VK_API_VERSION_1_3)
    {
        Core12.pNext = &Core13;
        Core13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    }

    VulkanRHI::vkGetPhysicalDeviceFeatures2(PhysicalDevice, &PhysicalDeviceFeatures2);

    // Copy features into old struct for convenience
    Core10 = PhysicalDeviceFeatures2.features;

    // Apply platform restrictions
    FVulkanPlatform::RestrictEnabledPhysicalDeviceFeatures(*this);
}

namespace VulkanRHI
{
    FDeferredDeletionQueue2::FDeferredDeletionQueue2(FVulkanDevice* InDevice)
        : FDeviceChild(InDevice)
    {
        
    }

    FDeferredDeletionQueue2::~FDeferredDeletionQueue2()
    {
        assert(Entries.empty());
    }
    
    void FDeferredDeletionQueue2::ReleaseResources(bool bDeleteImmediately)
    {
        // FScopeLock ScopeLock(&CS); TODO: Mult-thread

        const VkDevice DeviceHandle = Device->GetInstanceHandle();
        for (uint32_t Index = 0; Index < Entries.size(); ++Index)
        {
            const FEntry& Entry = Entries[Index];

            // TODO: Handle bDeleteImmediately
            switch (Entry.StructureType)
            {
            case EType::Semaphore:
                VulkanRHI::vkDestroySemaphore(DeviceHandle, (VkSemaphore)Entry.Handle, nullptr);
                break;
            }

            Entries.erase(Entries.begin() + Index);
            --Index;
        }
    }

    void FDeferredDeletionQueue2::Clear()
    {
        ReleaseResources(true);
    }
    
    void FDeferredDeletionQueue2::EnqueueGenericResource(EType Type, uint64_t Handle)
    {
        const FEntry Entry
        {
            Type,
            Handle
        };

        // TODO: Multi-thread
        // { FScopeLock ScopeLock(&CS); }
        
        const uint64_t OccurrencesCount = std::count(Entries.begin(), Entries.end(), Entry);
        assert(OccurrencesCount == 0);
        
        Entries.push_back(Entry);
    }
}


FVulkanDevice::FVulkanDevice(FVulkanDynamicRHI* InRHI, VkPhysicalDevice InGpu)
    : Device(VK_NULL_HANDLE)
    , Gpu(InGpu)
    , GpuProps()
    , DeferredDeletionQueue(this)
    , GfxQueue(VK_NULL_HANDLE)
    , TransferQueue(VK_NULL_HANDLE)
    , PresentQueue(VK_NULL_HANDLE)
    , PhysicalDeviceFeatures()
    , CommandBufferManager(nullptr)
    , TransferCommandBufferManager(nullptr)
{
    RHI = InRHI;

    {
        VkPhysicalDeviceProperties PhysicalDeviceProperties;
        VulkanRHI::vkGetPhysicalDeviceProperties(InGpu, &PhysicalDeviceProperties);
        GpuProps = PhysicalDeviceProperties;
    }

    VendorId = RHIConvertToGpuVendorId(GpuProps.vendorID);

    // Unreal uses VK_VERSION_PATCH instead of VK_API_VERSION_PATCH
    RHI_LOG(
        "Creating logical device for %s\n"
        "- API= %d.%d.%d (0x%x)\n"
        "- DriverVersion= %d.%d.%d (0x%x)\n"
        "- VendorId= %s (0x%x)\n"
        "- DeviceID= 0x%x\n"
        "- Type= %s\n"
        "- GpuProps.limits.maxBoundDescriptorSets= %d\n"
        "- GpuProps.limits.timestampComputeAndGraphics= %d\n",
        GpuProps.deviceName,
        VK_VERSION_MAJOR(GpuProps.apiVersion), VK_VERSION_MINOR(GpuProps.apiVersion),
        VK_API_VERSION_PATCH(GpuProps.apiVersion), GpuProps.apiVersion,
        VK_VERSION_MAJOR(GpuProps.driverVersion), VK_VERSION_MINOR(GpuProps.driverVersion),
        VK_API_VERSION_PATCH(GpuProps.driverVersion), GpuProps.driverVersion,
        ToString(VendorId), GpuProps.vendorID,
        GpuProps.deviceID,
        string_VkPhysicalDeviceType(GpuProps.deviceType),
        GpuProps.limits.maxBoundDescriptorSets,
        GpuProps.limits.timestampComputeAndGraphics)

    // ensureMsgf(VendorId != EGpuVendorId::Unknown, TEXT("Unknown vendor ID 0x%x"), GpuProps.vendorID);
}

FVulkanDevice::~FVulkanDevice()
{
    if (Device != VK_NULL_HANDLE)
    {
        Destroy();
        Device = VK_NULL_HANDLE;
    }
}

void FVulkanDevice::InitGPU()
{
    // Get how many queue families are available
    uint32_t QueueFamilyCount;
    VulkanRHI::vkGetPhysicalDeviceQueueFamilyProperties(Gpu, &QueueFamilyCount, nullptr);
    assert(QueueFamilyCount >= 1);

    QueueFamilyProps = std::vector<VkQueueFamilyProperties>{ QueueFamilyCount };
    VulkanRHI::vkGetPhysicalDeviceQueueFamilyProperties(Gpu, &QueueFamilyCount, QueueFamilyProps.data());

    // Print all queue families available
    uint32_t Index = 0;
    for (const VkQueueFamilyProperties& QueueFamilyProperty : QueueFamilyProps)
    {
        RHI_LOG(
            "-- Queue Family %d\n"
            "---- QueueFlags= %s\n"
            "---- QueueCount= %d\n",
            Index,
            QueueFamilyFlagsToString(QueueFamilyProperty.queueFlags).c_str(),
            QueueFamilyProperty.queueCount)
        ++Index;
    }
    
    // Query base features
    PhysicalDeviceFeatures.Query(Gpu, RHI->GetApiVersion());

    FVulkanDeviceExtensionArray UEExtensions = FVulkanDeviceExtension::GetUESupportedDeviceExtensions(this, RHI->GetApiVersion());

    // Query advanced features
    {
        VkPhysicalDeviceFeatures2 PhysicalDeviceFeatures2 = {};
        PhysicalDeviceFeatures2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;

        for (std::unique_ptr<FVulkanDeviceExtension>& UEExtension : UEExtensions)
        {
            if (UEExtension->InUse())
            {
                UEExtension->PrePhysicalDeviceFeatures(PhysicalDeviceFeatures2);
            }
        }

        VulkanRHI::vkGetPhysicalDeviceFeatures2(Gpu, &PhysicalDeviceFeatures2);

        for (std::unique_ptr<FVulkanDeviceExtension>& UEExtension : UEExtensions)
        {
            if (UEExtension->InUse())
            {
                UEExtension->PostPhysicalDeviceFeatures(OptionalDeviceExtensions);
            }
        }
    }

    // Query advances properties (limits)
    {
        VkPhysicalDeviceProperties2 PhysicalDeviceProperties2 = {};
        PhysicalDeviceProperties2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
        // PhysicalDeviceProperties2.pNext = &GpuIdProps;
        // ZeroVulkanStruct(GpuIdProps, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES);

        for (std::unique_ptr<FVulkanDeviceExtension>& UEExtension : UEExtensions)
        {
            if (UEExtension->InUse())
            {
                UEExtension->PrePhysicalDeviceProperties(PhysicalDeviceProperties2);
            }
        }

        VulkanRHI::vkGetPhysicalDeviceProperties2(Gpu, &PhysicalDeviceProperties2);

        for (std::unique_ptr<FVulkanDeviceExtension>& UEExtension : UEExtensions)
        {
            if (UEExtension->InUse())
            {
                UEExtension->PostPhysicalDeviceProperties();
            }
        }
    }
    
    CreateDevice(UEExtensions);

    FVulkanPlatform::InitDevice(this); // In unreal, does nothing for Windows

    FenceManager.Init(this);

    CommandBufferManager = new FVulkanCommandBufferManager{ this, GetGraphicsQueue() };
    TransferCommandBufferManager = new FVulkanCommandBufferManager{ this, GetTransferQueue() };
}

void FVulkanDevice::CreateDevice(FVulkanDeviceExtensionArray& UEExtensions)
{
    assert(Device == VK_NULL_HANDLE);

    // https://registry.khronos.org/vulkan/specs/latest/man/html/VkDeviceCreateInfo.html
    VkDeviceCreateInfo DeviceCreateInfo = {};
    DeviceCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    // device layers were deprecated by vulkan https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html#extendingvulkan-layers-devicelayerdeprecation

    DeviceCreateInfo.pEnabledFeatures = &PhysicalDeviceFeatures.Core10;

    for (std::unique_ptr<FVulkanDeviceExtension>& UEExtension : UEExtensions)
    {
        if (UEExtension->InUse())
        {
            DeviceExtensions.push_back(UEExtension->GetExtensionName());
            UEExtension->PreCreateDevice(DeviceCreateInfo);
        }
    }

    // Enable the extensions
    DeviceCreateInfo.enabledExtensionCount = static_cast<uint32_t>(DeviceExtensions.size());
    DeviceCreateInfo.ppEnabledExtensionNames = DeviceExtensions.data();

    std::vector<VkDeviceQueueCreateInfo> QueueFamilyInfos;
    int32_t GfxQueueFamilyIndex = -1;
    int32_t TransferQueueFamilyIndex = -1;
    RHI_LOG("-- Found %llu Queue Families\n", QueueFamilyProps.size())
    for (int32_t FamilyIndex = 0; FamilyIndex < static_cast<int32_t>(QueueFamilyProps.size()); ++FamilyIndex)
    {
        const VkQueueFamilyProperties& CurrentProps = QueueFamilyProps[FamilyIndex];

        bool bIsValidQueue = false;
        if ((CurrentProps.queueFlags & VK_QUEUE_GRAPHICS_BIT) == VK_QUEUE_GRAPHICS_BIT)
        {
            if (GfxQueueFamilyIndex == -1)
            {
                GfxQueueFamilyIndex = FamilyIndex;
                bIsValidQueue = true;
            }
            else
            {
                // UnrealTODO Support for multi-queue/choose the best queue!
            }
        }
        
        if ((CurrentProps.queueFlags & VK_QUEUE_TRANSFER_BIT) == VK_QUEUE_TRANSFER_BIT)
        {
            if (TransferQueueFamilyIndex == -1 && (CurrentProps.queueFlags & VK_QUEUE_GRAPHICS_BIT) != VK_QUEUE_GRAPHICS_BIT && (CurrentProps.queueFlags & VK_QUEUE_COMPUTE_BIT) != VK_QUEUE_COMPUTE_BIT)
            {
                TransferQueueFamilyIndex = FamilyIndex;
                bIsValidQueue = true;
            }
        }

        if (!bIsValidQueue)
        {
            RHI_LOG("---- Skipping Queue Family at Index %d during logic device creation\n", FamilyIndex)
            continue;
        }

        QueueFamilyInfos.emplace_back();
        VkDeviceQueueCreateInfo& CurrQueue = QueueFamilyInfos[QueueFamilyInfos.size() - 1];
        CurrQueue.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        CurrQueue.queueFamilyIndex = FamilyIndex;
        CurrQueue.queueCount = 1;
        
        constexpr float Priorities{ 1.0f };
        CurrQueue.pQueuePriorities = &Priorities;
    }
    
    DeviceCreateInfo.queueCreateInfoCount = static_cast<uint32_t>(QueueFamilyInfos.size());
    DeviceCreateInfo.pQueueCreateInfos = QueueFamilyInfos.data();

    const VkResult Result = VulkanRHI::vkCreateDevice(Gpu, &DeviceCreateInfo, nullptr, &Device);
    if (Result == VK_ERROR_INITIALIZATION_FAILED)
    {
        RHI_LOG_ERROR("Cannot create a Vulkan device. Try updating your video driver to a more recent version.\n")
        return;
    }

    if  (Result != VK_SUCCESS)
    {
        RHI_LOG_ERROR("Failed to create logical device\n")
        return;
    }

    // Create Graphics Queue, here we submit command buffers for execution
    RHI_LOG("-- Created Queue for Graphics, using Queue Family Index %d\n", GfxQueueFamilyIndex)
    GfxQueue = new FVulkanQueue{this, static_cast<uint32_t>(GfxQueueFamilyIndex)}; // This cast is safe as we are operating with small numbers

    if (TransferQueueFamilyIndex == -1)
    {
        // If we didn't find a dedicated Queue, use the default one
        TransferQueueFamilyIndex = GfxQueueFamilyIndex;
    }
    RHI_LOG("-- Created Queue for Transfer, using Queue Family Index %d\n", TransferQueueFamilyIndex)
    TransferQueue = new FVulkanQueue(this, static_cast<uint32_t>(TransferQueueFamilyIndex));
}

void FVulkanDevice::PrepareForDestroy()
{
    WaitUntilIdle();
}

void FVulkanDevice::Destroy()
{
    DeferredDeletionQueue.Clear();
    
    delete GfxQueue;
    
    CommandBufferManager->RefreshFenceStatus(nullptr);

    delete CommandBufferManager;
    CommandBufferManager = nullptr;

    delete TransferCommandBufferManager;
    TransferCommandBufferManager = nullptr;

    FenceManager.Deinit();

    VulkanRHI::vkDestroyDevice(Device, nullptr);
    Device = VK_NULL_HANDLE;
}

// ReSharper disable once CppMemberFunctionMayBeConst
void FVulkanDevice::WaitUntilIdle()
{
    if (VulkanRHI::vkDeviceWaitIdle(Device) != VK_SUCCESS)
    {
        RHI_LOG_ERROR("Failed to wait device to be idle\n")
    }
}
