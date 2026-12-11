add_library(VulkanRHI)

#set_target_properties(VulkanRHI PROPERTIES LINKER_LANGUAGE CXX)

# Link dependencies
target_link_libraries(VulkanRHI PUBLIC Core)

# Look for the VulkanSDK
#find_package(Vulkan REQUIRED)
#if(Vulkan_FOUND)
#    target_link_libraries(VulkanRHI PRIVATE Vulkan::Headers)
#endif()

# Define the symbol stating we are using the declspec(dllexport) when building
if(BUILD_SHARED_LIBS)
    target_compile_definitions(VulkanRHI PRIVATE BUILD_SHARED_LIBS EXPORT_SHARED_LIB)
endif()

# For library consumers
target_sources( # Library consumers can include Public/
    VulkanRHI
    INTERFACE
    FILE_SET interfaceHeaders
    TYPE HEADERS
    BASE_DIRS Public
)

# Source files for the VulkanRHI module
target_sources( # Everything from Public/ and Private/ can be included privately
    VulkanRHI
    PRIVATE
    FILE_SET privateHeaders
    TYPE HEADERS
    BASE_DIRS Public Private
)
target_sources(
    VulkanRHI
    PRIVATE
        Public/VulkanDynamicRHI.h
        Private/VulkanDynamicRHI.cpp

        # Just for fun, should delete
        Private/PrivateHeader.h
        Public/Nested/SomethingNested.h
        Public/SomethingElse.h
)

