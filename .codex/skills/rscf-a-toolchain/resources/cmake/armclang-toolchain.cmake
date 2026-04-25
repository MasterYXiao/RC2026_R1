# ARM Compiler 6 (armclang) Toolchain File for STM32 (Parameterized)
# Supports: Cortex-M0/M0+/M3/M4/M7 with configurable FPU
# Usage: cmake -DCMAKE_TOOLCHAIN_FILE=this_file.cmake -DTARGET_CPU=cortex-m4 -DTARGET_FPU=fpv4-sp-d16

cmake_minimum_required(VERSION 3.22)

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# ========================================
# PATH RESOLUTION (Priority Order)
# ========================================
# 1. CMake variable ARMCLANG_PATH
# 2. Environment variable ARMCLANG_PATH
# 3. Environment variable ARM_COMPILER_6
# 4. Environment variable KEIL_PATH
# 5. JSON config file (if skill resources exist)
# 6. Default search paths

if(DEFINED ARMCLANG_PATH)
    # Explicitly set via CMake variable
elseif(DEFINED ENV{ARMCLANG_PATH})
    set(ARMCLANG_PATH "$ENV{ARMCLANG_PATH}")
elseif(DEFINED ENV{ARM_COMPILER_6})
    set(ARMCLANG_PATH "$ENV{ARM_COMPILER_6}/bin")
elseif(DEFINED ENV{KEIL_PATH})
    set(ARMCLANG_PATH "$ENV{KEIL_PATH}/ARM/ARMCLANG/bin")
elseif(EXISTS "${CMAKE_CURRENT_LIST_DIR}/../config/toolchain_paths.json")
    file(READ "${CMAKE_CURRENT_LIST_DIR}/../config/toolchain_paths.json" PATHS_JSON)
    string(JSON AC6_PATH ERROR_VARIABLE _ GET "${PATHS_JSON}" toolchains AC6 path)
    if(AC6_PATH AND NOT AC6_PATH STREQUAL "")
        set(ARMCLANG_PATH "${AC6_PATH}")
    endif()
endif()

# Default paths if still not found
if(NOT DEFINED ARMCLANG_PATH OR ARMCLANG_PATH STREQUAL "")
    set(ARMCLANG_PATH "D:/Keil_v5/ARM/ARMCLANG/bin")
endif()

set(ARMCLANG_PATH "${ARMCLANG_PATH}" CACHE PATH "ARM Compiler 6 path")

# ========================================
# COMPILER IDENTIFICATION
# ========================================
set(CMAKE_C_COMPILER_ID ARMClang)
set(CMAKE_CXX_COMPILER_ID ARMClang)
set(CMAKE_ASM_COMPILER_ID ARMClang)

# ========================================
# COMPILER TOOLS
# ========================================
set(CMAKE_C_COMPILER "${ARMCLANG_PATH}/armclang.exe" CACHE FILEPATH "C compiler" FORCE)
set(CMAKE_CXX_COMPILER "${ARMCLANG_PATH}/armclang.exe" CACHE FILEPATH "C++ compiler" FORCE)
set(CMAKE_ASM_COMPILER "${ARMCLANG_PATH}/armclang.exe" CACHE FILEPATH "ASM compiler" FORCE)
set(CMAKE_LINKER "${ARMCLANG_PATH}/armlink.exe" CACHE FILEPATH "Linker" FORCE)
set(CMAKE_AR "${ARMCLANG_PATH}/armar.exe" CACHE FILEPATH "Archiver" FORCE)
set(CMAKE_OBJCOPY "${ARMCLANG_PATH}/fromelf.exe" CACHE FILEPATH "Objcopy" FORCE)

set(CMAKE_EXECUTABLE_SUFFIX ".axf")

set(CMAKE_C_ARCHIVE_CREATE "<CMAKE_AR> --create -cr <TARGET> <OBJECTS>")
set(CMAKE_CXX_ARCHIVE_CREATE "<CMAKE_AR> --create -cr <TARGET> <OBJECTS>")
set(CMAKE_C_ARCHIVE_APPEND "<CMAKE_AR> -r <TARGET> <OBJECTS>")
set(CMAKE_CXX_ARCHIVE_APPEND "<CMAKE_AR> -r <TARGET> <OBJECTS>")

# ========================================
# TARGET CONFIGURATION
# ========================================
if(NOT DEFINED TARGET_CPU)
    set(TARGET_CPU "Cortex-M4")
endif()
if(NOT DEFINED TARGET_FPU)
    set(TARGET_FPU "fpv4-sp-d16")
endif()
if(NOT DEFINED TARGET_FLOAT_ABI)
    set(TARGET_FLOAT_ABI "hard")
endif()

set(TARGET_FLAGS "--target=arm-arm-none-eabi -mcpu=${TARGET_CPU} -mfpu=${TARGET_FPU} -mfloat-abi=${TARGET_FLOAT_ABI}")

# ========================================
# C/C++ STANDARDS
# ========================================
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

# ========================================
# COMPILER FLAGS
# ========================================
set(COMMON_FLAGS "${TARGET_FLAGS}")
set(COMMON_FLAGS "${COMMON_FLAGS} -Wall")
set(COMMON_FLAGS "${COMMON_FLAGS} -fdata-sections -ffunction-sections")
set(COMMON_FLAGS "${COMMON_FLAGS} -fno-rtti -fno-exceptions")
set(COMMON_FLAGS "${COMMON_FLAGS} -Wno-incompatible-function-pointer-types")

add_compile_definitions(
    __ARMCC_VERSION=6220000
    __GNUC__=4
    __GNUC_MINOR__=2
    __GNUC_PATCHLEVEL__=1
)

set(CMAKE_C_FLAGS "${COMMON_FLAGS} -xc -std=c11" CACHE STRING "C compiler flags" FORCE)
set(CMAKE_C_FLAGS_DEBUG "-O0 -g1" CACHE STRING "C debug flags" FORCE)
set(CMAKE_C_FLAGS_RELEASE "-O0 -g1" CACHE STRING "C release flags" FORCE)
set(CMAKE_C_FLAGS_MINSIZEREL "-O0 -g1" CACHE STRING "C min size release flags" FORCE)

set(CMAKE_CXX_FLAGS "${COMMON_FLAGS} -x c++ -std=c++14 -fno-threadsafe-statics" CACHE STRING "C++ compiler flags" FORCE)
set(CMAKE_CXX_FLAGS_DEBUG "-O0 -g1" CACHE STRING "C++ debug flags" FORCE)
set(CMAKE_CXX_FLAGS_RELEASE "-O0 -g1" CACHE STRING "C++ release flags" FORCE)
set(CMAKE_CXX_FLAGS_MINSIZEREL "-O0 -g1" CACHE STRING "C++ min size release flags" FORCE)

set(CMAKE_ASM_FLAGS "${TARGET_FLAGS} -x assembler-with-cpp" CACHE STRING "ASM flags" FORCE)
set(CMAKE_ASM_FLAGS_DEBUG "-g" CACHE STRING "ASM debug flags" FORCE)
set(CMAKE_ASM_FLAGS_RELEASE "" CACHE STRING "ASM release flags" FORCE)

# ========================================
# SCATTER FILE (Linker Script)
# ========================================
if(NOT DEFINED SCATTER_FILE)
    if(EXISTS "${CMAKE_SOURCE_DIR}/build_tools/AC6/RC2025.sct")
        set(SCATTER_FILE "${CMAKE_SOURCE_DIR}/build_tools/AC6/RC2025.sct")
    elseif(EXISTS "${CMAKE_SOURCE_DIR}/.trae/skills/rscf-a-toolchain/resources/chips/STM32F427/scatter/RC2025.sct")
        set(SCATTER_FILE "${CMAKE_SOURCE_DIR}/.trae/skills/rscf-a-toolchain/resources/chips/STM32F427/scatter/RC2025.sct")
    else()
        # Generate scatter file path based on chip
        set(SCATTER_FILE "${CMAKE_SOURCE_DIR}/${TARGET_CPU}_ac6.sct")
    endif()
endif()

set(CMAKE_EXE_LINKER_FLAGS "--scatter=${SCATTER_FILE}")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} --entry=Reset_Handler")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} --info=summarysizes")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} --diag_suppress=L6306W")

set(CMAKE_C_LINK_EXECUTABLE 
    "<CMAKE_LINKER> <CMAKE_EXE_LINKER_FLAGS> <OBJECTS> -o <TARGET>")
set(CMAKE_CXX_LINK_EXECUTABLE 
    "<CMAKE_LINKER> <CMAKE_EXE_LINKER_FLAGS> <OBJECTS> -o <TARGET>")

# ========================================
# LIBRARY PATHS
# ========================================
set(ARMCLANG_ROOT "${ARMCLANG_PATH}/..")
set(ARMCLANG_LIB_PATH "${ARMCLANG_ROOT}/lib")
link_directories(${ARMCLANG_LIB_PATH})
include_directories(${ARMCLANG_ROOT}/include)

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -isystem ${ARMCLANG_ROOT}/include")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -isystem ${ARMCLANG_ROOT}/include")

# ========================================
# FIND ROOT PATH MODES
# ========================================
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# ========================================
# GENERATOR
# ========================================
set(CMAKE_GENERATOR "Ninja" CACHE STRING "Build system generator" FORCE)

message(STATUS "ARM Compiler 6: ${CMAKE_C_COMPILER}")
message(STATUS "Target: ${TARGET_CPU} with ${TARGET_FPU}")
message(STATUS "Scatter file: ${SCATTER_FILE}")
