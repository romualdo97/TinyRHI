// ReSharper disable CppInconsistentNaming
// ReSharper disable CppMemberFunctionMayBeConst
#include "../VulkanDynamicRHI.h"
#include "VulkanCommandsDirect.h"
#include <cassert>
#include <iostream>
#include <vector>

#include "VulkanDevice.h"
#include "VulkanExtensions.h"
#include "VulkanQueue.h"
#include "VulkanSwapChain.h"

static void* GOsWindowHandle = nullptr;

struct FExperimentsData
{
    // The command pool used to allocate the command buffers below, tracked only for destroy
    VkCommandPool CommandPool = VK_NULL_HANDLE;
    
    // Commands buffer used to:
    // - change image layout from present to transfer
    // - clear
    // - change image layout from transfer to present
    std::vector<VkCommandBuffer> CommandBuffers{};

    // Semaphore signaled when rendering finishes
    VkSemaphore RenderingFinishedSemaphore = VK_NULL_HANDLE;

    // Semaphore signaled by presentation engine when a image is available to be acquired
    VkSemaphore ImageAvailableSemaphore = VK_NULL_HANDLE;

    // The swap chain where we present
    VkSwapchainKHR SwapChain = VK_NULL_HANDLE;

    void Cleanup(VkDevice Device)
    {
        VulkanRHI::vkDestroySemaphore(Device, RenderingFinishedSemaphore, nullptr);
        VulkanRHI::vkDestroySemaphore(Device, ImageAvailableSemaphore, nullptr);
        VulkanRHI::vkFreeCommandBuffers(Device, CommandPool, static_cast<uint32_t>(CommandBuffers.size()), CommandBuffers.data());
        VulkanRHI::vkDestroyCommandPool(Device, CommandPool, nullptr);
        CommandBuffers = {};
        RenderingFinishedSemaphore = VK_NULL_HANDLE;
        ImageAvailableSemaphore = VK_NULL_HANDLE;
        CommandPool = VK_NULL_HANDLE;
        SwapChain = VK_NULL_HANDLE;
    }
};

static FExperimentsData GExperimentsData;

static VkPhysicalDevice SelectPhysicalDevice(VkInstance InInstance)
{
    uint32_t PhysicalDeviceCount = 0;
    const VkResult Result = VulkanRHI::vkEnumeratePhysicalDevices(InInstance, &PhysicalDeviceCount, nullptr);
    if ((Result != VK_SUCCESS) || (PhysicalDeviceCount == 0))
    {
        std::cerr << "SelectPhysicalDevice could not find a compatible Vulkan device or driver, Make sure your video card supports Vulkan and try updating your video driver to a more recent version" << std::endl;
        return VK_NULL_HANDLE;
    }

    std::vector<VkPhysicalDevice> PhysicalDevices{PhysicalDeviceCount};
    VulkanRHI::vkEnumeratePhysicalDevices(InInstance, &PhysicalDeviceCount, PhysicalDevices.data());
    assert(!PhysicalDevices.empty());

    struct FPhysicalDeviceInfo
    {
        FPhysicalDeviceInfo() = default; //= delete;
        FPhysicalDeviceInfo(uint32_t InOriginalIndex, VkPhysicalDevice InPhysicalDevice)
            : OriginalIndex(InOriginalIndex)
            , PhysicalDevice(InPhysicalDevice)
            , PhysicalDeviceProperties2()
            , PhysicalDeviceIDProperties()
        {
            PhysicalDeviceProperties2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
            PhysicalDeviceIDProperties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES;
            PhysicalDeviceProperties2.pNext = &PhysicalDeviceIDProperties;
            VulkanRHI::vkGetPhysicalDeviceProperties2(PhysicalDevice, &PhysicalDeviceProperties2);

            const uint32_t DriverVersion  = PhysicalDeviceProperties2.properties.driverVersion;
            const uint32_t ApiVersion  = PhysicalDeviceProperties2.properties.apiVersion;
            std::cout << "Found Physical Device " << PhysicalDeviceProperties2.properties.deviceName << std::endl;
            std::cout << "- DriverVersion=" << VK_VERSION_MAJOR(DriverVersion) << "." << VK_VERSION_MINOR(DriverVersion) << "." << VK_VERSION_PATCH(DriverVersion) << std::endl;
            std::cout << "- ApiVersion=" << VK_API_VERSION_MAJOR(ApiVersion) << "." << VK_API_VERSION_MINOR(ApiVersion) << "." << VK_API_VERSION_PATCH(ApiVersion) << std::endl;
        }

        uint32_t OriginalIndex;
        VkPhysicalDevice PhysicalDevice;
        VkPhysicalDeviceProperties2 PhysicalDeviceProperties2;
        VkPhysicalDeviceIDProperties PhysicalDeviceIDProperties;
    };

    // Fill the array with each devices properties
    std::vector<FPhysicalDeviceInfo> PhysicalDeviceInfos;
    for (uint32_t Index = 0; Index < PhysicalDeviceCount; ++Index)
    {
        PhysicalDeviceInfos.emplace_back(Index, PhysicalDevices[Index]);
    }

    // Let's just return the first DEDICATED gpu, but we could filter by Preferred vendor, dedicated hardware, cmd override, etc...
    for (const FPhysicalDeviceInfo& PhysicalDeviceInfo : PhysicalDeviceInfos)
    {
        if (PhysicalDeviceInfo.PhysicalDeviceProperties2.properties.deviceType != VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
        {
            continue;
        }

        return PhysicalDeviceInfo.PhysicalDevice;
    }
    
    return VK_NULL_HANDLE;
}

FVulkanDynamicRHI* FVulkanDynamicRHI::CreateDynamicRHI()
{
    if (FVulkanPlatform::IsSupported() && FVulkanPlatform::LoadVulkanLibrary())
    {
        return new FVulkanDynamicRHI;
    }

    return nullptr;
}

void FVulkanDynamicRHI::SetWindowHandle(void* NativeWindowHandle)
{
    GOsWindowHandle = NativeWindowHandle;
}

void* FVulkanDynamicRHI::GetWindowHandle()
{
    return GOsWindowHandle;
}

FVulkanDynamicRHI::FVulkanDynamicRHI()
    : ApiVersion(VK_MAKE_VERSION(1, 3, 0)) // Unreal creates an abstraction around "Features Level" e.g. SM5, SM6, etc... see LoadDynamicRHIModule, SM seems to be a concept introduced by DirectX112
    , Instance(VK_NULL_HANDLE)
    , Device(nullptr)
{
    CreateInstance();
    SelectDevice();
}

FVulkanDynamicRHI::~FVulkanDynamicRHI()
{
    Shutdown();
}

void FVulkanDynamicRHI::CreateInstance()
{
    VkApplicationInfo ApplicationInfo
    {
        VK_STRUCTURE_TYPE_APPLICATION_INFO,
        nullptr,
        "RomuApp", VK_MAKE_VERSION(1, 0, 0),
        "UnrealRomuEngine", VK_MAKE_VERSION(1, 0, 0),
        ApiVersion
    };

    InstanceExtensions = FVulkanInstanceExtension::GetSupportedAndActiveExtensions();
    const auto NumInstanceExtensions = static_cast<uint32_t>(InstanceExtensions.size());
    
    const VkInstanceCreateInfo InstanceCreateInfo
    {
        VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        nullptr, 0,
        &ApplicationInfo,
        0, nullptr,
        NumInstanceExtensions, InstanceExtensions.data()
    };

    const VkResult Result = VulkanRHI::vkCreateInstance(&InstanceCreateInfo, nullptr, &Instance);

    if (Result == VK_ERROR_INCOMPATIBLE_DRIVER)
    {
        std::cerr << "VK_ERROR_INCOMPATIBLE_DRIVER" << std::endl;
        return;
    }

    if (Result == VK_ERROR_EXTENSION_NOT_PRESENT)
    {
        std::cerr << "VK_ERROR_EXTENSION_NOT_PRESENT" << std::endl;
        return;
    }

    if (Result != VK_SUCCESS)
    {
        std::cerr << "Failed to create vulkan instance" << std::endl;
        return;
    }

    if (!FVulkanPlatform::LoadVulkanInstanceFunctions(Instance))
    {
        std::cerr << "Failed to find all required Vulkan entry points! Try updating your driver." << std::endl;
    }
}

void FVulkanDynamicRHI::SelectDevice()
{
    const VkPhysicalDevice PhysicalDevice = SelectPhysicalDevice(Instance);
    if (PhysicalDevice == VK_NULL_HANDLE)
    {
        std::cerr  << "Failed to select a physical device" << std::endl;
        return;
    }

    Device = new FVulkanDevice{this, PhysicalDevice};
}

void FVulkanDynamicRHI::Init()
{
    Device->InitGPU();
}

void FVulkanDynamicRHI::DoExperimentsSetup()
{
    // Create a swap chain and its surface
    std::vector<VkImage> Images;
    const FVulkanSwapChain SwapChain{Instance, *Device, GetWindowHandle(), 300, 300, Images};

    // Create a command memory pool
    const VkCommandPoolCreateInfo CommandPoolCreateInfo
    {
        VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        nullptr,
        0,
        Device->PresentQueue->GetFamilyIndex()
    };

    VkCommandPool CommandPool;
    if (VulkanRHI::vkCreateCommandPool(Device->GetInstanceHandle(), &CommandPoolCreateInfo, nullptr, &CommandPool) != VK_SUCCESS)
    {
        std::cerr << "Failed to create a command pool" << std::endl;
        return;
    }
    
    // Allocate a command buffer for each image
    const VkCommandBufferAllocateInfo CommandBufferAllocateInfo
    {
        VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        nullptr,
        CommandPool,
        VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        static_cast<uint32_t>(Images.size())
    };

    std::vector<VkCommandBuffer> CommandBuffers{ Images.size() };
    VulkanRHI::vkAllocateCommandBuffers(Device->GetInstanceHandle(), &CommandBufferAllocateInfo, CommandBuffers.data());
    
    for (uint32_t Index = 0; Index < CommandBuffers.size(); ++Index)
    {
        // Cmd: Begin recording
        constexpr VkCommandBufferBeginInfo CommandBufferBeginInfo
        {
            VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
            nullptr,
            VK_COMMAND_BUFFER_USAGE_SIMULTANEOUS_USE_BIT,
            nullptr
        };
        VulkanRHI::vkBeginCommandBuffer(CommandBuffers[Index], &CommandBufferBeginInfo);
        
        // Cmd: Transition image layout from presentation to transfer
        constexpr VkImageSubresourceRange ImageSubresourceRange
        {
            VK_IMAGE_ASPECT_COLOR_BIT,
            0, 1,
            0, 1
        };

        const VkImageMemoryBarrier BarrierFromPresentToClear
        {
            VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            nullptr,
            VK_ACCESS_MEMORY_READ_BIT,
            VK_ACCESS_MEMORY_WRITE_BIT,
            VK_IMAGE_LAYOUT_UNDEFINED,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            Device->GetPresentQueue()->GetFamilyIndex(),
            Device->GetPresentQueue()->GetFamilyIndex(),
            Images[Index],
            ImageSubresourceRange        
        };
        VulkanRHI::vkCmdPipelineBarrier(
            CommandBuffers[Index],
            VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_TRANSFER_BIT,
            0,
            0,
            nullptr,
            0,
            nullptr,
            1,
            &BarrierFromPresentToClear);
            
        // Cmd: Clear color
        VkClearColorValue ClearColorValue = { { 1.0f, 0.67f, 0.5f, 0.0f } };
        VulkanRHI::vkCmdClearColorImage(CommandBuffers[Index], Images[Index], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &ClearColorValue, 1, &ImageSubresourceRange);

        // Cmd: Transition image layout from transfer to presentation
        const VkImageMemoryBarrier BarrierFromClearToPresent
        {
            VK_STRUCTURE_TYPE_MEMORY_BARRIER,
            nullptr,
            VK_ACCESS_MEMORY_WRITE_BIT,
            VK_ACCESS_MEMORY_READ_BIT,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
            Device->GetPresentQueue()->GetFamilyIndex(),
            Device->GetPresentQueue()->GetFamilyIndex(),
            Images[Index],
            ImageSubresourceRange        
        };
        VulkanRHI::vkCmdPipelineBarrier(
            CommandBuffers[Index],
            VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
            0,
            0,
            nullptr,
            0,
            nullptr,
            1,
            &BarrierFromClearToPresent);
        
        // Cmd: End recording
        if (VulkanRHI::vkEndCommandBuffer(CommandBuffers[Index]) != VK_SUCCESS) {
            std::cerr << "Could not record command buffers!" << std::endl;
            return;
        }
    }

    // Create a semaphore to signal when rendering is finished (Rendering means the commands in the command buffer above)
    constexpr VkSemaphoreCreateInfo SemaphoreCreateInfo
    {
        VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
        nullptr,
        VK_FENCE_CREATE_FLAG_BITS_MAX_ENUM
    };

    VkSemaphore RenderingFinishedSemaphore;
    VulkanRHI::vkCreateSemaphore(Device->GetInstanceHandle(), &SemaphoreCreateInfo, nullptr, &RenderingFinishedSemaphore);

    // Create a semaphore to signal when an image is available to be acquired from the presentation engine
    VkSemaphore ImageAvailableSemaphore;
    VulkanRHI::vkCreateSemaphore(Device->GetInstanceHandle(), &SemaphoreCreateInfo, nullptr, &ImageAvailableSemaphore);
    
    // Setup experiments globals
    GExperimentsData.CommandPool = CommandPool;
    GExperimentsData.CommandBuffers = CommandBuffers;
    GExperimentsData.RenderingFinishedSemaphore = RenderingFinishedSemaphore;
    GExperimentsData.ImageAvailableSemaphore = ImageAvailableSemaphore;
    GExperimentsData.SwapChain = SwapChain.GetInstanceHandle();
}

void FVulkanDynamicRHI::DoExperimentsTick()
{
    // Acquire an image from the presentation engine
    uint32_t AcquiredImageIndex;
    VulkanRHI::vkAcquireNextImageKHR(
        Device->GetInstanceHandle(),
        GExperimentsData.SwapChain,
        UINT64_MAX,
        GExperimentsData.ImageAvailableSemaphore, // Signaled when an image is available
        VK_NULL_HANDLE,
        &AcquiredImageIndex);

    // Submit a CommandBuffer after ImageAvailableSemaphore is signaled 
    VkPipelineStageFlags WaitDstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT;
    const VkSubmitInfo SubmitInfo
    {
        VK_STRUCTURE_TYPE_SUBMIT_INFO,
        nullptr,
        1, &GExperimentsData.ImageAvailableSemaphore, // Wait for semaphore signaled
        &WaitDstStageMask,
        1, &GExperimentsData.CommandBuffers[AcquiredImageIndex],
        1, &GExperimentsData.RenderingFinishedSemaphore // Signal semaphore
    };
    VulkanRHI::vkQueueSubmit(Device->PresentQueue->GetHandle(), 1, &SubmitInfo, VK_NULL_HANDLE);

    VkResult Results;
    const VkPresentInfoKHR PresentInfo
    {
        VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        nullptr,
        1, &GExperimentsData.RenderingFinishedSemaphore,
        1, &GExperimentsData.SwapChain,
        &AcquiredImageIndex, &Results
    };
    VulkanRHI::vkQueuePresentKHR(Device->GetPresentQueue()->GetHandle(), &PresentInfo);
}

void FVulkanDynamicRHI::Shutdown()
{
    if (!Device || !Device->GetInstanceHandle())
    {
        return;
    }

    
    Device->PrepareForDestroy();
    GExperimentsData.Cleanup(Device->GetInstanceHandle());
    Device->Destroy();
    delete Device;
    Device = nullptr;
}
