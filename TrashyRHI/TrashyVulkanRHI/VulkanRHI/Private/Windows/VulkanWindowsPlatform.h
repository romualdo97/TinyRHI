#pragma once

#include "../VulkanGenericPlatform.h"

class FVulkanWindowsPlatform : public FVulkanGenericPlatform
{
public:
    static bool LoadVulkanLibrary();
    static bool LoadVulkanInstanceFunctions(VkInstance InInstance);
    static void FreeVulkanLibrary();
    static void GetInstanceExtensions(FVulkanInstanceExtensionArray& OutExtensions);
    static void CreateSurface(void* WindowHandle, VkInstance Instance, VkSurfaceKHR* OutSurface);

private:
    static bool bAttemptedLoad;
};

typedef FVulkanWindowsPlatform FVulkanPlatform;
