add_executable(HelloWindow)

target_sources(
    HelloWindow
    PRIVATE
        HelloWindow.rc
        main.cpp
)

# link dependencies
target_link_libraries(HelloWindow PRIVATE ApplicationCore VulkanRHI)

# MinGW runtime library and std library implementation
# https://gcc.gnu.org/onlinedocs/gccint/Libgcc.html
# https://gcc.gnu.org/onlinedocs/gcc-12.3.0/gcc/Link-Options.html
# https://stackoverflow.com/questions/40676193/what-is-libc-and-libstdc
#if (${CMAKE_CXX_COMPILER_ID} STREQUAL GNU)
#    target_link_options(HelloWindow PRIVATE -static -static-libgcc -static-libstdc++)
#elseif (${CMAKE_CXX_COMPILER_ID} STREQUAL MSVC)
#    target_link_options(HelloWindow PRIVATE -static -static-libgcc -static-libstdc++)
#endif()

# Copy dependency DLLs into the exe folder
# https://stackoverflow.com/questions/6594796/how-do-i-make-cmake-output-into-a-bin-dir
add_custom_command(TARGET HelloWindow POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy -t $<TARGET_FILE_DIR:HelloWindow> $<TARGET_RUNTIME_DLLS:HelloWindow>
    COMMAND_EXPAND_LISTS)
add_custom_command(TARGET HelloWindow POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy -t $<TARGET_FILE_DIR:HelloWindow> ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS}
    COMMAND_EXPAND_LISTS)

# How to copy DLL files into the same folder as the executable using CMake?
# https://stackoverflow.com/questions/10671916/how-to-copy-dll-files-into-the-same-folder-as-the-executable-using-cmake
install(
    FILES
    $<TARGET_RUNTIME_DLLS:HelloWindow>
    TYPE BIN)
install(
    TARGETS
    HelloWindow)
