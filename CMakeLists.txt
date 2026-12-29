# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.16)

if(NOT VITAPPC_HOST_ONLY AND DEFINED ENV{VITASDK} AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "VitaSDK toolchain file")
endif()

project(VitaPPC VERSION 1.0.0 LANGUAGES C)

option(VITAPPC_BUILD_TESTS "Build host unit tests (CTest)" ON)
option(VITAPPC_BUILD_EXAMPLES "Build PS Vita quickstart example (Vita builds only)" ON)

add_library(VitaPPC STATIC
    src/vppc_mem.c
    src/vppc_ps.c
    src/vppc_mtx.c
    src/vppc_dispatch.c
    src/vppc_sched.c
    src/vppc_pgo.c
)
add_library(VitaPPC::VitaPPC ALIAS VitaPPC)

set_target_properties(VitaPPC PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
)

target_include_directories(VitaPPC
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_compile_options(VitaPPC PRIVATE
    -Wall -Wextra -Wno-unused-parameter
    -ffunction-sections -fdata-sections
)

if(VITA)
    target_compile_options(VitaPPC PRIVATE
        -mcpu=cortex-a9 -mtune=cortex-a9 -mfpu=neon -mfloat-abi=hard
        -fomit-frame-pointer -fno-math-errno -fno-trapping-math
    )
    target_link_libraries(VitaPPC PUBLIC
        SceKernelThreadMgr_stub
        SceSysmem_stub
        SceIofilemgr_stub
        ScePower_stub
        SceKernelDmacMgr_stub
        m
    )
else()
    if(UNIX)
        target_link_libraries(VitaPPC PUBLIC m pthread)
    endif()
endif()

if(VITAPPC_BUILD_TESTS AND NOT VITA)
    enable_testing()
    foreach(_test IN ITEMS
        test_vppc_mem
        test_vppc_ps
        test_vppc_vmx
        test_vppc_mtx
        test_vppc_dispatch
    )
        add_executable(${_test} tests/${_test}.c)
        target_link_libraries(${_test} PRIVATE VitaPPC::VitaPPC)
        set_target_properties(${_test} PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
        target_compile_options(${_test} PRIVATE -Wall -Wextra -Wno-unused-parameter)
        add_test(NAME ${_test} COMMAND ${_test})
    endforeach()
endif()

if(VITAPPC_BUILD_EXAMPLES AND VITA)
    include("${VITASDK}/share/vita.cmake" REQUIRED)
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/VitaPPC_Hardening.cmake")

    add_executable(vitappc_quickstart examples/01_recomp_quickstart/main.c)
    target_link_libraries(vitappc_quickstart PRIVATE VitaPPC::VitaPPC)
    set_target_properties(vitappc_quickstart PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
    vitappc_apply_hardening(vitappc_quickstart)
    vitappc_add_elf_size_guard(vitappc_quickstart)

    vita_create_self(vitappc_quickstart.self vitappc_quickstart)
    vita_create_vpk(vitappc_quickstart.vpk "VPPC00001" vitappc_quickstart.self
        VERSION "01.00"
        NAME "VitaPPC Quickstart"
    )
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

install(TARGETS VitaPPC
    EXPORT VitaPPCTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
install(DIRECTORY include/vitappc DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES
    cmake/VitaPPC_Hardening.cmake
    cmake/VitaPPC_PGO.cmake
    cmake/VitaPPC_MetadataGap.ld
    cmake/VitaPPC_ProfileInfo.ld
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/VitaPPC
)
install(PROGRAMS
    tools/vppc_check_elf.py
    tools/vppc_merge_pgo.py
    DESTINATION ${CMAKE_INSTALL_DATADIR}/vitappc/tools
)
install(EXPORT VitaPPCTargets
    FILE VitaPPCTargets.cmake
    NAMESPACE VitaPPC::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/VitaPPC
)
configure_package_config_file(
    cmake/VitaPPCConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/VitaPPCConfig.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/VitaPPC
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/VitaPPCConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/VitaPPCConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/VitaPPCConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/VitaPPC
)
if(VITA)
    set(VITAPPC_PC_LIBS " -lSceKernelThreadMgr_stub -lSceSysmem_stub -lSceIofilemgr_stub -lScePower_stub -lSceKernelDmacMgr_stub -lm")
    set(VITAPPC_PC_CFLAGS " -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard")
elseif(UNIX)
    set(VITAPPC_PC_LIBS " -lm -lpthread")
    set(VITAPPC_PC_CFLAGS "")
else()
    set(VITAPPC_PC_LIBS "")
    set(VITAPPC_PC_CFLAGS "")
endif()
configure_file(
    cmake/vitappc.pc.in
    "${CMAKE_CURRENT_BINARY_DIR}/vitappc.pc"
    @ONLY
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/vitappc.pc"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig
)
