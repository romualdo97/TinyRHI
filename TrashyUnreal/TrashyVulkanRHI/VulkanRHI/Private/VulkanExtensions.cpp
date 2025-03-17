#include "VulkanExtensions.h"

#include <algorithm>
#include <iostream>

#include "VulkanCommandsDirect.h"
#include "VulkanDevice.h"
#include "Utils/Logs.h"

// Unreal comment:
// ADDING A NEW EXTENSION:
// 
// A - If the extension simply needs to be queried for driver support and added at device creation (and set a flag):
//     Add an FVulkanDeviceExtension/FVulkanInstanceExtension directly in the array returned by GetUESupportedDeviceExtensions/GetUESupportedInstanceExtensions.
// 
// B - The extension requires the use of specialized Feature and/or Property structures, or other extended processing:
//     * Add a [instance/device] class for your extension, try to call it FVulkan[ExtensionNameInCamelCaps]Extension so we have consistency
//     * Feed it the extension name string, use the SDK's define if possible : VK_[BLA_BLA_BLA]_EXTENSION_NAME
//     * If there is a VULKAN_SUPPORTS_* define that enables/disables your extension in code, provide it so that the extension knows if it should be used or not.
//       We don't IFDEF the extensions code so that we still know of its existence and we can report warnings if someone tries to use a disabled extension.
//       If there is no define to enable/disable the extension in code, then simply use VULKAN_EXTENSION_ENABLED.
// 
// Tips:
// - Feature and Property structures specific to extensions that won't be needed beyond init should be included in the extension's class instead of the device.
// - To add engine support for a complex extension, but require some kind of external activation (eg plugin) you can use its EExtensionActivation state (see header definition).
// - If an extension is supported on multiple platforms, it may be cleaner to include it here and simply disable its VULKAN_SUPPORTS_* value in the Vulkan platform header where it's not supported.

namespace
{
    template <typename ExistingChainType, typename NewStructType>
    void AddToPNext(ExistingChainType& Existing, NewStructType& Added)
    {
        // VkDeviceCreateInfo uses `const void*` while certain extensions like VkPhysicalDeviceDescriptorIndexingFeatures `void*` 
        Added.pNext = const_cast<void*>(Existing.pNext);
        Existing.pNext = static_cast<void*>(&Added);
    }

    template <typename ExtensionType>
    void FlagExtensionSupport(const std::vector<VkExtensionProperties>& ExtensionProperties, std::vector<std::unique_ptr<ExtensionType>>& UEExtensions, uint32_t ApiVersion, const char* ExtensionTypeName)
    {
        // Flag the extension support
        RHI_LOG("Found %llu available %s extensions :", ExtensionProperties.size(), ExtensionTypeName)

        for (const VkExtensionProperties& Extension : ExtensionProperties)
        {
            const int32_t ExtensionIndex = ExtensionType::FindExtension(UEExtensions, Extension.extensionName);
            const bool bFound = ExtensionIndex != -1;
            bool bIsCore = false;
            if (bFound)
            {
                UEExtensions[ExtensionIndex]->SetSupported();

                // Set the core flag if the extension was promoted for our current api version
                bIsCore = UEExtensions[ExtensionIndex]->SetCore(ApiVersion);
            }

            RHI_LOG("  %s %s", bIsCore ? "*" : bFound ? "+" : "-", Extension.extensionName)
        }
    }

    /** VK_EXT_descriptor_indexing */
    class FVulkanEXTDescriptorIndexingExtension : public FVulkanDeviceExtension
    {
    public:
        explicit FVulkanEXTDescriptorIndexingExtension(FVulkanDevice* InDevice)
            : FVulkanDeviceExtension(InDevice, VK_EXT_DESCRIPTOR_INDEXING_EXTENSION_NAME, true /* bEnabledInCode */, VK_API_VERSION_1_2)
            , DescriptorIndexingFeatures()
        {}

        void PrePhysicalDeviceFeatures(VkPhysicalDeviceFeatures2KHR& PhysicalDeviceFeatures2) override
        {
            // Update the next chain of the VkPhysicalDeviceFeatures2KHR structure
            std::memset(&DescriptorIndexingFeatures, 0, sizeof(DescriptorIndexingFeatures));
            DescriptorIndexingFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DESCRIPTOR_INDEXING_FEATURES;
            AddToPNext(PhysicalDeviceFeatures2, DescriptorIndexingFeatures);
        }

        void PostPhysicalDeviceFeatures(FOptionalVulkanDeviceExtensions& ExtensionFlags) override
        {
            // Update the global flag of activated extensions (Device will be able to activate during device creation)

            bRequirementsPassed = (DescriptorIndexingFeatures.runtimeDescriptorArray == VK_TRUE) &&
                (DescriptorIndexingFeatures.descriptorBindingPartiallyBound == VK_TRUE) &&
                (DescriptorIndexingFeatures.descriptorBindingUpdateUnusedWhilePending == VK_TRUE) &&
                (DescriptorIndexingFeatures.descriptorBindingVariableDescriptorCount == VK_TRUE);

            ExtensionFlags.Activated.HasEXTDescriptorIndexing = bRequirementsPassed;
        }

        void PreCreateDevice(VkDeviceCreateInfo& DeviceCreateInfo) override
        {
            // Implementation supports this extension, request during device creation
            if (bRequirementsPassed)
            {
                AddToPNext(DeviceCreateInfo, DescriptorIndexingFeatures);
            }
        }

    private:
        // https://registry.khronos.org/vulkan/specs/latest/man/html/VkPhysicalDeviceDescriptorIndexingFeatures.html
        VkPhysicalDeviceDescriptorIndexingFeaturesEXT DescriptorIndexingFeatures;
    };
}

FOptionalVulkanDeviceExtensionProperties& FVulkanDeviceExtension::GetDeviceExtensionProperties() const
{
    const FOptionalVulkanDeviceExtensionProperties& ExtensionProperties = Device->GetOptionalExtensionProperties();
    return const_cast<FOptionalVulkanDeviceExtensionProperties&>(ExtensionProperties);
}

std::vector<VkExtensionProperties> FVulkanDeviceExtension::GetDriverSupportedDeviceExtensions(VkPhysicalDevice Gpu, const char* LayerName)
{
    uint32_t PropertyCount;
    VulkanRHI::vkEnumerateDeviceExtensionProperties(Gpu, nullptr, &PropertyCount, nullptr);
    if (PropertyCount == 0)
    {
        return std::vector<VkExtensionProperties>{};
    }

    std::vector<VkExtensionProperties> ExtensionProperties{ PropertyCount };
    VulkanRHI::vkEnumerateDeviceExtensionProperties(Gpu, nullptr, &PropertyCount, ExtensionProperties.data());

    std::sort(ExtensionProperties.begin(), ExtensionProperties.end(), [](const VkExtensionProperties& A, const VkExtensionProperties& B){ return std::strcmp(A.extensionName, B.extensionName) < 0; });
    return ExtensionProperties;
}

std::vector<VkExtensionProperties> FVulkanInstanceExtension::GetDriverSupportedInstanceExtensions(const char* LayerName)
{
    uint32_t PropertyCount;
    VulkanRHI::vkEnumerateInstanceExtensionProperties(LayerName, &PropertyCount, nullptr);
    if (PropertyCount == 0)
    {
        return std::vector<VkExtensionProperties>{};
    }

    std::vector<VkExtensionProperties> ExtensionProperties{ PropertyCount };
    VulkanRHI::vkEnumerateInstanceExtensionProperties(LayerName, &PropertyCount, ExtensionProperties.data());

    std::sort(ExtensionProperties.begin(), ExtensionProperties.end(), [](const VkExtensionProperties& A, const VkExtensionProperties& B){ return std::strcmp(A.extensionName, B.extensionName) < 0; });
    return ExtensionProperties;
}

FVulkanDeviceExtensionArray FVulkanDeviceExtension::GetUESupportedDeviceExtensions(FVulkanDevice* InDevice, uint32_t ApiVersion)
{
    FVulkanDeviceExtensionArray OutUEDeviceExtensions;

    // AutoActivated extension (will be activated if EnabledInCode is true and is supported by implementation)
    #define ADD_SIMPLE_EXTENSION(EXTENSION_NAME, ENABLED_IN_CODE, PROMOTED_VER, FLAG_SETTER) \
        OutUEDeviceExtensions.push_back(std::make_unique<FVulkanDeviceExtension>(InDevice, EXTENSION_NAME, ENABLED_IN_CODE, PROMOTED_VER, FLAG_SETTER, EExtensionActivationMode::AutoActivate))

    // ManuallyActivated extension (If supported by implementation, can be activated only by calling Extension->SetActivated())
    #define ADD_EXTERNAL_EXTENSION(EXTENSION_NAME, ENABLED_IN_CODE, PROMOTED_VER, FLAG_SETTER) \
        OutUEDeviceExtensions.push_back(std::make_unique<FVulkanDeviceExtension>(InDevice, EXTENSION_NAME, ENABLED_IN_CODE, PROMOTED_VER, FLAG_SETTER, EExtensionActivationMode::ManuallyActivate))

    // ManuallyActivated and NonEnabledInCode (If supported by implementation, requires Extension->SetActivated() to be called)
    #define ADD_CUSTOM_EXTENSION(EXTENSION_CLASS) \
        OutUEDeviceExtensions.push_back(std::make_unique<EXTENSION_CLASS>(InDevice))

    // Generic simple extensions :
    ADD_SIMPLE_EXTENSION(
        VK_KHR_SWAPCHAIN_EXTENSION_NAME,
        true /*bEnabledInCode*/,
        VULKAN_EXTENSION_NOT_PROMOTED,
        nullptr /* FlagSetterFunc */);

    // Extensions with custom classes :
    ADD_CUSTOM_EXTENSION(FVulkanEXTDescriptorIndexingExtension);

    // Add in platform specific extensions
    FVulkanPlatform::GetDeviceExtensions(InDevice, OutUEDeviceExtensions);

    // Now that all the extensions are listed, update their support flags
    FlagExtensionSupport(GetDriverSupportedDeviceExtensions(InDevice->GetPhysicalHandle()), OutUEDeviceExtensions, ApiVersion, "Device");

    #undef ADD_SIMPLE_EXTENSION
    #undef ADD_EXTERNAL_EXTENSION
    #undef ADD_CUSTOM_EXTENSION

    return OutUEDeviceExtensions;
}

FVulkanInstanceExtensionArray FVulkanInstanceExtension::GetUESupportedInstanceExtensions(uint32_t ApiVersion)
{
    FVulkanInstanceExtensionArray OutUEInstanceExtensions;

    OutUEInstanceExtensions.push_back(std::make_unique<FVulkanInstanceExtension>(VK_KHR_SURFACE_EXTENSION_NAME, true /* bEnabledInCode */, VULKAN_EXTENSION_NOT_PROMOTED));

    // Debug extensions
    OutUEInstanceExtensions.push_back(std::make_unique<FVulkanInstanceExtension>(VK_EXT_DEBUG_UTILS_EXTENSION_NAME, true /* bEnabledInCode */, VULKAN_EXTENSION_NOT_PROMOTED));

    FVulkanPlatform::GetInstanceExtensions(OutUEInstanceExtensions);

    // Now that all the extensions are listed, update their support flags
    FlagExtensionSupport(GetDriverSupportedInstanceExtensions(), OutUEInstanceExtensions, ApiVersion, "Instance");

    return OutUEInstanceExtensions;
}
