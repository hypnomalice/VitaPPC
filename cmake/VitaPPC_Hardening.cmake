# SPDX-License-Identifier: MIT
# VitaPPC_Hardening.cmake — PS Vita ARMv7 Cortex-A9 compiler flags,
# hot/cold Thumb-2 I-cache presets, vita-elf-create 64 KiB boundary gap,
# and build-time 48 MiB PT_LOAD ELF guard.

set(_VITAPPC_CMAKE_DIR "${CMAKE_CURRENT_LIST_DIR}")

function(vitappc_apply_hardening TARGET_NAME)
    if(NOT VITA)
        return()
    endif()

    target_compile_options(${TARGET_NAME} PRIVATE
        -mcpu=cortex-a9
        -mfpu=neon
        -mfloat-abi=hard
        -ffunction-sections
        -fdata-sections
    )
    target_link_options(${TARGET_NAME} PRIVATE
        -Wl,--gc-sections
        "-Wl,-T,${_VITAPPC_CMAKE_DIR}/VitaPPC_MetadataGap.ld"
    )
    set_property(TARGET ${TARGET_NAME} APPEND PROPERTY LINK_DEPENDS
        "${_VITAPPC_CMAKE_DIR}/VitaPPC_MetadataGap.ld"
    )
endfunction()

# Apply Cortex-A9 32 KiB L1 I-cache friendly flags to large lifted PowerPC targets.
# MODE:
#   COLD_THUMB -> -Os -mthumb -fno-unwind-tables -fno-exceptions (shrinks 15-40 MiB lifted .text ~30%)
#   HOT_ARM    -> -O3 -marm -fno-math-errno -fno-trapping-math (peak throughput)
function(vitappc_configure_lifted_target TARGET_NAME MODE)
    if(NOT VITA)
        return()
    endif()

    target_compile_options(${TARGET_NAME} PRIVATE
        -mcpu=cortex-a9
        -mfpu=neon
        -mfloat-abi=hard
        -ffp-contract=off
        -ffunction-sections
        -fdata-sections
        -fno-unwind-tables
        -fno-asynchronous-unwind-tables
        $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
    )

    if(MODE STREQUAL "COLD_THUMB")
        target_compile_options(${TARGET_NAME} PRIVATE -Os -mthumb)
    elseif(MODE STREQUAL "HOT_ARM")
        target_compile_options(${TARGET_NAME} PRIVATE -O3 -marm -fno-math-errno -fno-trapping-math)
    else()
        message(FATAL_ERROR "vitappc_configure_lifted_target: MODE must be COLD_THUMB or HOT_ARM, got '${MODE}'")
    endif()
endfunction()

# Add a post-build check that verifies no PT_LOAD segment approaches Vita's 48 MiB loader limit.
function(vitappc_add_elf_size_guard TARGET_NAME)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    set(_checker "${_VITAPPC_CMAKE_DIR}/../tools/vppc_check_elf.py")
    if(NOT EXISTS "${_checker}")
        set(_checker "${_VITAPPC_CMAKE_DIR}/../../../share/vitappc/tools/vppc_check_elf.py")
    endif()
    if(Python3_FOUND AND EXISTS "${_checker}")
        add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
            COMMAND "${Python3_EXECUTABLE}" "${_checker}" "$<TARGET_FILE:${TARGET_NAME}>"
            COMMENT "[VitaPPC] Checking ELF PT_LOAD segments against PS Vita 48 MiB loader limit"
        )
    endif()
endfunction()
