#pragma once

#ifdef _WIN32
    #ifdef VULKANRHI_API_EXPORT
        /*Enabled as "export" while compiling the dll project*/
        #define VULKANRHI_API __declspec(dllexport)
    #else
        /*Enabled as "import" in the Client side for using already created dll file*/
        #define VULKANRHI_API __declspec(dllimport)
    #endif
#else
    #define VULKANRHI_API
#endif

void ImFreeFunction();

class FVulkanRHI
{
public:
    void SayHello();
};