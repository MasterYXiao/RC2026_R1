# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

`RSCF_C` is the DJI C-board firmware for NCU Robocon, running on **STM32F407IGHx** (Cortex-M4F, 168 MHz) with FreeRTOS. Built with CMake + Ninja, targeting `arm-none-eabi-gcc` by default.

**Hardware summary:**
- CAN1 (PD0/PD1) + CAN2 (PB5/PB6) at 1 Mbps — motor buses
- Board silk UART2 → USART1 (PA9/PB7, 115200) — MCU-to-MCU
- Board silk UART1 → USART6 (PG14/PG9, 115200) — Saber IMU
- USB OTG FS CDC — primary PC communication
- BMI088 IMU on SPI1
- RGB LED (PH10/PH11/PH12), Buzzer (TIM4_CH3/PD14)

## Build Commands

```bash
# Preset builds (recommended)
cmake --preset Debug && cmake --build --preset Debug -j16
cmake --preset Release && cmake --build --preset Release -j16

# Explicit GCC build
cmake -S . -B build_gcc -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=cmake/gcc-arm-none-eabi.cmake \
  -DCMAKE_BUILD_TYPE=Debug
cmake --build build_gcc -j16

# Flash (auto-detects STM32_Programmer_CLI or st-flash)
cmake --build build_gcc --target flash
```

Alternative toolchain files exist in `cmake/` for AC6 (`armclang-toolchain.cmake`) and ST-ARM-Clang (`starm-clang-toolchain.cmake`), but GCC is the primary toolchain.

## Minimal Bringup Mode

`RSCF_C_MINIMAL_BRINGUP` is **OFF by default** (full firmware). When enabled, compiles only:
- `BSP/bsp_init`, `BSP/bsp_dwt`, `BSP/bsp_log`
- `Modules/led`
- `Modules/ros/startTask`

To build a minimal hardware-validation firmware instead, pass `-DRSCF_C_MINIMAL_BRINGUP=ON`:

```bash
cmake --preset Debug -DRSCF_C_MINIMAL_BRINGUP=ON
cmake --build --preset Debug -j16
```

## Code Architecture

All hand-written code lives in `USER/`, organized in three layers with strict dependency direction:

```
USER/APP/          ← Robot-specific business logic (depends on Modules + BSP)
USER/Modules/      ← Reusable middleware (depends on BSP, never on APP)
USER/BSP/          ← Hardware wrappers (no cross-layer dependencies)
```

**Key architectural patterns:**
- **Instance registration** — motors, CAN buses, UART ports, daemon monitors register at runtime via init functions (not compile-time hardcoded)
- **Weak-symbol callbacks** — `robot_interface.c` provides `__attribute__((weak))` defaults; APP code overrides them
- **Publish-subscribe** — `Modules/message_center/` decouples producers/consumers with named topics
- **Pluggable transports** — `Modules/comm_manager/transports/` implements USB CDC, UART, or CAN transport via a function-pointer interface
- **Compile-time board selection** — `ONE_BOARD`, `CHASSIS_BOARD`, `GIMBAL_BOARD` macros control which subsystems compile

### APP Layer (`USER/APP/`)

| Path | Purpose |
|------|---------|
| `robot.c` | System entry: `RobotInit()` called from `main()`, `RobotTask()` at 200 Hz |
| `robot_task.h` | FreeRTOS task creation — all task bodies defined here |
| `robot_interface.c` | PC communication bridge, PID-based protocol routing |
| `robot_def.h` | Board selection macros, shared control-data structs |
| `data_def.c/.h` | Protocol data structures and PID allocation table |
| `chassis/` | Mecanum-O chassis: kinematics, odometry, motor registration |
| `cmd/` | Control-plane command/state business logic |
| `gimbal/`, `arm/`, `BT/` | Placeholder subsystems (not yet implemented) |

### Modules Layer (`USER/Modules/`)

| Module | Purpose |
|--------|---------|
| `motor/` | Multi-vendor motor abstraction (DJI/DM/HT/LK + servo/stepper), triple-loop PID, 1 kHz control task |
| `algorithm/` | PID (basic + advanced 8-flag controller), Kalman filter, CRC, coordinate transforms |
| `comm_manager/` | Custom binary protocol (`0x52 0x43` header, CRC-16) with pluggable transport |
| `message_center/` | Lightweight pub-sub for inter-task data flow (e.g., IMU → chassis) |
| `imu/` | Saber IMU driver (UART), publishes to message center as `"saber_imu"` |
| `daemon/` | Watchdog/health monitoring (up to 64 instances, 100 Hz check) |
| `led/` | 8-channel status LED controller with heartbeat patterns |
| `can_comm/` | Multi-board CAN communication with CRC and daemon integration |
| `alarm/` | Buzzer with pipeline sequencing |

### BSP Layer (`USER/BSP/`)

Wrappers for: `can`, `usart`, `spi`, `iic`, `pwm`, `tim`, `gpio`, `flash`, `dwt` (cycle-counter timing), `log` (RTT-backed).

## FreeRTOS Tasks

Created in `OSTaskInit()` (called from `RobotInit()`):

| Task | Rate | Stack | Purpose |
|------|------|-------|---------|
| `motortask` | 1 kHz | 256 | Motor PID closed-loop control |
| `chassisodomtask` | 500 Hz | 256 | Odometry sampling + forward kinematics |
| `robottask` | 200 Hz | 1024 | Core robot control (CMD, chassis, gimbal) |
| `chassistask` | 200 Hz | 256 | Chassis motion control loop |
| `daemontask` | 100 Hz | 128 | Watchdog health monitoring, LED, buzzer |
| `robotcommtx` | 100 Hz | 512 | PC communication TX (periodic + event-driven) |
| `robotcommrx` | Semaphore | 512 | PC communication RX (protocol parsing) |
| `saberimutopic` | Event | 256 | Publishes Saber IMU data to message center |
| `servotask` | Configurable | 256 | PWM servo motor control |

## Initialization Flow

Called from `main()` before FreeRTOS scheduler starts:

1. `__disable_irq()` → `BSPInit()` (DWT + logging)
2. `LedStatusInit()` → `SaberInit()` (IMU on UART)
3. `SemaphoreInit()` → `DebugFaultInit()`
4. `RobotCmdInit()` → `Chassis()` (motors + kinematics)
5. `OSTaskInit()` (creates all tasks)
6. `RobotInterfaceInit()` (protocol + transport + PID callbacks)
7. `__enable_irq()` → scheduler starts

## Core Constraints

- **Never manually edit** files in `Core/`, `Src/`, `Inc/`, `Drivers/`, `Middlewares/`, `USB_DEVICE/` — all generated by STM32CubeMX from `RSCF_C.ioc`. Use `rscf-a-hal-editor` skill if HAL changes are unavoidable.
- Hardware/pin/clock changes must go through `RSCF_C.ioc` regeneration.
- All new code goes in `USER/` only.
- Do not reintroduce `RSCF_A` project names, `UART7` assumptions, or `ttyUSB0`-only serial examples.
- Use `/* */` block comments only (never `//`). Comments in Chinese. See `.claude/rules/code_style_rules.md` for full style guide.

## Communication Config

- Device snapshot: `mcu_comm/config/mcu_one_config.json` (MID=0x05, USART1, 115200)
- USB CDC serial: `mcu_comm/config/mcu_one_serial_usb_cdc.yaml`
- ROS2 mirror: `mcu_comm/ros2_package/config/mcu_one_serial_usb_cdc.yaml`

## Useful References

- `README.md` — project overview
- `Docs/硬件配置说明.md` — pin assignments, clock tree, peripheral config
- `Docs/文档索引_自研精简版.md` — documentation index
- `Docs/架构介绍与开发指南.md` — architecture and development guide
- `mcu_comm/docs/DEVELOPMENT.md` — mcu_comm development workflow
- `AGENTS.md` — extended agent guidance (BFD-Kit workflow, coding style details)
