cmake_minimum_required(VERSION 3.30)
project(TinyUnreal LANGUAGES CXX)

# Specify the C++ standard for the entire project
add_library(TinyUnrealCompilerFlags INTERFACE)
target_compile_features(TinyUnrealCompilerFlags INTERFACE cxx_std_20)

# Engine options
option(BUILD_SHARED_LIBS "Build engine using shared libraries" ON)
option(BUILD_WINDOWS "Build windows-specific code" ON)

# Engine
add_subdirectory(Engine/Core)
add_subdirectory(Engine/ApplicationCore)
add_subdirectory(Engine/VulkanRHI)

# Applications using TinyUnreal
option(APPS_HELLO_WORLD "Compiles the HelloWorld application, which is a window, an a couple of images in screen" ON)
if (APPS_HELLO_WORLD)
    add_subdirectory(Apps/HelloWorld)
endif ()

option(APPS_TEMPORAL_PROJECT "Compiles the TemporalProject, just a main, nothing else" ON)
if (APPS_TEMPORAL_PROJECT)
    add_subdirectory(Apps/TemporalProject)
endif ()
