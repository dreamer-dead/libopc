include(FetchContent)

FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

# Prevent GoogleTest from overriding the parent project's CRT settings on Windows.
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(googletest)

add_executable(libopc_tests
    test_main.cpp
    test_utils.cpp
    test_opc_com.cpp
    test_com_integration.cpp
)

target_include_directories(libopc_tests
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_link_libraries(libopc_tests
    PRIVATE
        libopc
        GTest::gtest
)

include(GoogleTest)
gtest_discover_tests(libopc_tests)

if(LIBOPC_BUILD_LIVE_TESTS)
    add_executable(libopc_live_tests
        test_main.cpp
        test_live_server.cpp
    )

    target_link_libraries(libopc_live_tests
        PRIVATE
            libopc
            GTest::gtest
    )
endif()
