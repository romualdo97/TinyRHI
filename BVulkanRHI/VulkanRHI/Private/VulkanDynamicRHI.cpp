// ReSharper disable CppInconsistentNaming
// ReSharper disable CppMemberFunctionMayBeConst
#include "../VulkanDynamicRHI.h"
#include "VulkanCommandsDirect.h"
#include <cassert>
#include <iostream>
#include <vector>

#include "VulkanCommandBuffer.h"
#include "VulkanDevice.h"
#include "VulkanExtensions.h"
#include "VulkanQueue.h"
#include "VulkanSwapChain.h"

static void* GOsWindowHandle = nullptr;
VulkanRHI::FSemaphore* GImageAvailableSemaphore;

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
    , CommandBufferManager(nullptr)
    , SwapChain(nullptr)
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
    InstanceLayers = SetupInstanceLayers();

    const VkInstanceCreateInfo InstanceCreateInfo
    {
        VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        nullptr, 0,
        &ApplicationInfo,
        static_cast<uint32_t>(InstanceLayers.size()), InstanceLayers.data(),
        static_cast<uint32_t>(InstanceExtensions.size()), InstanceExtensions.data()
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
    SwapChain = new FVulkanSwapChain{Instance, *Device, GetWindowHandle(), 300, 300, Images};

    CommandBufferManager = new FVulkanCommandBufferManager{ Device, Device->GetGraphicsQueue() };
    CommandBufferManager->Init();
    
    const FVulkanCmdBuffer* CommandBuffer = CommandBufferManager->GetCommandBuffer();
    
    for (const VkImage& Image : Images)
    {
        // Cmd: Transition image layout from presentation to transfer
        constexpr VkImageSubresourceRange ImageSubresourceRange
        {
            VK_IMAGE_ASPECT_COLOR_BIT,
            0, 1,
            0, 1
        };

        const VkImageMemoryBarrier BarrierFromPresentToClear
        {
            VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
            nullptr,
            VK_ACCESS_MEMORY_READ_BIT,
            VK_ACCESS_MEMORY_WRITE_BIT,
            VK_IMAGE_LAYOUT_UNDEFINED,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            Device->GetPresentQueue()->GetFamilyIndex(),
            Device->GetPresentQueue()->GetFamilyIndex(),
            Image,
            ImageSubresourceRange        
        };
        VulkanRHI::vkCmdPipelineBarrier(
            CommandBuffer->GetHandle(),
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
        VulkanRHI::vkCmdClearColorImage(CommandBuffer->GetHandle(), Image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &ClearColorValue, 1, &ImageSubresourceRange);

        // Cmd: Transition image layout from transfer to presentation
        const VkImageMemoryBarrier BarrierFromClearToPresent
        {
            VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
            nullptr,
            VK_ACCESS_MEMORY_WRITE_BIT,
            VK_ACCESS_MEMORY_READ_BIT,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
            Device->GetPresentQueue()->GetFamilyIndex(),
            Device->GetPresentQueue()->GetFamilyIndex(),
            Image,
            ImageSubresourceRange        
        };
        VulkanRHI::vkCmdPipelineBarrier(
            CommandBuffer->GetHandle(),
            VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
            0,
            0,
            nullptr,
            0,
            nullptr,
            1,
            &BarrierFromClearToPresent);

    }

    CommandBufferManager->SubmitCommandBuffer();
    GImageAvailableSemaphore = new VulkanRHI::FSemaphore{ *Device };
}

void FVulkanDynamicRHI::DoExperimentsTick()
{
    // https://www.reddit.com/r/vulkan/comments/m94m9r/how_do_i_avoid_reacquiring_the_image_im_already/
    // Investigate more between Acquire and Present synchronizations
        
    VkSemaphore ImageAvailableSemaphoreHandle = GImageAvailableSemaphore->GetHandle();
    VkSwapchainKHR SwapChainHandle = SwapChain->GetHandle();
    
    // Acquire an image from the presentation engine
    uint32_t AcquiredImageIndex;
    VulkanRHI::vkAcquireNextImageKHR(
        Device->GetInstanceHandle(),
        SwapChainHandle,
        UINT64_MAX,
        ImageAvailableSemaphoreHandle, // Signaled when an image is available
        VK_NULL_HANDLE,
        &AcquiredImageIndex);
    
    VkResult Results;
    const VkPresentInfoKHR PresentInfo
    {
        VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        nullptr,
        1, &ImageAvailableSemaphoreHandle,
        1, &SwapChainHandle,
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
    
    delete GImageAvailableSemaphore;

    SwapChain->Destroy();
    
    CommandBufferManager->RefreshFenceStatus(nullptr);
    
    delete CommandBufferManager;
    CommandBufferManager = nullptr;

    delete Device;
    Device = nullptr;
}
