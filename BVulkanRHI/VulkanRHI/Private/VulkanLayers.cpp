#include "../VulkanDynamicRHI.h"
#include "VulkanCommandsDirect.h"
#include <iostream>

#define KHRONOS_STANDARD_VALIDATION_LAYER_NAME	"VK_LAYER_KHRONOS_validation"

// Unreal does a lot of fancy and modular stuff for instance-level and device-level layers (device-level is deprecated now by vulkan)
// one of the interesting layers is the -vktrace, ignoring for now and just enabling default validation layers, but consider
// unreal implementation for more info on industry standard workflows and good practices

// Also note that unreal has to do much more work here as it ask Plugins and Platform for layers

std::vector<VkLayerProperties> EnumerateInstanceLayers()
{
    uint32_t Count;
    VulkanRHI::vkEnumerateInstanceLayerProperties(&Count, nullptr);

    if (!Count)
    {
        return std::vector<VkLayerProperties>{};
    }

    std::vector<VkLayerProperties> LayerProperties{ Count };
    VulkanRHI::vkEnumerateInstanceLayerProperties(&Count, LayerProperties.data());
    return LayerProperties;
}

bool IsLayerSupported(const char* LayerName, const std::vector<VkLayerProperties>& SupportedLayers)
{
    for (const VkLayerProperties& SupportedLayer : SupportedLayers)
    {
        if (strcmp(SupportedLayer.layerName, LayerName) != 0)
        {
            return true;
        }
    }

    return false;
}

std::vector<const char*> GetDebugLayers()
{
    std::vector<const char*> OutLayers;
    
#if VULKAN_HAS_DEBUGGING_ENABLED
    OutLayers.push_back(KHRONOS_STANDARD_VALIDATION_LAYER_NAME);
#endif
    
    return OutLayers;    
}

// ReSharper disable once CppMemberFunctionMayBeStatic
std::vector<const char*> FVulkanDynamicRHI::SetupInstanceLayers()
{
    std::vector<const char*> ValidLayers;

    const std::vector<VkLayerProperties> SupportedLayers = EnumerateInstanceLayers();
    const std::vector<const char*> RequestedLayers = GetDebugLayers();
    for (const char* LayerName : RequestedLayers)
    {
        if (IsLayerSupported(LayerName, SupportedLayers))
        {
            ValidLayers.push_back(LayerName);
        }
        else
        {
            std::cerr << "Layer " << LayerName << " Is not available for activation" << std::endl;
        }
    }

    return ValidLayers;
}
