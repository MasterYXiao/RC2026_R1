# ARM Compiler 6 (armclang) Optimized Toolchain File for STM32
# Target: STM32F4xx (Cortex-M4 with FPU)
# Optimized for maximum compilation speed with Ninja

cmake_minimum_required(VERSION 3.22)

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

if(DEFINED ENV{ARMCLANG_PATH})
    set(ARMCLANG_PATH "$ENV{ARMCLANG_PATH}")
else()
    set(ARMCLANG_PATH "D:/Keil_v5/ARM/ARMCLANG/bin")
endif()

set(ARMCLANG_PATH "${ARMCLANG_PATH}" CACHE PATH "ARM Compiler 6 path")

set(CMAKE_C_COMPILER_ID ARMClang)
set(CMAKE_CXX_COMPILER_ID ARMClang)
set(CMAKE_ASM_COMPILER_ID ARMClang)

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

set(TARGET_CPU "Cortex-M4")
set(TARGET_FPU "fpv4-sp-d16")
set(TARGET_FLAGS "--target=arm-arm-none-eabi -mcpu=${TARGET_CPU} -mfpu=${TARGET_FPU} -mfloat-abi=hard")

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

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

set(SCATTER_FILE "${CMAKE_SOURCE_DIR}/build_tools/AC6/RC2025.sct")

set(CMAKE_EXE_LINKER_FLAGS "--scatter=${SCATTER_FILE}")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} --entry=Reset_Handler")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} --info=summarysizes")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} --diag_suppress=L6306W")

set(CMAKE_C_LINK_EXECUTABLE 
    "<CMAKE_LINKER> <CMAKE_EXE_LINKER_FLAGS> <OBJECTS> -o <TARGET>")
set(CMAKE_CXX_LINK_EXECUTABLE 
    "<CMAKE_LINKER> <CMAKE_EXE_LINKER_FLAGS> <OBJECTS> -o <TARGET>")

set(ARMCLANG_ROOT "${ARMCLANG_PATH}/..")
set(ARMCLANG_LIB_PATH "${ARMCLANG_ROOT}/lib")
link_directories(${ARMCLANG_LIB_PATH})
include_directories(${ARMCLANG_ROOT}/include)

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -isystem ${ARMCLANG_ROOT}/include")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -isystem ${ARMCLANG_ROOT}/include")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
# Generator selection belongs to the configure caller (presets, build scripts,
# colcon). Forcing it here corrupts reconfigure state in shared build dirs.

message(STATUS "ARM Compiler 6 (Optimized): ${CMAKE_C_COMPILER}")
message(STATUS "Target: ${TARGET_CPU} with ${TARGET_FPU}")
