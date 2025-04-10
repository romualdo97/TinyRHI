add_library(Core INTERFACE Public/Platform.h)
target_include_directories(Core INTERFACE Public)

# Specify the C++ standard for the entire project
target_compile_features(Core INTERFACE cxx_std_20)

# Make Win32 to use unicode APIs
# https://www.codeproject.com/Articles/2995/The-Complete-Guide-to-Cplusplus-Strings-Part-I-Win
if(BUILD_WINDOWS)
    target_compile_definitions(Core INTERFACE BUILD_WINDOWS UNICODE _UNICODE)
endif()