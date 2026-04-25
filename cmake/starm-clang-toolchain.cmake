# ST-ARM-Clang Toolchain File for STM32
# Based on LLVM/Clang customized by STMicroelectronics
# Target: STM32F4xx (Cortex-M4 with FPU)

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

# Prevent CMake from testing the toolchain
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# ST-ARM-Clang installation path
# Priority: 1. Environment variable, 2. Default path
if(DEFINED ENV{STARM_CLANG_PATH})
    set(STARM_CLANG_PATH "$ENV{STARM_CLANG_PATH}")
else()
    set(STARM_CLANG_PATH "D:/STM32CubeCLT/st-arm-clang/bin")
endif()

# GCC toolchain path (for linker and libraries compatibility)
if(DEFINED ENV{GNU_TOOLS_FOR_STM32})
    set(GCC_ARM_PATH "$ENV{GNU_TOOLS_FOR_STM32}/bin")
    set(GCC_ARM_SYSROOT "$ENV{GNU_TOOLS_FOR_STM32}/arm-none-eabi")
else()
    set(GCC_ARM_PATH "D:/STM32CubeCLT/GNU-tools-for-STM32/bin")
    set(GCC_ARM_SYSROOT "D:/STM32CubeCLT/GNU-tools-for-STM32/arm-none-eabi")
endif()

set(STARM_CLANG_PATH "${STARM_CLANG_PATH}" CACHE PATH "ST-ARM-Clang path")
set(GCC_ARM_PATH "${GCC_ARM_PATH}" CACHE PATH "GCC ARM path")
set(GCC_ARM_SYSROOT "${GCC_ARM_SYSROOT}" CACHE PATH "GCC ARM sysroot")

# Set compiler IDs
set(CMAKE_C_COMPILER_ID Clang)
set(CMAKE_CXX_COMPILER_ID Clang)

# Specify cross-compilers
set(CMAKE_C_COMPILER "${STARM_CLANG_PATH}/starm-clang.exe" CACHE FILEPATH "C compiler")
set(CMAKE_CXX_COMPILER "${STARM_CLANG_PATH}/starm-clang++.exe" CACHE FILEPATH "C++ compiler")
set(CMAKE_ASM_COMPILER "${STARM_CLANG_PATH}/starm-clang.exe" CACHE FILEPATH "ASM compiler")

# Use LLVM lld linker for better compatibility
set(CMAKE_LINKER "${STARM_CLANG_PATH}/starm-lld.exe" CACHE FILEPATH "Linker")
set(CMAKE_AR "${STARM_CLANG_PATH}/starm-ar.exe" CACHE FILEPATH "Archiver")
set(CMAKE_RANLIB "${STARM_CLANG_PATH}/starm-ranlib.exe" CACHE FILEPATH "Ranlib")
set(CMAKE_OBJCOPY "${STARM_CLANG_PATH}/starm-objcopy.exe" CACHE FILEPATH "Objcopy")
set(CMAKE_OBJDUMP "${STARM_CLANG_PATH}/starm-objdump.exe" CACHE FILEPATH "Objdump")
set(CMAKE_SIZE "${STARM_CLANG_PATH}/starm-size.exe" CACHE FILEPATH "Size")
set(CMAKE_NM "${STARM_CLANG_PATH}/starm-nm.exe" CACHE FILEPATH "NM")

# Set executable suffixes
set(CMAKE_EXECUTABLE_SUFFIX_ASM ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_C ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_CXX ".elf")

# Target settings for STM32F427 (Cortex-M4 with FPU)
set(TARGET_CPU "cortex-m4")
set(TARGET_FPU "fpv4-sp-d16")
set(TARGET_FLAGS "--target=arm-none-eabi -mcpu=${TARGET_CPU} -mfpu=${TARGET_FPU} -mfloat-abi=hard -mthumb")

# C/C++ Standards
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

# Sysroot for standard library headers and libraries
set(CMAKE_SYSROOT ${GCC_ARM_SYSROOT})

# Common compiler flags
set(COMMON_FLAGS "${TARGET_FLAGS}")
set(COMMON_FLAGS "${COMMON_FLAGS} --sysroot=${GCC_ARM_SYSROOT}")
set(COMMON_FLAGS "${COMMON_FLAGS} -Wall -Wextra")
set(COMMON_FLAGS "${COMMON_FLAGS} -fdata-sections -ffunction-sections")
set(COMMON_FLAGS "${COMMON_FLAGS} -fno-ident -fshort-enums")

# Include paths for GCC compatibility
set(COMMON_FLAGS "${COMMON_FLAGS} -isystem ${GCC_ARM_SYSROOT}/include")
set(COMMON_FLAGS "${COMMON_FLAGS} -isystem ${GCC_ARM_SYSROOT}/include/newlib-nano")

# Set C flags
set(CMAKE_C_FLAGS "${COMMON_FLAGS} -std=c11" CACHE STRING "C compiler flags")
set(CMAKE_C_FLAGS_DEBUG "-O0 -g3" CACHE STRING "C debug flags")
set(CMAKE_C_FLAGS_RELEASE "-Os -DNDEBUG" CACHE STRING "C release flags")
set(CMAKE_C_FLAGS_MINSIZEREL "-Oz -DNDEBUG" CACHE STRING "C min size release flags")
set(CMAKE_C_FLAGS_RELWITHDEBINFO "-O2 -g -DNDEBUG" CACHE STRING "C rel with debug info flags")

# Set C++ flags
set(CMAKE_CXX_FLAGS "${COMMON_FLAGS} -std=c++14 -fno-rtti -fno-exceptions -fno-threadsafe-statics" CACHE STRING "C++ compiler flags")
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}" CACHE STRING "C++ debug flags")
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE}" CACHE STRING "C++ release flags")
set(CMAKE_CXX_FLAGS_MINSIZEREL "${CMAKE_C_FLAGS_MINSIZEREL}" CACHE STRING "C++ min size release flags")
set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_C_FLAGS_RELWITHDEBINFO}" CACHE STRING "C++ rel with debug info flags")

# Assembler flags
set(CMAKE_ASM_FLAGS "${TARGET_FLAGS} -x assembler-with-cpp" CACHE STRING "ASM flags")
set(CMAKE_ASM_FLAGS_DEBUG "-g3" CACHE STRING "ASM debug flags")
set(CMAKE_ASM_FLAGS_RELEASE "" CACHE STRING "ASM release flags")

# Linker flags
set(CMAKE_C_LINK_FLAGS "${TARGET_FLAGS}" CACHE STRING "C linker flags")
set(CMAKE_C_LINK_FLAGS "${CMAKE_C_LINK_FLAGS} -fuse-ld=lld")
set(CMAKE_C_LINK_FLAGS "${CMAKE_C_LINK_FLAGS} -T \"${CMAKE_SOURCE_DIR}/STM32F407XX_FLASH.ld\"")
set(CMAKE_C_LINK_FLAGS "${CMAKE_C_LINK_FLAGS} --sysroot=${GCC_ARM_SYSROOT}")
set(CMAKE_C_LINK_FLAGS "${CMAKE_C_LINK_FLAGS} -Wl,-Map=${CMAKE_PROJECT_NAME}.map")
set(CMAKE_C_LINK_FLAGS "${CMAKE_C_LINK_FLAGS} -Wl,--gc-sections")
set(CMAKE_C_LINK_FLAGS "${CMAKE_C_LINK_FLAGS} -Wl,--print-memory-usage")
set(CMAKE_C_LINK_FLAGS "${CMAKE_C_LINK_FLAGS} -specs=nano.specs")
set(CMAKE_C_LINK_FLAGS "${CMAKE_C_LINK_FLAGS} -specs=nosys.specs")

# Library linking order
set(CMAKE_C_LINK_FLAGS "${CMAKE_C_LINK_FLAGS} -Wl,--start-group -lc -lm -lstdc++ -lsupc++ -Wl,--end-group")

set(CMAKE_CXX_LINK_FLAGS "${CMAKE_C_LINK_FLAGS}" CACHE STRING "C++ linker flags")

# Library search paths
link_directories(
    ${GCC_ARM_SYSROOT}/lib/thumb/v7e-m+fp/hard
    ${GCC_ARM_SYSROOT}/lib
)

# Find root path modes
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
# Generator selection belongs to the configure caller (presets, build scripts,
# colcon). Forcing it here corrupts reconfigure state in shared build dirs.

# Print toolchain information
message(STATUS "========================================")
message(STATUS "ST-ARM-Clang Toolchain Configuration")
message(STATUS "========================================")
message(STATUS "C Compiler: ${CMAKE_C_COMPILER}")
message(STATUS "CXX Compiler: ${CMAKE_CXX_COMPILER}")
message(STATUS "ASM Compiler: ${CMAKE_ASM_COMPILER}")
message(STATUS "Linker: ${CMAKE_LINKER}")
message(STATUS "Target CPU: ${TARGET_CPU}")
message(STATUS "Target FPU: ${TARGET_FPU}")
message(STATUS "Sysroot: ${CMAKE_SYSROOT}")
message(STATUS "========================================")
