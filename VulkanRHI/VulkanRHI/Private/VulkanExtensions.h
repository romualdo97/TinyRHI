#pragma once
#include <vector>

// Unreal creates a mini-framework around instance and device extensions

class FVulkanDevice;

class FVulkanDeviceExtension // : public FVulkanExtensionBase
{
public:
    static std::vector<const char*> GetSupportedAndActiveExtensions(const FVulkanDevice* InDevice);
};

class FVulkanInstanceExtension // : public FVulkanExtensionBase
{
public:
    static std::vector<const char*> GetSupportedAndActiveExtensions();
};
