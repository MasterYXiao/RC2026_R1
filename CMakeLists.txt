cmake_minimum_required(VERSION 3.22)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif ()

set(CMAKE_PROJECT_NAME RSCF_C)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "${CMAKE_SOURCE_DIR}/cmake/gcc-arm-none-eabi.cmake" CACHE FILEPATH "Toolchain file")
endif()
# 工具链文件必须在 project() 前由 CMake 加载；这里不要手动 include，避免重复执行。

set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

project(${CMAKE_PROJECT_NAME})

message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
option(RSCF_C_MINIMAL_BRINGUP "Build minimal bring-up firmware for C board hardware validation" OFF)

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# 为AC6编译器排除GCC风格的syscalls.c和sysmem.c（AC6有自己的C库实现和堆栈管理）
if(CMAKE_C_COMPILER_ID STREQUAL "ARMClang")
    get_target_property(ALL_SOURCES ${CMAKE_PROJECT_NAME} SOURCES)
    list(FILTER ALL_SOURCES EXCLUDE REGEX ".*syscalls\\.c$")
    list(FILTER ALL_SOURCES EXCLUDE REGEX ".*sysmem\\.c$")
    set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES SOURCES "${ALL_SOURCES}")
endif()

# Add CMSIS-DSP library
add_subdirectory(Middlewares/Third_Party/ARM/CMSIS-DSP/Source)

target_include_directories(CMSISDSP PRIVATE
        ${CMAKE_SOURCE_DIR}/Drivers/CMSIS/Include
        ${CMAKE_SOURCE_DIR}/Drivers/CMSIS/Device/ST/STM32F4xx/Include
)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
        # Add user defined library search paths
        #        ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/Lib_Microros/Lib
)

file(GLOB_RECURSE BSP_SRC CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/USER/BSP/*.c)
file(GLOB_RECURSE APP_SRC CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/USER/APP/*.c)
file(GLOB_RECURSE MODULES_SRC CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/USER/Modules/*.c)
list(FILTER MODULES_SRC EXCLUDE REGEX ".*/master_machine/.*\\.c$")
list(FILTER MODULES_SRC EXCLUDE REGEX ".*/ad7190/.*\\.c$")
list(FILTER MODULES_SRC EXCLUDE REGEX ".*/dtof_2510/.*\\.c$")

if(RSCF_C_MINIMAL_BRINGUP)
    set(BSP_SRC
            ${CMAKE_SOURCE_DIR}/USER/BSP/bsp_init.c
            ${CMAKE_SOURCE_DIR}/USER/BSP/dwt/bsp_dwt.c
            ${CMAKE_SOURCE_DIR}/USER/BSP/log/bsp_log.c
    )
    set(APP_SRC)
    set(MODULES_SRC
            ${CMAKE_SOURCE_DIR}/USER/Modules/led/led.c
            ${CMAKE_SOURCE_DIR}/USER/Modules/ros/startTask.c
    )
endif()

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
        # Add user sources here
        ${BSP_SRC}
        ${APP_SRC}
        ${MODULES_SRC}
        Middlewares/Third_Party/SEGGRE/RTT/SEGGER_RTT.c
        Middlewares/Third_Party/SEGGRE/RTT/SEGGER_RTT_printf.c
        # GCC compatibility symbols for AC6
        $<$<C_COMPILER_ID:ARMClang>:${CMAKE_SOURCE_DIR}/build_tools/AC6/gcc_compat_symbols.s>
        #        Middlewares/Third_Party/Lib_Microros/src/custom_memory_manager.c
        #        Middlewares/Third_Party/Lib_Microros/src/microros_allocators.c
        #        Middlewares/Third_Party/Lib_Microros/src/microros_time.c
        #        Middlewares/Third_Party/Lib_Microros/src/usb_cdc_transport.c
)

# 为USB相关文件添加特定的编译选项以抑制未使用参数警告
set_source_files_properties(
        ${CMAKE_SOURCE_DIR}/USB_DEVICE/App/usbd_cdc_if.c
        ${CMAKE_SOURCE_DIR}/USB_DEVICE/Target/usbd_conf.c
        PROPERTIES COMPILE_FLAGS "-Wno-unused-parameter"
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
        # Add user defined include paths
        ${CMAKE_SOURCE_DIR}/USER/Modules
        ${CMAKE_SOURCE_DIR}/USER/Modules/ad7190
        ${CMAKE_SOURCE_DIR}/USER/Modules/alarm
        ${CMAKE_SOURCE_DIR}/USER/Modules/algorithm
        ${CMAKE_SOURCE_DIR}/USER/Modules/algorithm/coordinate_system
        ${CMAKE_SOURCE_DIR}/USER/Modules/algorithm/crc
        ${CMAKE_SOURCE_DIR}/USER/Modules/algorithm/kalman
        ${CMAKE_SOURCE_DIR}/USER/Modules/algorithm/linear_algebra
        ${CMAKE_SOURCE_DIR}/USER/Modules/algorithm/pid
        ${CMAKE_SOURCE_DIR}/USER/Modules/bluetooth
        ${CMAKE_SOURCE_DIR}/USER/Modules/can_comm
        ${CMAKE_SOURCE_DIR}/USER/Modules/comm_manager
        ${CMAKE_SOURCE_DIR}/USER/Modules/comm_manager/core
        ${CMAKE_SOURCE_DIR}/USER/Modules/comm_manager/transports
        ${CMAKE_SOURCE_DIR}/USER/Modules/daemon
        ${CMAKE_SOURCE_DIR}/USER/Modules/encoder
        ${CMAKE_SOURCE_DIR}/USER/Modules/imu
        ${CMAKE_SOURCE_DIR}/USER/Modules/led
        ${CMAKE_SOURCE_DIR}/USER/Modules/message_center
        ${CMAKE_SOURCE_DIR}/USER/Modules/motor
        ${CMAKE_SOURCE_DIR}/USER/Modules/motor/DJImotor
        ${CMAKE_SOURCE_DIR}/USER/Modules/motor/DMmotor
        ${CMAKE_SOURCE_DIR}/USER/Modules/motor/HTmotor
        ${CMAKE_SOURCE_DIR}/USER/Modules/motor/LKmotor
        ${CMAKE_SOURCE_DIR}/USER/Modules/motor/servo_motor
        ${CMAKE_SOURCE_DIR}/USER/Modules/motor/step_motor
        ${CMAKE_SOURCE_DIR}/USER/Modules/remote
        ${CMAKE_SOURCE_DIR}/USER/Modules/ros
        ${CMAKE_SOURCE_DIR}/USER/BSP
        ${CMAKE_SOURCE_DIR}/USER/BSP/can
        ${CMAKE_SOURCE_DIR}/USER/BSP/dwt
        ${CMAKE_SOURCE_DIR}/USER/BSP/gpio
        ${CMAKE_SOURCE_DIR}/USER/BSP/log
        ${CMAKE_SOURCE_DIR}/USER/BSP/usart
        ${CMAKE_SOURCE_DIR}/USER/BSP/pwm
        ${CMAKE_SOURCE_DIR}/USER/BSP/iic
        ${CMAKE_SOURCE_DIR}/USER/BSP/spi
        ${CMAKE_SOURCE_DIR}/USER/BSP/tim
        ${CMAKE_SOURCE_DIR}/USER/BSP/flash
        ${CMAKE_SOURCE_DIR}/USER/BSP/usb
        ${CMAKE_SOURCE_DIR}/USER/APP
        ${CMAKE_SOURCE_DIR}/USER/APP/chassis
        ${CMAKE_SOURCE_DIR}/USER/APP/cmd
        ${CMAKE_SOURCE_DIR}/USER/APP/chassis
        ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/Lib_Microros/inc
        ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/SEGGRE/RTT/Config
        ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/SEGGRE/RTT
        ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/Lib_Microros/inc
        ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/ARM/CMSIS-DSP/Include
)

# 工程级编译宏配置
set(_RSCF_ENABLE_DEBUG_FAULT_CAMPAIGN_DEFAULT 0)
set(_RSCF_ENABLE_MCU_COMM_DEBUG_TRACE_DEFAULT 0)
set(_RSCF_RTT_TERM_UP_BUFFER_DEFAULT 512)
set(_RSCF_BSP_LOG_DIAG_BUFFER_DEFAULT 2048)
set(_RSCF_BSP_LOG_RUNTIME_BUFFER_DEFAULT 1024)
set(_RSCF_BSP_LOG_PLOT_BUFFER_DEFAULT 256)
# MCU 通信蜂鸣器告警开关：0 关闭，1 开启；当前工程默认关闭，需要时可在 CMake 命令行重新打开
set(_RSCF_ENABLE_MCU_LINK_BUZZER_ALARM_DEFAULT 0)
# 运行库初始化旁路开关：当前工具链在本项目上会在 __libc_init_array 阶段异常，默认开启旁路
set(_RSCF_WRAP_LIBC_INIT_ARRAY_DEFAULT 1)
# MCU 通信判离超时，单位毫秒；超过该时间未收到数据则判定离线
set(_RSCF_MCU_LINK_RX_TIMEOUT_MS_DEFAULT 300U)
# 蜂鸣器告警音阶，建议直接填写 buzzer.h 中的枚举常量，例如 OCTAVE_6
set(_RSCF_MCU_LINK_BUZZER_OCTAVE_DEFAULT OCTAVE_6)
# 蜂鸣器告警优先级，建议直接填写 buzzer.h 中的枚举常量，例如 ALARM_LEVEL_ABOVE_MEDIUM
set(_RSCF_MCU_LINK_BUZZER_LEVEL_DEFAULT ALARM_LEVEL_ABOVE_MEDIUM)
# 蜂鸣器告警响度，推荐 0.0f ~ 1.0f
set(_RSCF_MCU_LINK_BUZZER_LOUDNESS_DEFAULT 0.08f)
if(NOT DEFINED RSCF_ENABLE_DEBUG_FAULT_CAMPAIGN)
    set(RSCF_ENABLE_DEBUG_FAULT_CAMPAIGN ${_RSCF_ENABLE_DEBUG_FAULT_CAMPAIGN_DEFAULT})
endif()
if(NOT DEFINED RSCF_ENABLE_MCU_COMM_DEBUG_TRACE)
    set(RSCF_ENABLE_MCU_COMM_DEBUG_TRACE ${_RSCF_ENABLE_MCU_COMM_DEBUG_TRACE_DEFAULT})
endif()
if(NOT DEFINED RSCF_RTT_TERM_UP_BUFFER_SIZE)
    set(RSCF_RTT_TERM_UP_BUFFER_SIZE ${_RSCF_RTT_TERM_UP_BUFFER_DEFAULT})
endif()
if(NOT DEFINED RSCF_BSP_LOG_DIAG_BUFFER_SIZE)
    set(RSCF_BSP_LOG_DIAG_BUFFER_SIZE ${_RSCF_BSP_LOG_DIAG_BUFFER_DEFAULT})
endif()
if(NOT DEFINED RSCF_BSP_LOG_RUNTIME_BUFFER_SIZE)
    set(RSCF_BSP_LOG_RUNTIME_BUFFER_SIZE ${_RSCF_BSP_LOG_RUNTIME_BUFFER_DEFAULT})
endif()
if(NOT DEFINED RSCF_BSP_LOG_PLOT_BUFFER_SIZE)
    set(RSCF_BSP_LOG_PLOT_BUFFER_SIZE ${_RSCF_BSP_LOG_PLOT_BUFFER_DEFAULT})
endif()
if(NOT DEFINED RSCF_ENABLE_MCU_LINK_BUZZER_ALARM)
    set(RSCF_ENABLE_MCU_LINK_BUZZER_ALARM ${_RSCF_ENABLE_MCU_LINK_BUZZER_ALARM_DEFAULT})
endif()
if(NOT DEFINED RSCF_WRAP_LIBC_INIT_ARRAY)
    set(RSCF_WRAP_LIBC_INIT_ARRAY ${_RSCF_WRAP_LIBC_INIT_ARRAY_DEFAULT})
endif()
if(NOT DEFINED RSCF_MCU_LINK_RX_TIMEOUT_MS)
    set(RSCF_MCU_LINK_RX_TIMEOUT_MS ${_RSCF_MCU_LINK_RX_TIMEOUT_MS_DEFAULT})
endif()
if(NOT DEFINED RSCF_MCU_LINK_BUZZER_OCTAVE)
    set(RSCF_MCU_LINK_BUZZER_OCTAVE ${_RSCF_MCU_LINK_BUZZER_OCTAVE_DEFAULT})
endif()
if(NOT DEFINED RSCF_MCU_LINK_BUZZER_LEVEL)
    set(RSCF_MCU_LINK_BUZZER_LEVEL ${_RSCF_MCU_LINK_BUZZER_LEVEL_DEFAULT})
endif()
if(NOT DEFINED RSCF_MCU_LINK_BUZZER_LOUDNESS)
    set(RSCF_MCU_LINK_BUZZER_LOUDNESS ${_RSCF_MCU_LINK_BUZZER_LOUDNESS_DEFAULT})
endif()
if(RSCF_C_MINIMAL_BRINGUP)
    set(_RSCF_C_MINIMAL_BRINGUP_DEF 1)
else()
    set(_RSCF_C_MINIMAL_BRINGUP_DEF 0)
endif()

target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
        RSCF_C_PROJECT=1
        RSCF_C_MINIMAL_BRINGUP=${_RSCF_C_MINIMAL_BRINGUP_DEF}
        RSCF_ENABLE_DEBUG_FAULT_CAMPAIGN=${RSCF_ENABLE_DEBUG_FAULT_CAMPAIGN}
        MCU_COMM_DEBUG_TRACE=${RSCF_ENABLE_MCU_COMM_DEBUG_TRACE}
        BUFFER_SIZE_UP=${RSCF_RTT_TERM_UP_BUFFER_SIZE}
        BSP_LOG_DIAG_BUFFER_SIZE=${RSCF_BSP_LOG_DIAG_BUFFER_SIZE}
        BSP_LOG_RUNTIME_BUFFER_SIZE=${RSCF_BSP_LOG_RUNTIME_BUFFER_SIZE}
        BSP_LOG_PLOT_BUFFER_SIZE=${RSCF_BSP_LOG_PLOT_BUFFER_SIZE}
        RSCF_ENABLE_MCU_LINK_BUZZER_ALARM=${RSCF_ENABLE_MCU_LINK_BUZZER_ALARM}
        RSCF_WRAP_LIBC_INIT_ARRAY=${RSCF_WRAP_LIBC_INIT_ARRAY}
        RSCF_MCU_LINK_RX_TIMEOUT_MS=${RSCF_MCU_LINK_RX_TIMEOUT_MS}
        RSCF_MCU_LINK_BUZZER_OCTAVE=${RSCF_MCU_LINK_BUZZER_OCTAVE}
        RSCF_MCU_LINK_BUZZER_LEVEL=${RSCF_MCU_LINK_BUZZER_LEVEL}
        RSCF_MCU_LINK_BUZZER_LOUDNESS=${RSCF_MCU_LINK_BUZZER_LOUDNESS}
)

if(RSCF_WRAP_LIBC_INIT_ARRAY)
    target_link_options(${CMAKE_PROJECT_NAME} PRIVATE -Wl,--wrap=__libc_init_array)
endif()

# Add compiler options - 这里放编译器选项
#target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE
#        -Wno-gnu-binary-literal # <-- 把它移到这里
#)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
        stm32cubemx
        CMSISDSP
        # ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/Lib_Microros/Lib/libmicroros.a
        # Add user defined libraries
)


# Post-build commands for generating hex and bin files
# Different commands for different toolchains
if(CMAKE_C_COMPILER_ID STREQUAL "ARMClang")
    # AC6 fromelf syntax
    add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
            COMMAND ${CMAKE_OBJCOPY} --i32combined --output=${PROJECT_BINARY_DIR}/${CMAKE_PROJECT_NAME}.hex $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
            COMMAND ${CMAKE_OBJCOPY} --bincombined --output=${PROJECT_BINARY_DIR}/${CMAKE_PROJECT_NAME}.bin $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
    )
else()
    # GCC objcopy syntax
    add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
            COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${PROJECT_BINARY_DIR}/${CMAKE_PROJECT_NAME}.hex
            COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${PROJECT_BINARY_DIR}/${CMAKE_PROJECT_NAME}.bin
    )
endif()

find_program(STM32_PROGRAMMER_CLI NAMES STM32_Programmer_CLI STM32_Programmer_CLI.exe)
find_program(ST_FLASH NAMES st-flash st-flash.exe)
find_program(OPENOCD_EXE NAMES openocd openocd.exe)
find_program(POWERSHELL_EXECUTABLE NAMES powershell pwsh)

set(JLINK_EXE "" CACHE FILEPATH "Path to the J-Link Commander executable")
set(JLINK_DEVICE "STM32F407IGHx" CACHE STRING "J-Link target device name")
set(JLINK_INTERFACE "SWD" CACHE STRING "J-Link target interface")
set(JLINK_SPEED_KHZ "4000" CACHE STRING "J-Link target speed in kHz")
set(JLINK_SERIAL "" CACHE STRING "J-Link probe serial number")

if (NOT JLINK_EXE)
    find_program(JLINK_EXE_HINT NAMES JLink JLink.exe JLinkExe JLinkExe.exe)
    if (JLINK_EXE_HINT)
        set(JLINK_EXE "${JLINK_EXE_HINT}" CACHE FILEPATH "Path to the J-Link Commander executable" FORCE)
    endif ()
endif ()

if (CMAKE_HOST_WIN32 AND POWERSHELL_EXECUTABLE AND JLINK_EXE)
    set(FLASH_JLINK_COMMAND
            ${POWERSHELL_EXECUTABLE}
            -ExecutionPolicy Bypass
            -File ${CMAKE_SOURCE_DIR}/scripts/flash_jlink.ps1
            -FirmwarePath ${PROJECT_BINARY_DIR}/${CMAKE_PROJECT_NAME}.elf
            -JLinkExe ${JLINK_EXE}
            -Device ${JLINK_DEVICE}
            -Interface ${JLINK_INTERFACE}
            -SpeedKHz ${JLINK_SPEED_KHZ}
    )

    if (JLINK_SERIAL)
        list(APPEND FLASH_JLINK_COMMAND -SerialNumber ${JLINK_SERIAL})
    endif ()

    add_custom_target(flash_jlink
            DEPENDS ${CMAKE_PROJECT_NAME}
            COMMAND ${FLASH_JLINK_COMMAND}
            VERBATIM
    )
elseif (CMAKE_HOST_WIN32 AND POWERSHELL_EXECUTABLE)
    add_custom_target(flash_jlink
            COMMAND ${CMAKE_COMMAND} -E echo "J-Link Commander not found. Add it to PATH or set JLINK_EXE."
    )
else ()
    add_custom_target(flash_jlink
            COMMAND ${CMAKE_COMMAND} -E echo "flash_jlink is only supported on Windows PowerShell in this repository."
    )
endif ()

if (STM32_PROGRAMMER_CLI)
    add_custom_target(flash
            DEPENDS ${CMAKE_PROJECT_NAME}
            COMMAND ${STM32_PROGRAMMER_CLI} -c port=SWD mode=UR -w ${PROJECT_BINARY_DIR}/${CMAKE_PROJECT_NAME}.hex -v -rst
    )
elseif (ST_FLASH)
    add_custom_target(flash
            DEPENDS ${CMAKE_PROJECT_NAME}
            COMMAND ${ST_FLASH} --reset write ${PROJECT_BINARY_DIR}/${CMAKE_PROJECT_NAME}.bin 0x08000000
    )
else ()
    add_custom_target(flash
            COMMAND ${CMAKE_COMMAND} -E echo "No STLink tool found. Install STM32CubeProgrammer or stlink."
    )
endif ()

if (CMAKE_HOST_WIN32 AND POWERSHELL_EXECUTABLE AND OPENOCD_EXE)
    add_custom_target(flash_openocd_daplink
            DEPENDS ${CMAKE_PROJECT_NAME}
            COMMAND ${POWERSHELL_EXECUTABLE}
                    -ExecutionPolicy Bypass
                    -File ${CMAKE_SOURCE_DIR}/scripts/flash_openocd_daplink.ps1
                    -OpenOcdExe ${OPENOCD_EXE}
                    -ConfigFile ${CMAKE_SOURCE_DIR}/daplink-stm32f4.cfg
                    -HexFile ${PROJECT_BINARY_DIR}/${CMAKE_PROJECT_NAME}.hex
            VERBATIM
    )
elseif (CMAKE_HOST_WIN32 AND POWERSHELL_EXECUTABLE)
    add_custom_target(flash_openocd_daplink
            COMMAND ${CMAKE_COMMAND} -E echo "OpenOCD not found. Add it to PATH or install it."
    )
else ()
    add_custom_target(flash_openocd_daplink
            COMMAND ${CMAKE_COMMAND} -E echo "flash_openocd_daplink is only supported on Windows PowerShell in this repository."
    )
endif ()
