add_library(ApplicationCore)

target_link_libraries(ApplicationCore PUBLIC TinyUnrealCompilerFlags Core)
if(BUILD_SHARED_LIBS)
    target_compile_definitions(ApplicationCore PRIVATE "BUILD_SHARED_LIBS" "EXPORT_SHARED_LIB")
endif()

# Source files for the VulkanRHI module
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
        Private/GenericPlatform/GenericApplication.cpp
        Private/GenericPlatform/GenericPlatformApplicationMisc.cpp
        Private/GenericPlatform/GenericWindow.cpp
)

if(BUILD_WINDOWS)
    target_compile_definitions(ApplicationCore PRIVATE "BUILD_WINDOWS")
    target_sources(
        ApplicationCore
        PRIVATE
            Private/Windows/WindowsPlatformApplicationMisc.cpp
            Private/Windows/WindowsApplication.cpp
            Private/Windows/WindowsWindow.cpp
    )
endif()

# For library consumers
target_sources( # Library consumers can include Public/
    ApplicationCore
    INTERFACE
    FILE_SET interfaceHeaders
    TYPE HEADERS
    BASE_DIRS Public
)