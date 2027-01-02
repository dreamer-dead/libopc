cmake_minimum_required(VERSION 3.20)

project(libopc LANGUAGES C CXX)

if(NOT WIN32)
    message(FATAL_ERROR "libopc is a Win32/COM library and can only be built on Windows.")
endif()

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR
        "libopc currently targets 32-bit Windows (Win32/x86) due to Win32 MIDL stubs and 32-bit OPCHANDLE. "
        "Configure CMake with '-A Win32'."
    )
endif()

option(LIBOPC_BUILD_TESTS "Build libopc unit tests" ON)
option(LIBOPC_BUILD_LIVE_TESTS "Build live OPC DA server integration tests" OFF)
option(LIBOPC_ENABLE_CLANG_TIDY "Run clang-tidy during build" OFF)
option(LIBOPC_ENABLE_DEBUG_LOG "Enable debug console logging" OFF)

add_library(libopc STATIC
    src/idl/opccomn_i.c
    src/idl/opcda_i.c
    src/idl/OpcEnum_i.c
    src/opc_client.cpp
    src/opc_data_callback.cpp
    src/opc_exception.cpp
    src/opc_group.cpp
    src/opc_host.cpp
    src/opc_item.cpp
    src/opc_local_host.cpp
    src/opc_remote_host.cpp
    src/opc_server.cpp
)

target_include_directories(libopc
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_definitions(libopc
    PUBLIC
        _WIN32_DCOM
        WIN32_LEAN_AND_MEAN
    PRIVATE
        _LIB
        $<$<BOOL:${LIBOPC_ENABLE_DEBUG_LOG}>:LIBOPC_DEBUG_LOG=1>
)

target_compile_features(libopc PUBLIC cxx_std_17)

if(MSVC)
    target_compile_options(libopc PRIVATE /W3)
endif()

target_link_libraries(libopc
    PUBLIC
        ole32
        oleaut32
        advapi32
)

set_target_properties(libopc PROPERTIES
    DEBUG_POSTFIX "d"
)

if(LIBOPC_ENABLE_CLANG_TIDY)
    find_program(CLANG_TIDY_EXE NAMES clang-tidy REQUIRED)
    set_target_properties(libopc PROPERTIES
        CXX_CLANG_TIDY "${CLANG_TIDY_EXE};--extra-arg=--target=i686-pc-windows-msvc;--extra-arg=/D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH;--extra-arg=-Xclang;--extra-arg=-fexceptions;--extra-arg=-Xclang;--extra-arg=-fcxx-exceptions"
    )
endif()

if(LIBOPC_BUILD_TESTS)
    include(CTest)
    if(BUILD_TESTING)
        add_subdirectory(tests)
    endif()
endif()
