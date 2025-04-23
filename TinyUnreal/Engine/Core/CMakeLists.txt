add_library(Core)

# Specify the C++ standard for the entire project
target_compile_features(Core INTERFACE cxx_std_20)

target_compile_definitions(Core PRIVATE INTERFACE ENABLE_TINY_LOGGING)
if(BUILD_SHARED_LIBS)
    target_compile_definitions(Core PRIVATE BUILD_SHARED_LIBS EXPORT_SHARED_LIB)
endif()

target_sources(
    Core
    INTERFACE
    FILE_SET interfaceHeaders
    TYPE HEADERS
    BASE_DIRS Public)

target_sources(
    Core
    PRIVATE
    FILE_SET privateHeaders
    TYPE HEADERS
    BASE_DIRS Public Private)
target_sources(
    Core
    PRIVATE
        Private/CoreGlobals.cpp
        Private/Utf8String.cpp
        Private/Misc/CommandLine.cpp
        Private/Misc/Parse.cpp
        Private/Logging/Log.cpp
)

# Make Win32 to use unicode APIs
# https://www.codeproject.com/Articles/2995/The-Complete-Guide-to-Cplusplus-Strings-Part-I-Win
if(BUILD_WINDOWS)
    target_compile_definitions(Core INTERFACE BUILD_WINDOWS UNICODE _UNICODE)
endif()

