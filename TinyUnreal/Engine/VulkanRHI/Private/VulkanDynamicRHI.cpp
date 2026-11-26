#include <iostream>
#include <VulkanDynamicRHI.h>
#include <SomethingElse.h>
#include <Nested/SomethingNested.h>
// #include <vulkan/vulkan.h>
#include "PrivateHeader.h"

void ImFreeFunction()
{
    std::cout << "I'm free function!\n";
}

void FVulkanRHI::Bar()
{
    std::cout << "I'm bar function!\n";
}

void FVulkanRHI::SayHello()
{
    //std::cout << "Hello World! Calling Vulkan macro: " << VK_API_VERSION_MAJOR(3223434323423432414) << "\n";
}

