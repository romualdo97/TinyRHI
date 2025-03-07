#include "VulkanWindowsPlatform.h"
#include <windows.h>
#include <libloaderapi.h>

#include "../VulkanCommandsDirect.h"
#include "../VulkanExtensions.h"
#include "../Utils/Logs.h"

static HMODULE GVulkanDLLModule;
bool FVulkanWindowsPlatform::bAttemptedLoad = false;

// Define Vulkan function pointers
#define DEFINE_VK_ENTRYPOINTS(Type,Func) Type VulkanDynamicAPI::Func = NULL;
ENUM_VK_ENTRYPOINTS_ALL(DEFINE_VK_ENTRYPOINTS)

#define CHECK_VK_ENTRYPOINTS(Type, Func) if (VulkanDynamicAPI::Func == nullptr) { bFoundAllEntryPoints = false; RHI_LOG_ERROR("Failed to find entry point for %s", #Func) }

bool FVulkanWindowsPlatform::LoadVulkanLibrary()
{
    if (bAttemptedLoad)
    {
        return GVulkanDLLModule != nullptr;
    }
    bAttemptedLoad = true;

    // The vulkan dll must exist, otherwise the driver doesn't support Vulkan
    GVulkanDLLModule = LoadLibraryW(TEXT("vulkan-1.dll"));
    if (!GVulkanDLLModule)
    {
        RHI_LOG_ERROR("Failed to load vulkan dll\n")
        return false;
    }
    
    // Interestingly Unreal Loads all of these using GetProcAddress, so EXPORTED and BASE are the same,
    // the basic principle is that we use OS function to load all functions that doesn't operate over a vkInstance
    #define GET_VK_ENTRYPOINTS(Type, Func) VulkanDynamicAPI::Func = (Type)GetProcAddress(GVulkanDLLModule, #Func);

    bool bFoundAllEntryPoints = true;
    ENUM_VK_ENTRYPOINTS_BASE(GET_VK_ENTRYPOINTS) // NOLINT(clang-diagnostic-cast-function-type)
    ENUM_VK_ENTRYPOINTS_BASE(CHECK_VK_ENTRYPOINTS)
    if (!bFoundAllEntryPoints)
    {
        RHI_LOG_ERROR("Not all base entry points were loaded\n")
        FreeVulkanLibrary();
        return false;
    }

    // TODO: Load other entry points

    #undef GET_VK_ENTRYPOINTS
       
    return true;
}

bool FVulkanWindowsPlatform::LoadVulkanInstanceFunctions(VkInstance InInstance)
{
    if (!GVulkanDLLModule)
    {
        return false;
    }

    if (!VulkanDynamicAPI::vkGetDeviceProcAddr)
    {
        return false;
    }

#define GET_INSTANCE_VK_ENTRYPOINTS(Type, Func) VulkanDynamicAPI::Func = (Type)VulkanDynamicAPI::vkGetInstanceProcAddr(InInstance, #Func);

    bool bFoundAllEntryPoints = true;

    ENUM_VK_ENTRYPOINTS_INSTANCE(GET_INSTANCE_VK_ENTRYPOINTS)
    ENUM_VK_ENTRYPOINTS_INSTANCE(CHECK_VK_ENTRYPOINTS)

    ENUM_VK_ENTRYPOINTS_SURFACE_INSTANCE(GET_INSTANCE_VK_ENTRYPOINTS)
    ENUM_VK_ENTRYPOINTS_SURFACE_INSTANCE(CHECK_VK_ENTRYPOINTS)

    if (!bFoundAllEntryPoints)
    {
        RHI_LOG_ERROR("Not all instance entry points were loaded\n")
        FreeVulkanLibrary();
        return false;
    }

    ENUM_VK_ENTRYPOINTS_PLATFORM_INSTANCE(GET_INSTANCE_VK_ENTRYPOINTS);
    ENUM_VK_ENTRYPOINTS_PLATFORM_INSTANCE(CHECK_VK_ENTRYPOINTS);
    
#undef GET_VK_ENTRYPOINTS

    return true;
}

void FVulkanWindowsPlatform::FreeVulkanLibrary()
{
    if (GVulkanDLLModule)
    {
        FreeLibrary(GVulkanDLLModule);
    }
    bAttemptedLoad = false;
}

void FVulkanWindowsPlatform::GetInstanceExtensions(FVulkanInstanceExtensionArray& OutExtensions)
{
    OutExtensions.push_back(std::make_unique<FVulkanInstanceExtension>(VK_KHR_WIN32_SURFACE_EXTENSION_NAME, true, VULKAN_EXTENSION_NOT_PROMOTED));
}

void FVulkanWindowsPlatform::CreateSurface(void* WindowHandle, VkInstance Instance, VkSurfaceKHR* OutSurface)
{
    if (!WindowHandle)
    {
        RHI_LOG("Invalid HWND handle\n")
    }

    const VkWin32SurfaceCreateInfoKHR SurfaceCreateInfo
    {
        VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR,
        nullptr,
        0,
        GetModuleHandle(nullptr),
        static_cast<HWND>(WindowHandle)
    };

    if (VulkanDynamicAPI::vkCreateWin32SurfaceKHR(Instance, &SurfaceCreateInfo, nullptr, OutSurface) == VK_SUCCESS)
    {
        RHI_LOG("Created Win32 Surface\n")
        return;
    }

    RHI_LOG_ERROR("Failed to create Win32 Surface\n")
}

