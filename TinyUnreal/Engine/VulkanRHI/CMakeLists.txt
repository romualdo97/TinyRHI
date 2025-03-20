add_library(VulkanRHI)

# Source files for the VulkanRHI module
target_sources( # Everything from Public/ and Private/ can be included privately
    VulkanRHI
    PRIVATE
    FILE_SET privateHeaders
    TYPE HEADERS
    BASE_DIRS Public Private

    FILES
        Public/VulkanDynamicRHI.h
)
target_sources( # Everything from Public/ and Private/ can be included privately
    VulkanRHI
    PRIVATE
    FILE_SET privateSources
    TYPE CXX_MODULES
    BASE_DIRS Private
)

# For library consumers
target_sources( # Library consumers can include Public/
    VulkanRHI
    INTERFACE
    FILE_SET interfaceHeaders
    TYPE HEADERS
    BASE_DIRS Public
)

# Includes
#target_include_directories(VulkanRHI PRIVATE Public) # Private/ folder can include Public/
#target_include_directories(VulkanRHI INTERFACE Public) # Library consumers can include Public/

# Look for the VulkanSDK
find_package(Vulkan REQUIRED)
if(Vulkan_FOUND)
    target_link_libraries(VulkanRHI PRIVATE Vulkan::Headers)
endif()

# Link VulkanRHI to TinyUnrealCompilerFlags
target_link_libraries(VulkanRHI PUBLIC TinyUnrealCompilerFlags Core)

# Define the symbol stating we are using the declspec(dllexport) when building
if(BUILD_SHARED_LIBS)
    target_compile_definitions(VulkanRHI PRIVATE "BUILD_SHARED_LIBS" "EXPORT_SHARED_LIB")
endif()

message(${CMAKE_CXX_COMPILER_ID})
