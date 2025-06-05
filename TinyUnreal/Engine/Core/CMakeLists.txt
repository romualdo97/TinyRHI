add_library(Core
        Public/Templates/UnrealTypeTraits.h
        Public/Templates/AndOrNot.h)

# Specify the C++ standard for the entire project
target_compile_features(Core
    PRIVATE cxx_std_20
    INTERFACE cxx_std_20
)

if(BUILD_TINY_LOGGING)
    target_compile_definitions(Core
        PRIVATE ENABLE_TINY_LOGGING
        INTERFACE ENABLE_TINY_LOGGING
    )
endif()

if(BUILD_SHARED_LIBS)
    target_compile_definitions(Core PRIVATE BUILD_SHARED_LIBS EXPORT_SHARED_LIB)
endif()

target_sources(
    Core
    INTERFACE
    FILE_SET interfaceHeaders
    TYPE HEADERS
    BASE_DIRS Public
)

target_sources(
    Core
    PRIVATE
    FILE_SET privateHeaders
    TYPE HEADERS
    BASE_DIRS Public Private
)
target_sources(
    Core
    PRIVATE
        Private/CoreLogs.cpp
        Private/CoreGlobals.cpp
        Private/Utf8String.cpp
        Private/Misc/CommandLine.cpp
        Private/Misc/Parse.cpp
        Private/Logging/Log.cpp
        Private/GenericPlatform/GenericPlatformMemory.cpp
        Private/HAL/TinyUnrealMemory.cpp
)

# Make Win32 to use unicode APIs
# https://www.codeproject.com/Articles/2995/The-Complete-Guide-to-Cplusplus-Strings-Part-I-Win
if(BUILD_WINDOWS)
    target_compile_definitions(Core
        PRIVATE     BUILD_WINDOWS UNICODE _UNICODE
        INTERFACE   BUILD_WINDOWS UNICODE _UNICODE
    )
    target_sources(
        Core
        PRIVATE
            Private/Windows/WindowsPlatformTLS.cpp
            Private/Windows/WindowsPlatformMemory.cpp
            Private/Microsoft/MicrosoftPlatformMath.cpp
    )
endif()

