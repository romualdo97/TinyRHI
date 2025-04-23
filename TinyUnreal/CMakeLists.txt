cmake_minimum_required(VERSION 3.30)
project(TinyUnreal LANGUAGES CXX)

# Engine options
option(BUILD_SHARED_LIBS "Build engine using shared libraries" ON)
option(BUILD_WINDOWS "Build windows-specific code" ON)
option(BUILD_TINY_LOGGING "Build logging code, if false app won't be able to log to any console or file" ON)

# Engine
add_subdirectory(Engine/Core)
add_subdirectory(Engine/ApplicationCore)
add_subdirectory(Engine/VulkanRHI)

# Applications using TinyUnreal
option(APPS_HELLO_WINDOW "Compiles the HelloWindow application, which it is a just window" ON)
if (APPS_HELLO_WINDOW)
    add_subdirectory(Apps/HelloWindow)
endif ()
