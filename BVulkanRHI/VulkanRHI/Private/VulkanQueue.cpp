#include "VulkanQueue.h"
#include "VulkanCommandsDirect.h"
#include "VulkanDevice.h"
#include <cassert>

FVulkanQueue::FVulkanQueue(FVulkanDevice* InDevice, uint32_t InFamilyIndex)
    : Queue(VK_NULL_HANDLE)
    , FamilyIndex(InFamilyIndex)
    , QueueIndex(0)
    , Device(InDevice)
{
    VulkanRHI::vkGetDeviceQueue(InDevice->GetInstanceHandle(), FamilyIndex, QueueIndex, &Queue);
}

FVulkanQueue::~FVulkanQueue()
{
    assert(Device);
}
