cmake_minimum_required(VERSION 3.30)
project(TinyUnreal LANGUAGES CXX)

# Set default directories for installations
# https://discourse.cmake.org/t/changing-output-directories/8829/2
set(CMAKE_INSTALL_BINDIR Binaries)
set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION Binaries)

# List runtime libraries for later copy or install
# https://stackoverflow.com/questions/12995166/how-can-i-install-gcc-runtime-libraries-with-cmake
if(MINGW)
    cmake_path(GET CMAKE_CXX_COMPILER PARENT_PATH Mingw_Path)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS ${Mingw_Path}/libstdc++-6.dll ${Mingw_Path}/libwinpthread-1.dll ${Mingw_Path}/libgcc_s_seh-1.dll)
endif(MINGW)
include(InstallRequiredSystemLibraries)

# List runtime libraries for installation
install(
    PROGRAMS
    ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS}
    TYPE BIN
    COMPONENT System)

# Download GoogleTests https://google.github.io/googletest/quickstart-cmake.html
option(BUILD_TESTS "Should compile tests?" ON)
if (BUILD_TESTS)
    enable_testing() # Allows `ctest` cmd to be roon on the directory where the project was generated
    include(FetchContent)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE) # For Windows: Prevent overriding the parent project's compiler/linker settings
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE) # By default don't install Google Test when installing this project
    FetchContent_MakeAvailable(googletest)
endif ()

# Engine options
option(BUILD_SHARED_LIBS "Build engine using shared libraries" ON)
option(BUILD_WINDOWS "Build windows-specific code" ON)
option(BUILD_TINY_LOGGING "Build logging code, if false app won't be able to log to any console or file" ON)

# Engine
add_subdirectory(Engine/Core)
add_subdirectory(Engine/ApplicationCore)
add_subdirectory(Engine/VulkanRHI)

# Applications using TinyUnreal
option(APPS_HELLO_WINDOW "Compiles the HelloWindow application, which is just a window" ON)
if (APPS_HELLO_WINDOW)
    add_subdirectory(Apps/HelloWindow)
endif ()
