#pragma once

// #if USING_MINGW
    // #define DLLEXPORT_INTERNAL __attribute__((dllexport))
    // #define DLLIMPORT_INTERNAL __attribute__((dllimport))
// #else

#ifdef _WIN32
    #define DLLEXPORT_INTERNAL __declspec(dllexport)
    #define DLLIMPORT_INTERNAL __declspec(dllimport)
#else
    #define DLLEXPORT_INTERNAL
    #define DLLIMPORT_INTERNAL
#endif

#ifdef BUILD_SHARED_LIBS
    #ifdef EXPORT_SHARED_LIB
        #define MODULE_API DLLEXPORT_INTERNAL // Enabled as "export" while compiling the dll project
    #else
        #define MODULE_API DLLIMPORT_INTERNAL // Enabled as "import" in the Client side for using already created dll file
    #endif
#else
    #define MODULE_API
#endif
