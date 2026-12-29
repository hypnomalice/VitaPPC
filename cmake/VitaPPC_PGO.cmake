# SPDX-License-Identifier: MIT
# VitaPPC_PGO.cmake — Turnkey dual-stage GCC Profile-Guided Optimization for PS Vita.
#
# Usage:
#   set(VITAPPC_PGO "OFF" CACHE STRING "OFF, GENERATE, or USE")
#   vitappc_enable_pgo(my_vpk_target
#       TARGETS lifted_game_lib runtime_lib my_vpk_target
#       PROFILE_DIR "${CMAKE_BINARY_DIR}/pgo-data"
#       EXCLUDE_REGEX "(vita_main|debug_menu)\\.(c|cpp)$"
#   )

set(_VITAPPC_PGO_CMAKE_DIR "${CMAKE_CURRENT_LIST_DIR}")

function(vitappc_enable_pgo MAIN_TARGET)
    cmake_parse_arguments(VPGO "PROFILE_VALUES;NO_EXCEPTIONS" "MODE;PROFILE_DIR;EXCLUDE_REGEX" "TARGETS" ${ARGN})

    if(NOT VPGO_MODE)
        if(DEFINED VITAPPC_PGO)
            set(VPGO_MODE "${VITAPPC_PGO}")
        else()
            set(VPGO_MODE "OFF")
        endif()
    endif()

    if(VPGO_MODE STREQUAL "OFF")
        return()
    endif()

    if(NOT CMAKE_C_COMPILER_ID STREQUAL "GNU")
        message(FATAL_ERROR "VitaPPC PGO requires GCC (arm-vita-eabi-gcc)")
    endif()

    if(NOT VPGO_PROFILE_DIR)
        set(VPGO_PROFILE_DIR "${CMAKE_BINARY_DIR}/pgo-data")
    endif()

    if(NOT VPGO_TARGETS)
        set(VPGO_TARGETS ${MAIN_TARGET})
    endif()

    set(_pv_flag -fno-profile-values)
    if(VPGO_PROFILE_VALUES OR VITAPPC_PGO_PROFILE_VALUES)
        set(_pv_flag -fprofile-values)
    endif()

    if(VPGO_MODE STREQUAL "GENERATE")
        set(_flags
            "-fprofile-generate=${VPGO_PROFILE_DIR}"
            ${_pv_flag}
            -fprofile-info-section
            -fprofile-update=atomic
        )
        target_compile_definitions(${MAIN_TARGET} PRIVATE VITAPPC_PGO_GENERATE=1)
        set(_ld "${_VITAPPC_PGO_CMAKE_DIR}/VitaPPC_ProfileInfo.ld")
        target_link_options(${MAIN_TARGET} PRIVATE "-Wl,-T,${_ld}")
        set_property(TARGET ${MAIN_TARGET} APPEND PROPERTY LINK_DEPENDS "${_ld}")
    elseif(VPGO_MODE STREQUAL "USE")
        file(GLOB_RECURSE _gcda_files "${VPGO_PROFILE_DIR}/*.gcda")
        if(NOT _gcda_files)
            message(FATAL_ERROR "VitaPPC PGO USE: no .gcda profiles in ${VPGO_PROFILE_DIR}. Run tools/vppc_merge_pgo.py first.")
        endif()
        set(_flags
            "-fprofile-use=${VPGO_PROFILE_DIR}"
            ${_pv_flag}
            -fprofile-correction
            -freorder-blocks-and-partition
            -Wno-error=missing-profile
            -Wno-error=coverage-mismatch
        )
        if(VPGO_NO_EXCEPTIONS)
            list(APPEND _flags $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>)
        endif()
    else()
        message(FATAL_ERROR "VitaPPC PGO mode must be OFF, GENERATE, or USE (got '${VPGO_MODE}')")
    endif()

    foreach(_t IN LISTS VPGO_TARGETS)
        if(TARGET ${_t})
            target_compile_options(${_t} PRIVATE ${_flags})
            if(VPGO_MODE STREQUAL "USE" AND VPGO_EXCLUDE_REGEX)
                get_target_property(_srcs ${_t} SOURCES)
                foreach(_s IN LISTS _srcs)
                    if(_s MATCHES "${VPGO_EXCLUDE_REGEX}")
                        if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.18)
                            set_property(SOURCE "${_s}" TARGET_DIRECTORY ${_t} APPEND PROPERTY COMPILE_OPTIONS -fno-profile-use)
                        else()
                            set_property(SOURCE "${_s}" APPEND PROPERTY COMPILE_OPTIONS -fno-profile-use)
                        endif()
                    endif()
                endforeach()
            endif()
        endif()
    endforeach()

    target_link_options(${MAIN_TARGET} PRIVATE ${_flags})
endfunction()
