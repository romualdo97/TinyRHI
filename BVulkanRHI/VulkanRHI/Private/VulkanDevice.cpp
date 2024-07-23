#include "vulkan/vk_enum_string_helper.h"
#include "VulkanDevice.h"
#include "VulkanCommandsDirect.h"
#include <cassert>
#include "iostream"
#include "VulkanExtensions.h"
#include "VulkanQueue.h"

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
    PhysicalDeviceFeatures2.pNext = &Core_1_1;
    Core_1_1.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES;

    // Try get features from 1.2
    if (APIVersion >= VK_API_VERSION_1_2)
    {
        Core_1_1.pNext = &Core_1_2;
        Core_1_2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
    }
    
    // Try get features from 1.3
    if (APIVersion >= VK_API_VERSION_1_3)
    {
        Core_1_2.pNext = &Core_1_3;
        Core_1_3.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
    }

    VulkanRHI::vkGetPhysicalDeviceFeatures2(PhysicalDevice, &PhysicalDeviceFeatures2);

    // Copy features into old struct for convenience
    Core_1_0 = PhysicalDeviceFeatures2.features;

    // Apply platform restrictions
    FVulkanPlatform::RestrictEnabledPhysicalDeviceFeatures(this);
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
        FEntry Entry{};
        Entry.StructureType = Type;
        Entry.Handle = Handle;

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
    , PresentQueue(VK_NULL_HANDLE)
    , PhysicalDeviceFeatures()
{
    RHI = InRHI;

    {
        VkPhysicalDeviceProperties PhysicalDeviceProperties;
        VulkanRHI::vkGetPhysicalDeviceProperties(InGpu, &PhysicalDeviceProperties);
        GpuProps = PhysicalDeviceProperties;
    }

    VendorId = RHIConvertToGpuVendorId(GpuProps.vendorID);

    // Unreal uses VK_VERSION_PATCH instead of VK_API_VERSION_PATCH
    std::cout << "Creating logical device for " << GpuProps.deviceName << std::endl;
    std::cout << "- API=" << VK_VERSION_MAJOR(GpuProps.apiVersion) << "." << VK_VERSION_MINOR(GpuProps.apiVersion) << "." << VK_API_VERSION_PATCH(GpuProps.apiVersion) << " 0x" << std::hex << GpuProps.apiVersion << std::dec << std::endl;
    std::cout << "- DriverVersion=" << VK_VERSION_MAJOR(GpuProps.driverVersion) << "." << VK_VERSION_MINOR(GpuProps.driverVersion) << "." << VK_API_VERSION_PATCH(GpuProps.driverVersion) << " 0x" << std::hex << GpuProps.driverVersion << std::dec << std::endl;
    std::cout << "- VendorId=" << ToString(VendorId) << " 0x" << std::hex << GpuProps.vendorID << std::dec << std::endl;
    std::cout << "- DeviceID=0x" << std::hex << GpuProps.deviceID << std::endl;
    std::cout << "- Type=" << string_VkPhysicalDeviceType(GpuProps.deviceType) << std::endl;
    std::cout << "- MaxDescriptorSetsBound=" << GpuProps.limits.maxBoundDescriptorSets << std::endl;
    std::cout << "- Timestamps=" << GpuProps.limits.timestampComputeAndGraphics << std::endl;
    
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

    QueueFamilyProps = std::vector<VkQueueFamilyProperties>{QueueFamilyCount};
    VulkanRHI::vkGetPhysicalDeviceQueueFamilyProperties(Gpu, &QueueFamilyCount, QueueFamilyProps.data());

    // Print all queue families available
    uint32_t Index = 0;
    for (const VkQueueFamilyProperties& QueueFamilyProperty : QueueFamilyProps)
    {
        std::cout << "-- Queue Family " << std::dec << Index << std::endl;
        std::cout << "---- QueueFlags=" << QueueFamilyFlagsToString(QueueFamilyProperty.queueFlags) << std::endl;
        std::cout << "---- QueueCount=" << QueueFamilyProperty.queueCount << std::endl;
        ++Index; // NOLINT(clang-diagnostic-unused-value)
    }
    
    // Query base features
    PhysicalDeviceFeatures.Query(Gpu, RHI->GetApiVersion());
    
    CreateDevice();

    FVulkanPlatform::InitDevice(this); // In unreal, does nothing for Windows

    FenceManager.Init(this);
}

void FVulkanDevice::CreateDevice()
{
    assert(Device == VK_NULL_HANDLE);

    std::vector<const char*> Extensions = FVulkanDeviceExtension::GetSupportedAndActiveExtensions(this);
        
    VkDeviceCreateInfo DeviceCreateInfo
    {
        VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        nullptr, 0,
        0, nullptr,
        0,  nullptr,
        static_cast<uint32_t>(Extensions.size()), Extensions.data(),
        nullptr
    };

    std::vector<VkDeviceQueueCreateInfo> QueueFamilyInfos;
    int32_t GfxQueueFamilyIndex = -1;
    int32_t FamilyIndex = -1;
    std::cout << "-- Found " << QueueFamilyProps.size() << " Queue Families" << std::endl;
    for (const VkQueueFamilyProperties& CurrentProps : QueueFamilyProps)
    {
        ++FamilyIndex;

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

        if (!bIsValidQueue)
        {
            std::cout << "---- Skipping Queue Family at Index " << FamilyIndex << " during logic device creation" << std::endl;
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
        std::cerr << "Cannot create a Vulkan device. Try updating your video driver to a more recent version." << std::endl;
        return;
    }

    if  (Result != VK_SUCCESS)
    {
        std::cerr << "Failed to create logical device" << std::endl;
        return;
    }

    // Create Graphics Queue, here we submit command buffers for execution
    std::cout << "-- Created Queue for Graphics, using Queue Family " << GfxQueueFamilyIndex << std::endl;
    GfxQueue = new FVulkanQueue{this, static_cast<uint32_t>(GfxQueueFamilyIndex)}; // This cast is safe as we are operating with small numbers
}

void FVulkanDevice::PrepareForDestroy()
{
    WaitUntilIdle();
}

void FVulkanDevice::Destroy()
{
    DeferredDeletionQueue.Clear();
    
    delete GfxQueue;

    FenceManager.Deinit();
    
    VulkanRHI::vkDestroyDevice(Device, nullptr);
    Device = VK_NULL_HANDLE;
}

// ReSharper disable once CppMemberFunctionMayBeConst
void FVulkanDevice::WaitUntilIdle()
{
    if (VulkanRHI::vkDeviceWaitIdle(Device) != VK_SUCCESS)
    {
        std::cerr << "Failed to wait device to be idle" << std::endl;
    }
}
