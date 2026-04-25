# GCC ARM Toolchain File for STM32 (Parameterized)
# Supports: Cortex-M0/M0+/M3/M4/M7 with configurable FPU
# Usage: cmake -DCMAKE_TOOLCHAIN_FILE=this_file.cmake -DTARGET_CPU=cortex-m4 -DTARGET_FPU=fpv4-sp-d16

cmake_minimum_required(VERSION 3.22)

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(CMAKE_C_COMPILER_ID GNU)
set(CMAKE_CXX_COMPILER_ID GNU)

# ========================================
# PATH RESOLUTION (Priority Order)
# ========================================
# 1. CMake variable GCC_ARM_PATH
# 2. Environment variable GCC_ARM_PATH
# 3. Environment variable GNU_TOOLS_FOR_STM32
# 4. JSON config file (if skill resources exist)
# 5. Default search paths

if(DEFINED GCC_ARM_PATH)
    # Explicitly set via CMake variable
elseif(DEFINED ENV{GCC_ARM_PATH})
    set(GCC_ARM_PATH "$ENV{GCC_ARM_PATH}")
elseif(DEFINED ENV{GNU_TOOLS_FOR_STM32})
    set(GCC_ARM_PATH "$ENV{GNU_TOOLS_FOR_STM32}/bin")
elseif(EXISTS "${CMAKE_CURRENT_LIST_DIR}/../config/toolchain_paths.json")
    # Try to read from JSON config
    file(READ "${CMAKE_CURRENT_LIST_DIR}/../config/toolchain_paths.json" PATHS_JSON)
    string(JSON GCC_PATH ERROR_VARIABLE _ GET "${PATHS_JSON}" toolchains GCC path)
    if(GCC_PATH AND NOT GCC_PATH STREQUAL "")
        set(GCC_ARM_PATH "${GCC_PATH}")
    endif()
endif()

# Default paths if still not found
if(NOT DEFINED GCC_ARM_PATH OR GCC_ARM_PATH STREQUAL "")
    set(GCC_ARM_PATH "D:/STM32CubeCLT/GNU-tools-for-STM32/bin")
endif()

file(TO_CMAKE_PATH "${GCC_ARM_PATH}" GCC_ARM_PATH)

if (NOT DEFINED TOOLCHAIN_PREFIX)
    set(TOOLCHAIN_PREFIX "${GCC_ARM_PATH}/arm-none-eabi-")
endif ()

# ========================================
# COMPILER TOOLS
# ========================================
set(CMAKE_C_COMPILER "${TOOLCHAIN_PREFIX}gcc.exe")
set(CMAKE_ASM_COMPILER "${CMAKE_C_COMPILER}")
set(CMAKE_CXX_COMPILER "${TOOLCHAIN_PREFIX}g++.exe")
set(CMAKE_LINKER "${TOOLCHAIN_PREFIX}g++.exe")
set(CMAKE_OBJCOPY "${TOOLCHAIN_PREFIX}objcopy.exe")
set(CMAKE_SIZE "${TOOLCHAIN_PREFIX}size.exe")
set(CMAKE_AR "${TOOLCHAIN_PREFIX}ar.exe")
set(CMAKE_RANLIB "${TOOLCHAIN_PREFIX}ranlib.exe")
set(CMAKE_NM "${TOOLCHAIN_PREFIX}nm.exe")
set(CMAKE_OBJDUMP "${TOOLCHAIN_PREFIX}objdump.exe")
set(CMAKE_GDB "${TOOLCHAIN_PREFIX}gdb.exe")

set(CMAKE_EXECUTABLE_SUFFIX_ASM ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_C ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_CXX ".elf")

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# ========================================
# TARGET CONFIGURATION
# ========================================
# CPU and FPU settings (can be overridden)
if(NOT DEFINED TARGET_CPU)
    set(TARGET_CPU "cortex-m4")
endif()
if(NOT DEFINED TARGET_FPU)
    set(TARGET_FPU "fpv4-sp-d16")
endif()
if(NOT DEFINED TARGET_FLOAT_ABI)
    set(TARGET_FLOAT_ABI "hard")
endif()
if(NOT DEFINED TARGET_THUMB)
    set(TARGET_THUMB "ON")
endif()

set(TARGET_FLAGS "-mcpu=${TARGET_CPU} -mfpu=${TARGET_FPU} -mfloat-abi=${TARGET_FLOAT_ABI}")
if(TARGET_THUMB)
    set(TARGET_FLAGS "${TARGET_FLAGS} -mthumb")
endif()

# ========================================
# COMPILER FLAGS
# ========================================
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${TARGET_FLAGS}")
set(CMAKE_ASM_FLAGS "${CMAKE_C_FLAGS} -x assembler-with-cpp -MMD -MP")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wall -Wextra -Wpedantic -fdata-sections -ffunction-sections")

set(CMAKE_C_FLAGS_DEBUG "-O0 -g1")
set(CMAKE_C_FLAGS_RELEASE "-O0 -g1")
set(CMAKE_CXX_FLAGS_DEBUG "-O0 -g1")
set(CMAKE_CXX_FLAGS_RELEASE "-O0 -g1")

set(CMAKE_CXX_FLAGS "${CMAKE_C_FLAGS} -fno-rtti -fno-exceptions -fno-threadsafe-statics")

# ========================================
# LINKER FLAGS
# ========================================
# Linker script path (check multiple locations)
if(NOT DEFINED LINKER_SCRIPT)
    if(EXISTS "${CMAKE_SOURCE_DIR}/STM32F427XX_FLASH.ld")
        set(LINKER_SCRIPT "${CMAKE_SOURCE_DIR}/STM32F427XX_FLASH.ld")
    elseif(EXISTS "${CMAKE_SOURCE_DIR}/.trae/skills/rscf-a-toolchain/resources/chips/STM32F427/linker/STM32F427XX_FLASH.ld")
        set(LINKER_SCRIPT "${CMAKE_SOURCE_DIR}/.trae/skills/rscf-a-toolchain/resources/chips/STM32F427/linker/STM32F427XX_FLASH.ld")
    else()
        set(LINKER_SCRIPT "${CMAKE_SOURCE_DIR}/STM32F427XX_FLASH.ld")
    endif()
endif()

set(CMAKE_C_LINK_FLAGS "${TARGET_FLAGS}")
set(CMAKE_C_LINK_FLAGS "${CMAKE_C_LINK_FLAGS} -T \"${LINKER_SCRIPT}\"")
set(CMAKE_C_LINK_FLAGS "${CMAKE_C_LINK_FLAGS} --specs=nano.specs")
set(CMAKE_C_LINK_FLAGS "${CMAKE_C_LINK_FLAGS} -Wl,-Map=${CMAKE_PROJECT_NAME}.map -Wl,--gc-sections")
set(CMAKE_C_LINK_FLAGS "${CMAKE_C_LINK_FLAGS} -Wl,--start-group -lc -lm -Wl,--end-group")
set(CMAKE_C_LINK_FLAGS "${CMAKE_C_LINK_FLAGS} -Wl,--print-memory-usage")

set(CMAKE_CXX_LINK_FLAGS "${CMAKE_C_LINK_FLAGS} -Wl,--start-group -lstdc++ -lsupc++ -Wl,--end-group")

# ========================================
# COMPILER CACHE (Optional)
# ========================================
if(DEFINED ENV{SCCACHE_PATH})
    set(CMAKE_C_COMPILER_LAUNCHER "$ENV{SCCACHE_PATH}")
    set(CMAKE_CXX_COMPILER_LAUNCHER "$ENV{SCCACHE_PATH}")
elseif(DEFINED ENV{CCACHE_PATH})
    set(CMAKE_C_COMPILER_LAUNCHER "$ENV{CCACHE_PATH}")
    set(CMAKE_CXX_COMPILER_LAUNCHER "$ENV{CCACHE_PATH}")
endif()

# ========================================
# GENERATOR
# ========================================
set(CMAKE_GENERATOR "Ninja" CACHE STRING "Build system generator" FORCE)

# ========================================
# FIND ROOT PATH MODES
# ========================================
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

message(STATUS "GCC ARM Toolchain: ${CMAKE_C_COMPILER}")
message(STATUS "Target: ${TARGET_CPU} with ${TARGET_FPU}")
