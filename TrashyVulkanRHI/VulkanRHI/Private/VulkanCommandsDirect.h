#pragma once

// Unreal uses a macro VulkanPlatform for this
#include "Windows/VulkanWindowsPlatform.h"

// Bring functions from VulkanDynamicAPI to TrashyVulkanRHI
#define VK_DYNAMIC_API_TO_VULKAN_RHI(Type,Func) using VulkanDynamicAPI::Func;
namespace VulkanRHI
{
    ENUM_VK_ENTRYPOINTS_ALL(VK_DYNAMIC_API_TO_VULKAN_RHI);
}
