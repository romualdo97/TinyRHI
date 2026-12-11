add_library(ApplicationCore)

target_link_libraries(ApplicationCore PUBLIC Core)
if(BUILD_SHARED_LIBS)
    target_compile_definitions(ApplicationCore PRIVATE BUILD_SHARED_LIBS EXPORT_SHARED_LIB)
endif()

# For library consumers
target_sources( # Library consumers can include Public/
    ApplicationCore
    INTERFACE
    FILE_SET interfaceHeaders
    TYPE HEADERS
    BASE_DIRS Public
)

# Include files for the ApplicationCore module
target_sources(
    ApplicationCore
    PRIVATE
    FILE_SET privateHeaders
    TYPE HEADERS
    BASE_DIRS Public Private
)

target_sources(
    ApplicationCore
    PRIVATE
        Private/ApplicationCoreLogs.h
        Private/ApplicationCoreLogs.cpp

        Public/GenericPlatform/GenericApplication.h
        Private/GenericPlatform/GenericApplication.cpp

        Public/GenericPlatform/GenericPlatformApplicationMisc.h
        Private/GenericPlatform/GenericPlatformApplicationMisc.cpp

        Public/GenericPlatform/GenericWindow.h
        Private/GenericPlatform/GenericWindow.cpp

        Public/GenericPlatform/GenericWindowDefinition.h

        Public/HAL/PlatformApplicationMisc.h
)

# In DLL builds, these are done per-module, otherwise we just need one in the application
if(BUILD_SHARED_LIBS)
    target_sources(
            ApplicationCore
            PRIVATE
            Private/Generated/PerModuleInline.gen.cpp) # Overrides the global new/delete operators
endif()

if(BUILD_WINDOWS)
    target_sources(
        ApplicationCore
        PRIVATE
            Public/Windows/Resource.h # Defines how the icon will be referenced in code by windows APIs

            Public/Windows/WindowsPlatformApplicationMisc.h
            Private/Windows/WindowsPlatformApplicationMisc.cpp

            Public/Windows/WindowsApplication.h
            Private/Windows/WindowsApplication.cpp

            Public/Windows/WindowsWindow.h
            Private/Windows/WindowsWindow.cpp
    )
endif()
