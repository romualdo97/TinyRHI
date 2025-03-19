#pragma once

#ifdef _WIN32
    #define DLLEXPORT_INTERNAL __declspec(dllexport)
    #define DLLIMPORT_INTERNAL __declspec(dllimport)
#else
    #define DLLEXPORT_INTERNAL
    #define DLLIMPORT_INTERNAL
#endif

// #elif USING_MINGW
// #define DLLEXPORT __attribute__((dllexport))
// #define DLLIMPORT __attribute__((dllimport))

#ifdef BUILD_SHARED_LIBS
    #ifdef EXPORT_SHARED_LIB
        #define MODULE_API DLLEXPORT_INTERNAL // Enabled as "export" while compiling the dll project
    #else
        #define MODULE_API DLLIMPORT_INTERNAL // Enabled as "import" in the Client side for using already created dll file
    #endif
#else
    #define MODULE_API
#endif
