add_library(Core)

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

# Adding this allows include files to be added using ""
target_sources(
    Core
    PRIVATE
    FILE_SET privateHeaders
    TYPE HEADERS
    BASE_DIRS Public Private
)

# Listing all .h and .cpp otherwise CLion intellisense is dumb
target_sources(
    Core
    PRIVATE
        Public/Platform.h

        Public/Utf8String.h
        Private/Utf8String.cpp

        Public/CoreLogs.h
        Private/CoreLogs.cpp

        Public/CoreGlobals.h
        Private/CoreGlobals.cpp

        Public/Misc/CommandLine.h
        Private/Misc/CommandLine.cpp

        Public/Misc/Parse.h
        Private/Misc/Parse.cpp

        Public/Logging/Log.h
        Private/Logging/Log.cpp

        Public/GenericPlatform/GenericPlatformMemory.h
        Private/GenericPlatform/GenericPlatformMemory.cpp

        Public/GenericPlatform/GenericPlatformTLS.h
        Public/GenericPlatform/GenericPlatformMath.h

        Public/HAL/TinyUnrealMemory.h
        Private/HAL/TinyUnrealMemory.cpp

        Private/HAL/Allocators/CachedOSPageAllocator.cpp
        Public/HAL/Allocators/CachedOSPageAllocator.h

        Public/HAL/MemoryBase.h
        Public/HAL/MallocBinnedCommonUtils.h

        Public/HAL/MallocBinnedCommon.h
        Private/HAL/MallocBinnedCommon.cpp

        Public/HAL/MallocBinned2.h
        Private/HAL/MallocBinned2.cpp

        Public/HAL/PlatformTLS.h
        Public/HAL/PlatformMemory.h
        Public/HAL/PlatformAtomics.h
        Public/HAL/PlatformMath.h
        
        Public/Templates/UnrealTypeTraits.h
        Public/Templates/AndOrNot.h
        Public/Templates/MemoryOps.h
        Public/Templates/AlignmentTemplates.h
        
        Public/Math/UnrealMathUtility.h
        
        # Threading
        Public/GenericPlatform/GenericPlatformAffinity.h
        Public/GenericPlatform/GenericPlatformProcess.h
        Public/HAL/PlatformAffinity.h
        Public/HAL/ThreadManager.h
        Public/HAL/RunnableThread.h
        Public/HAL/Runnable.h
        Public/HAL/Event.h
        Public/HAL/PlatformProcess.h
        Public/HAL/ThreadingBase.h
        Private/HAL/ThreadingBase.cpp
)

if(BUILD_WINDOWS)
    target_compile_definitions(Core
        PRIVATE     PLATFORM_WINDOWS PLATFORM_DESKTOP
        INTERFACE   PLATFORM_WINDOWS PLATFORM_DESKTOP
    )

    # Make Win32 to use unicode APIs
    # https://www.codeproject.com/Articles/2995/The-Complete-Guide-to-Cplusplus-Strings-Part-I-Win
    target_compile_definitions(Core
        PRIVATE     UNICODE _UNICODE
        INTERFACE   UNICODE _UNICODE
    )

    target_sources(
        Core
        PRIVATE
            Public/Windows/WindowsPlatformTLS.h
            Private/Windows/WindowsPlatformTLS.cpp

            Public/Windows/WindowsPlatformMemory.h
            Private/Windows/WindowsPlatformMemory.cpp

            Public/Windows/WindowsPlatformAtomics.h

            Public/Microsoft/MicrosoftPlatformMath.h
            Private/Microsoft/MicrosoftPlatformMath.cpp

            # Threading
            Public/Windows/WindowsPlatformAffinity.h # Not really used, added just to outline Unreal way
            Private/Microsoft/MicrosoftRunnableThread.h
            Private/Windows/WindowsRunnableThread.h # just includes MicrosoftRunnableThread.h as in Unreal
            Private/Windows/WindowsRunnableThread.cpp
            Private/Windows/WindowsEvent.h
            Public/Windows/WindowsPlatformProcess.h
            Private/Windows/WindowsPlatformProcess.cpp
    )
endif()

# Common definitions
target_compile_definitions(Core
    PRIVATE     PLATFORM_64BITS
    INTERFACE   PLATFORM_64BITS
)

add_subdirectory(Tests)