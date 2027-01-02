cmake_minimum_required(VERSION 3.20)

project(lightopc_sample LANGUAGES C CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "lightopc_sample must be built for Win32 (x86). Configure with '-A Win32'.")
endif()

set(LIGHTOPC_ROOT "" CACHE PATH "Path to DCOM_OPCExample_VS2015 directory")
if(NOT EXISTS "${LIGHTOPC_ROOT}/LightOPC/sample.cpp")
    message(FATAL_ERROR "LIGHTOPC_ROOT must point to DCOM_OPCExample_VS2015 (missing LightOPC/sample.cpp)")
endif()

set(LIGHTOPC_DIR "${LIGHTOPC_ROOT}/LightOPC")
set(UNILOG_DIR "${LIGHTOPC_ROOT}/unilog")
set(OPC_DIR "${LIGHTOPC_ROOT}/opc")

set(LIGHTOPC_CXX_SOURCES
    "${LIGHTOPC_DIR}/advise_d.cpp"
    "${LIGHTOPC_DIR}/advise_q.cpp"
    "${LIGHTOPC_DIR}/anenum.cpp"
    "${LIGHTOPC_DIR}/browse.cpp"
    "${LIGHTOPC_DIR}/callback.cpp"
    "${LIGHTOPC_DIR}/clidown.cpp"
    "${LIGHTOPC_DIR}/connpnt.cpp"
    "${LIGHTOPC_DIR}/dopack.cpp"
    "${LIGHTOPC_DIR}/enumgi.cpp"
    "${LIGHTOPC_DIR}/filter.cpp"
    "${LIGHTOPC_DIR}/groupman.cpp"
    "${LIGHTOPC_DIR}/ioasync.cpp"
    "${LIGHTOPC_DIR}/ioread.cpp"
    "${LIGHTOPC_DIR}/ioreal.cpp"
    "${LIGHTOPC_DIR}/iowrite.cpp"
    "${LIGHTOPC_DIR}/itemman.cpp"
    "${LIGHTOPC_DIR}/itemprop.cpp"
    "${LIGHTOPC_DIR}/lopcser.cpp"
    "${LIGHTOPC_DIR}/lservice.cpp"
    "${LIGHTOPC_DIR}/mallocx.cpp"
    "${LIGHTOPC_DIR}/objtrack.cpp"
    "${LIGHTOPC_DIR}/propenum.cpp"
    "${LIGHTOPC_DIR}/schedcl.cpp"
    "${LIGHTOPC_DIR}/servunk.cpp"
    "${LIGHTOPC_DIR}/upd_item.cpp"
)

# LightOPC .c files include OPC DA 3.0 headers and must be compiled as C++ (matching makefile.MSVC /TP).
set(LIGHTOPC_C_AS_CXX_SOURCES
    "${LIGHTOPC_DIR}/cacheupd.c"
    "${LIGHTOPC_DIR}/charray.c"
    "${LIGHTOPC_DIR}/geterr.c"
    "${LIGHTOPC_DIR}/growlist.c"
    "${LIGHTOPC_DIR}/hr_clock.c"
    "${LIGHTOPC_DIR}/iniclr.c"
    "${LIGHTOPC_DIR}/losynch.c"
    "${LIGHTOPC_DIR}/propdesc.c"
    "${LIGHTOPC_DIR}/proplist.c"
    "${LIGHTOPC_DIR}/proprel.c"
    "${LIGHTOPC_DIR}/realtag.c"
    "${LIGHTOPC_DIR}/reg_com.c"
    "${LIGHTOPC_DIR}/reqqueue.c"
    "${LIGHTOPC_DIR}/strutil.c"
    "${LIGHTOPC_DIR}/tagtype.c"
    "${LIGHTOPC_DIR}/thrcontr.c"
    "${LIGHTOPC_DIR}/varpack.c"
    "${LIGHTOPC_DIR}/wcmb.c"
)

set_source_files_properties(${LIGHTOPC_C_AS_CXX_SOURCES} PROPERTIES LANGUAGE CXX)

set(UNILOG_SYNC_SOURCES
    "${UNILOG_DIR}/condsb.c"
    "${UNILOG_DIR}/lwsynch.c"
    "${UNILOG_DIR}/rwlock.c"
)

set(OPC_IID_SOURCES
    "${OPC_DIR}/opccomn_i.c"
    "${OPC_DIR}/opcda_i.c"
)

add_executable(lopcsamp
    ${LIGHTOPC_CXX_SOURCES}
    ${LIGHTOPC_C_AS_CXX_SOURCES}
    ${UNILOG_SYNC_SOURCES}
    ${OPC_IID_SOURCES}
    "${LIGHTOPC_DIR}/sample.cpp"
)

target_include_directories(lopcsamp
    PRIVATE
        "${LIGHTOPC_DIR}"
        "${UNILOG_DIR}"
        "${OPC_DIR}"
)

target_compile_definitions(lopcsamp
    PRIVATE
        WIN32
        _WINDOWS
        USE_LOG=-1
        UL_PUBLIC=
        _CRT_SECURE_NO_WARNINGS
        _CRT_NON_CONFORMING_SWPRINTFS
)

if(MSVC)
    target_compile_options(lopcsamp PRIVATE /W0)
    target_link_options(lopcsamp PRIVATE /SUBSYSTEM:CONSOLE)
endif()

target_link_libraries(lopcsamp
    PRIVATE
        ole32
        oleaut32
        advapi32
        user32
        ws2_32
)
