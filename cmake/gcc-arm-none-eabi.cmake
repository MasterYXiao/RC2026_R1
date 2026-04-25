cmake_minimum_required(VERSION 3.22)

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(CMAKE_C_COMPILER_ID GNU)
set(CMAKE_CXX_COMPILER_ID GNU)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# Resolve toolchain path in this order:
# 1) CMake var GCC_ARM_PATH
# 2) Env GCC_ARM_PATH
# 3) Env GNU_TOOLS_FOR_STM32/bin
# 4) PATH fallback (arm-none-eabi-*)
if(NOT DEFINED GCC_ARM_PATH)
    if(DEFINED ENV{GCC_ARM_PATH})
        set(GCC_ARM_PATH "$ENV{GCC_ARM_PATH}")
    elseif(DEFINED ENV{GNU_TOOLS_FOR_STM32})
        set(GCC_ARM_PATH "$ENV{GNU_TOOLS_FOR_STM32}/bin")
    endif()
endif()

if(DEFINED GCC_ARM_PATH AND NOT GCC_ARM_PATH STREQUAL "")
    file(TO_CMAKE_PATH "${GCC_ARM_PATH}" GCC_ARM_PATH)
    set(TOOLCHAIN_PREFIX "${GCC_ARM_PATH}/arm-none-eabi-")
else()
    set(TOOLCHAIN_PREFIX "arm-none-eabi-")
endif()

if(CMAKE_HOST_WIN32)
    set(_EXE ".exe")
else()
    set(_EXE "")
endif()

set(CMAKE_C_COMPILER "${TOOLCHAIN_PREFIX}gcc${_EXE}")
set(CMAKE_ASM_COMPILER "${TOOLCHAIN_PREFIX}gcc${_EXE}")
set(CMAKE_CXX_COMPILER "${TOOLCHAIN_PREFIX}g++${_EXE}")
set(CMAKE_LINKER "${TOOLCHAIN_PREFIX}g++${_EXE}")
set(CMAKE_OBJCOPY "${TOOLCHAIN_PREFIX}objcopy${_EXE}")
set(CMAKE_SIZE "${TOOLCHAIN_PREFIX}size${_EXE}")
set(CMAKE_AR "${TOOLCHAIN_PREFIX}ar${_EXE}")
set(CMAKE_RANLIB "${TOOLCHAIN_PREFIX}ranlib${_EXE}")
set(CMAKE_NM "${TOOLCHAIN_PREFIX}nm${_EXE}")
set(CMAKE_OBJDUMP "${TOOLCHAIN_PREFIX}objdump${_EXE}")
set(CMAKE_GDB "${TOOLCHAIN_PREFIX}gdb${_EXE}")

set(CMAKE_EXECUTABLE_SUFFIX_ASM ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_C ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_CXX ".elf")

set(TARGET_FLAGS "-mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb")

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${TARGET_FLAGS} -Wall -Wextra -Wpedantic -fdata-sections -ffunction-sections")
set(CMAKE_ASM_FLAGS "${CMAKE_ASM_FLAGS} ${TARGET_FLAGS} -x assembler-with-cpp -MMD -MP")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${TARGET_FLAGS} -fno-rtti -fno-exceptions -fno-threadsafe-statics")

set(CMAKE_C_FLAGS_DEBUG "-O0 -g3")
set(CMAKE_C_FLAGS_RELEASE "-Os -g0")
set(CMAKE_CXX_FLAGS_DEBUG "-O0 -g3")
set(CMAKE_CXX_FLAGS_RELEASE "-Os -g0")

set(CMAKE_EXE_LINKER_FLAGS "${TARGET_FLAGS}")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -T \"${CMAKE_SOURCE_DIR}/STM32F407XX_FLASH.ld\"")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} --specs=nano.specs")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,-Map=${CMAKE_PROJECT_NAME}.map -Wl,--gc-sections")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,--print-memory-usage")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,--start-group -lc -lm -Wl,--end-group")

set(TOOLCHAIN_LINK_LIBRARIES m)
# Generator selection belongs to the configure caller (presets, build scripts,
# colcon). Forcing it here corrupts reconfigure state in shared build dirs.

message(STATUS "GCC ARM Toolchain: ${CMAKE_C_COMPILER}")
