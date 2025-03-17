#pragma once

#include "VulkanDevice.h"
#include <functional>
#include <vector>

class FVulkanDevice;
struct FOptionalVulkanDeviceExtensionProperties;

#define VULKAN_EXTENSION_NOT_PROMOTED UINT32_MAX

/** Tracks if a supported extension should be enabled. Romu: this enum is defined as a nested type in unreal code */
enum class EExtensionActivationMode : uint8_t
{
    // If the extension is enabled in code and supported by the driver, it will automatically get used.
    AutoActivate,

    // The extension will not be used unless SetActivated() is called in the extension.  
    // Can be used to add engine support for an extension, but not use it by default unless externally requested.
    // Useful for extensions only activated by plugins, or only present when a certain layer is loaded.
    ManuallyActivate
};

class FVulkanExtensionBase // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
    FVulkanExtensionBase(
        const char* InExtensionName,
        bool InEnabledInCode,
        uint32_t InPromotedVersion,
        EExtensionActivationMode InActivation)
        : ExtensionName(InExtensionName)
        , PromotedVersion(InPromotedVersion)
        , bEnabledInCode(InEnabledInCode)
        , bSupported(false)
        , bActivated(InActivation == EExtensionActivationMode::AutoActivate)
        , bCore(false)
    {}

    virtual ~FVulkanExtensionBase() = default;

    void SetSupported() { bSupported = true; }
    void SetActive() { bActivated = true; }
    bool SetCore(uint32_t ApiVersion) { return bCore = ApiVersion > PromotedVersion; }

    const char* GetExtensionName() const { return ExtensionName; }
    bool IsEnabled() const { return bEnabledInCode; }
    bool IsSupported() const { return bSupported; }
    bool IsCore() const { return bCore; }

    bool InUse() const { return bEnabledInCode && bSupported && bActivated; }

    
    template <typename ExtensionType>
    static int32_t FindExtension(const std::vector<std::unique_ptr<ExtensionType>>& UEExtensions, const char* ExtensionName)
    {
        for (size_t Index = 0; Index < UEExtensions.size(); ++Index)
        {
            if (!std::strcmp(UEExtensions[Index]->GetExtensionName(), ExtensionName))
            {
                return static_cast<int32_t>(Index);
            }
        }
        return -1;
    }
    
protected:
    // Name of the extension as a null terminated c string 
    const char* ExtensionName;

    // Extension was promoted to core vulkan in this version
    uint32_t PromotedVersion;

    // Extension is enabled in code if the VULKAN_SUPPORTS_* define is TRUE in VulkanConfiguration.h or Vulkan*Platform.h.
    bool bEnabledInCode;

    // Signals if the extension is support by the driver of the device being used (evaluated at runtime).
    bool bSupported;

    // Signals if the runtime currently wants this extension to be loaded.
    bool bActivated;

    // Signals if the extension has been promoted to core Vulkan for the current instance version
    bool bCore;
};

class FVulkanDeviceExtension : public FVulkanExtensionBase
{
public:
    /** Get device extensions that we will try to enable */
    static FVulkanDeviceExtensionArray GetUESupportedDeviceExtensions(FVulkanDevice* InDevice, uint32_t ApiVersion);

    /** Get a list of extensions supported by the device */
    static std::vector<VkExtensionProperties> GetDriverSupportedDeviceExtensions(VkPhysicalDevice Gpu, const char* LayerName = nullptr);

    FVulkanDeviceExtension(
        FVulkanDevice* InDevice,
        const char* InExtensionName,
        bool InEnabledInCode,
        uint32_t InPromotedVersion = VULKAN_EXTENSION_NOT_PROMOTED,
        std::function<void(FOptionalVulkanDeviceExtensions& ExtensionFlags)>&& InFlagSetter = nullptr,
        EExtensionActivationMode InActivation = EExtensionActivationMode::AutoActivate)
        : FVulkanExtensionBase(InExtensionName, InEnabledInCode, InPromotedVersion, InActivation)
        , Device(InDevice)
        , bRequirementsPassed(true)
        , FlagSetter(std::move(InFlagSetter))
    {}

    /** Callback called before we fetch device limits */
    virtual void PrePhysicalDeviceProperties(VkPhysicalDeviceProperties2KHR& PhysicalDeviceProperties2) {}

    /** Callback called after we fetched device limits */
    virtual void PostPhysicalDeviceProperties() {}

    /** Callback called before we fetch device features */
    virtual void PrePhysicalDeviceFeatures(VkPhysicalDeviceFeatures2KHR& PhysicalDeviceFeatures2) {}

    /** Callback called after we fetched device features */
    virtual void PostPhysicalDeviceFeatures(FOptionalVulkanDeviceExtensions& ExtensionFlags)
    {
        // Romu: This FlagSetter function is the unreal way to decide if we should update FOptionalVulkanDeviceExtensions
        // or FOptionalVulkanInstanceExtensions, maybe a better approach is template specialization,
        // moreover FOptionalVulkanInstanceExtensions is not really used on latest engine version.
        if (FlagSetter)
        {
            FlagSetter(ExtensionFlags);
        }
    }

    /** Callback called just before we create the vulkan device  */
    virtual void PreCreateDevice(VkDeviceCreateInfo& DeviceCreateInfo) {}

    // Holds extensions requested externally (e.g. plugins)
    // static TArray<const char*> ExternalExtensions; // Unreal uses this to track the extensions requested from plugins

protected:
    FOptionalVulkanDeviceExtensionProperties& GetDeviceExtensionProperties() const;

    FVulkanDevice* Device;

    // Signals that this extension has passed any specific feature and/or property requirements
    bool bRequirementsPassed;

    std::function<void(FOptionalVulkanDeviceExtensions& ExtensionFlags)> FlagSetter;
};

class FVulkanInstanceExtension : public FVulkanExtensionBase
{
public:
    FVulkanInstanceExtension(
        const char* InExtensionName,
        bool InEnabledInCode,
        uint32_t InPromotedVersion = VULKAN_EXTENSION_NOT_PROMOTED,
        std::function<void(FOptionalVulkanInstanceExtensions& ExtensionFlags)>&& InFlagSetter = nullptr,
        EExtensionActivationMode InActivation = EExtensionActivationMode::AutoActivate)
        : FVulkanExtensionBase(InExtensionName, InEnabledInCode, InPromotedVersion, InActivation)
        , FlagSetter(std::move(InFlagSetter))
    {}

    static FVulkanInstanceExtensionArray GetUESupportedInstanceExtensions(uint32_t ApiVersion);
    static std::vector<VkExtensionProperties> GetDriverSupportedInstanceExtensions(const char* LayerName = nullptr);

    /** Callback called just before we create the vulkan instance  */
    virtual void PreCreateInstance(VkInstanceCreateInfo& CreateInfo, FOptionalVulkanInstanceExtensions& ExtensionFlags)
    {
        if (FlagSetter)
        {
            FlagSetter(ExtensionFlags);
        }
    }

    // Holds extensions requested externally (e.g. plugins)
    // static TArray<const ANSICHAR*> ExternalExtensions; // Romu: Leaving for visibility

protected:
    std::function<void(FOptionalVulkanInstanceExtensions& ExtensionFlags)> FlagSetter;
};

// Helper FlagSetter for Device extensions that will update the FOptionalVulkanDeviceExtensions structure
#define DEVICE_EXT_FLAG_SETTER(FLAG_NAME) [](FOptionalVulkanDeviceExtensions& ExtensionFlags) { ExtensionFlags.FLAG_NAME = 1; }

// Helper FlagSetter for Instance extensions that will update the FOptionalVulkanInstanceExtensions structure
#define INSTANCE_EXT_FLAG_SETTER(FLAG_NAME) [](FOptionalVulkanInstanceExtensions& ExtensionFlags) { ExtensionFlags.FLAG_NAME = 1; }
