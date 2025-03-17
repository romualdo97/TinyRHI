#include <iostream>
#include <VulkanDynamicRHI.h>

int main()
{
    auto lang = "C++";
    std::cout << "Hello and welcome to " << lang << "!\n";

    ImFreeFunction();

    FVulkanRHI VulkanRHI;
    VulkanRHI.SayHello();

    for (int i = 1; i <= 5; i++)
    {
        std::cout << "i = " << i << std::endl;
    }

    return 0;
}
