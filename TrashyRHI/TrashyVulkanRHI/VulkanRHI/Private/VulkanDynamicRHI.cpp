// ReSharper disable CppInconsistentNaming
// ReSharper disable CppMemberFunctionMayBeConst

#include "../VulkanDynamicRHI.h"
#include "VulkanCommandsDirect.h"
#include "VulkanDevice.h"
#include "VulkanExtensions.h"
#include "VulkanQueue.h"
#include "Utils/HostTimer.h"
#include "Utils/SimpleFrameManager.h"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

#include "VulkanViewport.h"

// Experiments
static void* GOsWindowHandle = nullptr;
static FSimpleFrameManager* GFrameManager = nullptr;
static FVulkanDynamicRHI* GDynamicRHI = nullptr;

static bool GIsRHIInitialized = false;

static VkPhysicalDevice SelectPhysicalDevice(VkInstance InInstance)
{
    uint32_t PhysicalDeviceCount = 0;
    const VkResult Result = VulkanRHI::vkEnumeratePhysicalDevices(InInstance, &PhysicalDeviceCount, nullptr);
    if ((Result != VK_SUCCESS) || (PhysicalDeviceCount == 0))
    {
        RHI_LOG_ERROR("SelectPhysicalDevice could not find a compatible Vulkan device or driver, Make sure your video card supports Vulkan and try updating your video driver to a more recent version\n")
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
            RHI_LOG("Found Physical Device %s"
                "- DriverVersion= %d.%d.%d"
                "- ApiVersion= %d.%d.%d",
                PhysicalDeviceProperties2.properties.deviceName,
                VK_VERSION_MAJOR(DriverVersion), VK_VERSION_MINOR(DriverVersion), VK_VERSION_PATCH(DriverVersion),
                VK_API_VERSION_MAJOR(ApiVersion), VK_API_VERSION_MINOR(ApiVersion), VK_API_VERSION_PATCH(ApiVersion))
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

bool FVulkanDynamicRHI::LoadDynamicRHI()
{
    // Unreal handles this a little bit different
    if (GDynamicRHI)
    {
        return true;
    }
    
    if (FVulkanPlatform::IsSupported() && FVulkanPlatform::LoadVulkanLibrary())
    {
        GDynamicRHI = new FVulkanDynamicRHI;
        return true;
    }

    return false;
}

void FVulkanDynamicRHI::SetWindowHandle(void* NativeWindowHandle)
{
    GOsWindowHandle = NativeWindowHandle;
}

void* FVulkanDynamicRHI::GetWindowHandle()
{
    return GOsWindowHandle;
}

FVulkanDynamicRHI& FVulkanDynamicRHI::Get()
{
    return *GDynamicRHI;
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

    VkInstanceCreateInfo InstanceCreateInfo
    {
        VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        nullptr, 0,
        &ApplicationInfo,
        0, nullptr,
        0, nullptr
    };

    FVulkanInstanceExtensionArray UEInstanceExtensions = FVulkanInstanceExtension::GetUESupportedInstanceExtensions(ApiVersion);
    InstanceLayers = SetupInstanceLayers();
    for (std::unique_ptr<FVulkanInstanceExtension>& Extension : UEInstanceExtensions)
    {
        if (Extension->InUse())
        {
            InstanceExtensions.push_back(Extension->GetExtensionName());
            Extension->PreCreateInstance(InstanceCreateInfo, OptionalInstanceExtensions);
        }
    }

    InstanceCreateInfo.enabledLayerCount = static_cast<uint32_t>(InstanceLayers.size());
    InstanceCreateInfo.ppEnabledLayerNames = InstanceLayers.data();

    InstanceCreateInfo.enabledExtensionCount = static_cast<uint32_t>(InstanceExtensions.size());
    InstanceCreateInfo.ppEnabledExtensionNames = InstanceExtensions.data();

    const VkResult Result = VulkanRHI::vkCreateInstance(&InstanceCreateInfo, nullptr, &Instance);

    if (Result == VK_ERROR_INCOMPATIBLE_DRIVER)
    {
        RHI_LOG_ERROR("VK_ERROR_INCOMPATIBLE_DRIVER\n")
        return;
    }

    if (Result == VK_ERROR_EXTENSION_NOT_PRESENT)
    {
        RHI_LOG_ERROR("VK_ERROR_EXTENSION_NOT_PRESENT\n")
        return;
    }

    if (Result != VK_SUCCESS)
    {
        RHI_LOG_ERROR("Failed to create vulkan instance\n")
        return;
    }

    if (!FVulkanPlatform::LoadVulkanInstanceFunctions(Instance))
    {
        RHI_LOG_ERROR("Failed to find all required Vulkan entry points! Try updating your driver.\n")
    }
}

void FVulkanDynamicRHI::SelectDevice()
{
    const VkPhysicalDevice PhysicalDevice = SelectPhysicalDevice(Instance);
    if (PhysicalDevice == VK_NULL_HANDLE)
    {
        RHI_LOG_ERROR("Failed to select a physical device\n")
        return;
    }

    Device = new FVulkanDevice{this, PhysicalDevice};
}

void FVulkanDynamicRHI::InitInstance()
{
    if (!GIsRHIInitialized)
    {
        Device->InitGPU();        
    }

    GIsRHIInitialized = true;
}

void FVulkanDynamicRHI::DoExperimentsSetup()
{
    // Create a swap chain and its surface
    GFrameManager = new FSimpleFrameManager{ Device, GetWindowHandle(), VK_FORMAT_R8G8B8A8_SRGB, "Frame Manager" };
}

void FVulkanDynamicRHI::DoExperimentsTick()
{
    static uint64_t FrameCount = 1;
    RHI_LOG("FrameCount: %llu\n", FrameCount)
    FScopedTimer FrameTimer{ __FUNCTION__ };

    GFrameManager->TickFrame();
    
    ++FrameCount;
}

void FVulkanDynamicRHI::Shutdown()
{
    if (!Device || !Device->GetInstanceHandle())
    {
        return;
    }
    
    Device->PrepareForDestroy();

    delete GFrameManager;
    GFrameManager = nullptr;

    delete Device;
    Device = nullptr;

    delete GDynamicRHI;
    GDynamicRHI = nullptr;
}
