add_library(VulkanRHI
        Public/VulkanDynamicRHI.h
        Private/VulkanDynamicRHI.cpp)

# Includes
target_include_directories(VulkanRHI PRIVATE Public) # Private/ folder can include Public/
target_include_directories(VulkanRHI INTERFACE Public) # Library consumers can include Public/

# Link VulkanRHI to TinyUnrealCompilerFlags
target_link_libraries(VulkanRHI PUBLIC TinyUnrealCompilerFlags)
set_target_properties(VulkanRHI PROPERTIES LINKER_LANGUAGE CXX)

# Define the symbol stating we are using the declspec(dllexport) when building
if(BUILD_SHARED_LIBS)
    target_compile_definitions(VulkanRHI PRIVATE "BUILD_SHARED_LIBS" "VULKANRHI_API_EXPORT")
endif()

message(${CMAKE_CXX_COMPILER_ID})
