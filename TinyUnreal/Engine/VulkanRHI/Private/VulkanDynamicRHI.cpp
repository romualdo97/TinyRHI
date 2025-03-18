#include <iostream>
#include <VulkanDynamicRHI.h>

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
    std::cout << "Hello World!\n";
}
