#include "VulkanGenericPlatform.h"
#include <iostream>

bool FVulkanGenericPlatform::LoadVulkanInstanceFunctions(VkInstance InInstance)
{
    if (VulkanDynamicAPI::vkGetInstanceProcAddr != nullptr)
    {
        bool bFoundAllEntryPoints = true;

#define GET_INSTANCE_VK_ENTRYPOINTS(Type, Func) VulkanDynamicAPI::Func = (Type)VulkanDynamicAPI::vkGetInstanceProcAddr(InInstance, #Func);
#define CHECK_VK_ENTRYPOINTS(Type,Func) if (VulkanDynamicAPI::Func == nullptr) { bFoundAllEntryPoints = false; std::cerr << "Failed to find entry point for " << #Func << std::endl; }

        // Initialize basic common instance entrypoints and verify they are all present
        ENUM_VK_ENTRYPOINTS_INSTANCE(GET_INSTANCE_VK_ENTRYPOINTS)
        ENUM_VK_ENTRYPOINTS_INSTANCE(CHECK_VK_ENTRYPOINTS)

        // Initialize optional instance entrypoints
        // ENUM_VK_ENTRYPOINTS_OPTIONAL_INSTANCE(GETINSTANCE_VK_ENTRYPOINTS);

#undef GETINSTANCE_VK_ENTRYPOINTS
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