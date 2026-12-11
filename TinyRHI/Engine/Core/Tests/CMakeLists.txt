if (BUILD_TESTS)
    # https://google.github.io/googletest/quickstart-cmake.html
    add_executable(
        CoreTests
        Containers/LockFreeListTest.cpp
        HAL/MallocBinned2Tests.cpp
        HAL/PlatformAtomicsTests.cpp
        HAL/RunnableThreadTests.cpp
        Math/UnrealMathUtilityTests.cpp
        Templates/TemplatesTests.cpp
    )

    target_link_libraries(
        CoreTests
        PRIVATE
        GTest::gtest_main
        Core
    )

    add_custom_command(TARGET CoreTests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy -t $<TARGET_FILE_DIR:CoreTests> $<TARGET_RUNTIME_DLLS:CoreTests>
        COMMAND_EXPAND_LISTS)

    add_custom_command(TARGET CoreTests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy -t $<TARGET_FILE_DIR:CoreTests> ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS}
        COMMAND_EXPAND_LISTS)

    include(GoogleTest)
    gtest_discover_tests(CoreTests)
endif ()