#pragma once

#ifdef _WIN32
#define DLLEXPORT __declspec(dllexport)
#define DLLIMPORT __declspec(dllimport)
// #elif USING_MINGW
// #define DLLEXPORT __attribute__((dllexport))
// #define DLLIMPORT __attribute__((dllimport))
#endif

#ifdef BUILD_SHARED_LIBS
    #ifdef VULKANRHI_API_EXPORT
        #define VULKANRHI_API DLLEXPORT // Enabled as "export" while compiling the dll project
    #else
        #define VULKANRHI_API DLLIMPORT // Enabled as "import" in the Client side for using already created dll file
    #endif
#else
    #define VULKANRHI_API
#endif

VULKANRHI_API void ImFreeFunction();

class FVulkanRHI
{
public:
    VULKANRHI_API void Bar();
    VULKANRHI_API void SayHello();
};