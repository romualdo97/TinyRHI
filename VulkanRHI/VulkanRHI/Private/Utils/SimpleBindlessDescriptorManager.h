#pragma once

class FVulkanDevice;

class FSimpleBindlessDescriptorManager
{
public:
    FSimpleBindlessDescriptorManager(FVulkanDevice* InDevice);

private:

    FVulkanDevice* Device;
};
