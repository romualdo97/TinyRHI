#include "VulkanExtensions.h"

#include <iostream>

#include "VulkanCommandsDirect.h"
#include "VulkanDevice.h"
#include "Utils/Logs.h"

namespace
{
    void RemoveUnsupportedInstanceExtensions(std::vector<const char*>& InOutExtensions)
    {
        uint32_t PropertyCount;
        VulkanRHI::vkEnumerateInstanceExtensionProperties(nullptr, &PropertyCount, nullptr);

        std::vector<VkExtensionProperties> ExtensionProperties{ PropertyCount };
        VulkanRHI::vkEnumerateInstanceExtensionProperties(nullptr, &PropertyCount, ExtensionProperties.data());

        // Remove unsupported extensions
        for (uint32_t Index = 0; Index < InOutExtensions.size(); ++Index)
        {
            bool bIsSupported = false;
            for (const VkExtensionProperties& ExtensionProperty : ExtensionProperties)
            {
                if (strcmp(ExtensionProperty.extensionName, InOutExtensions[Index]) == 0)
                {
                    bIsSupported = true;
                    break;
                }
            }

            if (!bIsSupported)
            {
                RHI_LOG_ERROR("Failed to activate extension %s because is not supported\n", InOutExtensions[Index])
                InOutExtensions.erase(InOutExtensions.begin() + Index);
                --Index;
            }        
        }    
    }

    void RemoveUnsupportedDeviceExtensions(const FVulkanDevice* Device, std::vector<const char*>& InOutExtensions)
    {
        uint32_t PropertyCount;
        VulkanRHI::vkEnumerateDeviceExtensionProperties(Device->GetPhysicalDevice(), nullptr, &PropertyCount, nullptr);

        std::vector<VkExtensionProperties> ExtensionProperties{ PropertyCount };
        VulkanRHI::vkEnumerateDeviceExtensionProperties(Device->GetPhysicalDevice(), nullptr, &PropertyCount, ExtensionProperties.data());

        // Remove unsupported extensions
        for (uint32_t Index = 0; Index < InOutExtensions.size(); ++Index)
        {
            bool bIsSupported = false;
            for (const VkExtensionProperties& ExtensionProperty : ExtensionProperties)
            {
                if (strcmp(ExtensionProperty.extensionName, InOutExtensions[Index]) == 0)
                {
                    bIsSupported = true;
                    break;
                }
            }

            if (!bIsSupported)
            {
                RHI_LOG_ERROR("Failed to activate extension %s because is not supported\n", InOutExtensions[Index])
                InOutExtensions.erase(InOutExtensions.begin() + Index);
                --Index;
            }        
        }    
    }
}

std::vector<const char*> FVulkanDeviceExtension::GetSupportedAndActiveExtensions(const FVulkanDevice* InDevice)
{
    // List all desired extensions
    std::vector<const char*> OutExtensions;

    // Generic simple extensions:
    OutExtensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    // OutExtensions.push_back("VK_EXT_swapchain_maintenance1");
    
    FVulkanPlatform::GetDeviceExtensions(OutExtensions);

    // Check support
    RemoveUnsupportedDeviceExtensions(InDevice, OutExtensions);
    
    return OutExtensions;
}

std::vector<const char*> FVulkanInstanceExtension::GetSupportedAndActiveExtensions()
{
    // List all desired extensions
    std::vector<const char*> OutExtensions;

    OutExtensions.push_back(VK_KHR_SURFACE_EXTENSION_NAME);
    
    // Debug extension:
    OutExtensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    FVulkanPlatform::GetInstanceExtensions(OutExtensions);

    // Check support
    RemoveUnsupportedInstanceExtensions(OutExtensions);
    
    return OutExtensions;
}
