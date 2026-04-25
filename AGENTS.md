# Repository Guidelines

## Project Structure & Module Organization
This repository is an STM32F407 firmware project for DJI C board, built with CMake + Ninja.

- `Core/`, `Drivers/`, `Middlewares/`, `USB_DEVICE/`: STM32CubeMX-generated HAL/RTOS/USB code.
- `USER/BSP/`: board and peripheral wrappers such as CAN, USART, SPI, PWM and logging.
- `USER/Modules/`: reusable modules such as motor, LED, buzzer, Saber, IMU and communication manager.
- `USER/APP/`: application-layer robot logic.
- `Docs/`: project documentation for the C-board project.
- `mcu_comm/`: upper/lower communication package, protocol assets and ROS2-side mirror config.
- `build_tools/`, `cmake/`, `CMakeLists.txt`, `CMakePresets.json`: build, flash and toolchain configuration.

## Current Board Facts

- MCU: `STM32F407IGHx`
- Clock: `SYSCLK 168 MHz`, `HSE 12 MHz`
- `CAN1`: `PD0/PD1`, `1 Mbps`
- `CAN2`: `PB5/PB6`, `1 Mbps`
- Board silk `UART2` -> `USART1 (PA9/PB7)`, `115200 8N1`, used for MCU-to-MCU communication
- Board silk `UART1` -> `USART6 (PG14/PG9)`, `115200 8N1`, used for Saber / external serial IMU
- PC communication: `USB_OTG_FS CDC`
- Board IMU: `BMI088` on `SPI1`

## STM32CubeMX Generated Code Rule

- Do not directly modify STM32CubeMX-generated files.
- This prohibition includes `Core/`, `Drivers/`, `Middlewares/`, `USB_DEVICE/` and any other files generated from the `.ioc` project.
- Do not manually edit even `USER CODE` regions inside those generated files for this repository.
- If clock, pinmux, DMA, USB, FreeRTOS or peripheral-init changes are required, modify `/home/xuan/RC2026/STM32/RSCF_C/RSCF_C.ioc` in STM32CubeMX and regenerate the project first.
- After regeneration, rebuild and verify the project before continuing with business-layer work.

## Build, Test, and Development Commands

- Configure + build (default GCC preset):
  - `cmake --preset Debug`
  - `cmake --build --preset Debug -j16`
- Release build:
  - `cmake --preset Release`
  - `cmake --build --preset Release -j16`
- Explicit GCC build dir:
  - `cmake -S . -B build_gcc -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/gcc-arm-none-eabi.cmake -DCMAKE_BUILD_TYPE=Debug`
  - `cmake --build build_gcc -j16`
- Flash target:
  - `cmake --build build_gcc --target flash`

## Coding Style & Naming Conventions

- Language standard is `C11`.
- Keep include dependencies minimal and local to each module.
- Follow existing file templates in `Docs/templates/头文件编写格式.txt` and `Docs/templates/源文件编写格式.txt`.
- Preserve the indentation and naming style used by the surrounding file.
- Prefer concise Chinese comments when adding or changing comments.

## Documentation Governance

- Keep long-term project docs under `Docs/`.
- Keep communication-specific docs under `mcu_comm/docs/`.
- Do not reintroduce root-level temporary plans, debug logs, archives or build outputs.
- `builds/`, `logs/`, `archive/` and similar temporary directories are local artifacts and should remain ignored or recreated locally when needed.

## Testing Guidelines

- No root-level unit-test framework is configured; validation is build plus hardware smoke test.
- For each change, at minimum:
  - Build one configuration successfully.
  - Rebuild with a second toolchain when touching startup, linker or toolchain logic.
  - Verify the affected runtime path on hardware when behavior changes.

## BFD-Kit Learning Loop

- `/home/xuan/RC2026/STM32/BFD-Kit` is the source of truth for BFD-Kit maintenance.
- If BFD-Kit content must change, update that repository first, then sync the project copy.
- Final task summaries should state what was learned and which BFD-Kit skill or script was improved when such work is in scope.
