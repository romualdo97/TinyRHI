#include "VulkanGenericPlatform.h"

#include "VulkanDevice.h"
#include "Utils/Logs.h"

bool FVulkanGenericPlatform::LoadVulkanInstanceFunctions(VkInstance InInstance)
{
    if (VulkanDynamicAPI::vkGetInstanceProcAddr != nullptr)
    {
        bool bFoundAllEntryPoints = true;

#define GET_INSTANCE_VK_ENTRYPOINTS(Type, Func) VulkanDynamicAPI::Func = (Type)VulkanDynamicAPI::vkGetInstanceProcAddr(InInstance, #Func);
#define CHECK_VK_ENTRYPOINTS(Type,Func) if (VulkanDynamicAPI::Func == nullptr) { bFoundAllEntryPoints = false; RHI_LOG_ERROR("Failed to find entry point for %s", #Func) }

        // Initialize basic common instance entrypoints and verify they are all present
        ENUM_VK_ENTRYPOINTS_INSTANCE(GET_INSTANCE_VK_ENTRYPOINTS)
        ENUM_VK_ENTRYPOINTS_INSTANCE(CHECK_VK_ENTRYPOINTS)

        // Initialize optional instance entrypoints
        // ENUM_VK_ENTRYPOINTS_OPTIONAL_INSTANCE(GETINSTANCE_VK_ENTRYPOINTS);

#undef GET_INSTANCE_VK_ENTRYPOINTS
#undef CHECK_VK_ENTRYPOINTS

        return bFoundAllEntryPoints;
    }
    return false;
}

void FVulkanGenericPlatform::ClearVulkanInstanceFunctions()
{
    // Initialize all of the entry points we have to query manually
#define CLEAR_VK_ENTRYPOINTS(Type, Func) VulkanDynamicAPI::Func = nullptr;
    ENUM_VK_ENTRYPOINTS_INSTANCE(CLEAR_VK_ENTRYPOINTS)
    // ENUM_VK_ENTRYPOINTS_OPTIONAL_INSTANCE(CLEAR_VK_ENTRYPOINTS);
#undef CLEAR_VK_ENTRYPOINTS
}

void FVulkanGenericPlatform::RestrictEnabledPhysicalDeviceFeatures(FVulkanPhysicalDeviceFeatures& InOutFeaturesToEnable)
{
    // TODO: Romu, make argument to be a reference also in unreal

    // Disable everything sparse-related
    // InOutFeaturesToEnable.Core10.shaderResourceResidency = VK_FALSE;
    // InOutFeaturesToEnable.Core10.shaderResourceMinLod = VK_FALSE;
    // InOutFeaturesToEnable.Core10.sparseBinding = VK_FALSE;
    // InOutFeaturesToEnable.Core10.sparseResidencyBuffer = VK_FALSE;
    // InOutFeaturesToEnable.Core10.sparseResidencyImage2D = VK_FALSE;
    // InOutFeaturesToEnable.Core10.sparseResidencyImage3D = VK_FALSE;
    // InOutFeaturesToEnable.Core10.sparseResidency2Samples = VK_FALSE;
    // InOutFeaturesToEnable.Core10.sparseResidency4Samples = VK_FALSE;
    // InOutFeaturesToEnable.Core10.sparseResidency8Samples = VK_FALSE;
    // InOutFeaturesToEnable.Core10.sparseResidencyAliased = VK_FALSE;

    // Romu: Disable all, pay for what you eat, and I don't know how to eat all of these features yet
    std::memset(&InOutFeaturesToEnable, VK_FALSE, sizeof(FVulkanPhysicalDeviceFeatures));
}

VkResult FVulkanGenericPlatform::Present(
    VkQueue Queue,
    const VkPresentInfoKHR& PresentInfo)
{
    return VulkanRHI::vkQueuePresentKHR(Queue, &PresentInfo);
}

VkResult FVulkanGenericPlatform::CreateSwapchainKHR(
    void* WindowHandle,
    VkPhysicalDevice PhysicalDevice,
    VkDevice Device,
    const VkSwapchainCreateInfoKHR* CreateInfo,
    const VkAllocationCallbacks* Allocator,
    VkSwapchainKHR* Swapchain)
{
    return VulkanRHI::vkCreateSwapchainKHR(Device, CreateInfo, Allocator, Swapchain);
}

void FVulkanGenericPlatform::DestroySwapchainKHR(
    VkDevice Device,
    VkSwapchainKHR Swapchain,
    const VkAllocationCallbacks* Allocator)
{
    VulkanRHI::vkDestroySwapchainKHR(Device, Swapchain, Allocator);
}
