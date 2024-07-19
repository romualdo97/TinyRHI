#pragma once

#include "../VulkanThirdParty.h"
#include <cstdint>

class FVulkanDevice;

class FVulkanQueue // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
    FVulkanQueue(FVulkanDevice* InDevice, uint32_t InFamilyIndex);
    ~FVulkanQueue();
    
    uint32_t GetFamilyIndex() const
    {
        return FamilyIndex;
    }

    uint32_t GetQueueIndex() const
    {
        return QueueIndex;
    }
    
    VkQueue GetHandle() const
    {
        return Queue;
    }

private:
    VkQueue Queue;
    uint32_t FamilyIndex;
    uint32_t QueueIndex;
    FVulkanDevice* Device;
};
