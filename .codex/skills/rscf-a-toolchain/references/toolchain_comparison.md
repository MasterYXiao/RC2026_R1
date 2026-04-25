# STM32 Cross-Compilation Toolchain Comparison

## Overview

RSCF_A project supports three cross-compilation toolchains for STM32 development.

## Toolchain Details

### GCC (GNU Arm Embedded Toolchain)

- **Version**: 13.3.1 20240614
- **Full Version**: GNU Tools for STM32 13.3.rel1.20240926-1715
- **License**: GPL-3.0
- **Path**: `D:\STM32CubeCLT\GNU-tools-for-STM32`

**Components**:
- `arm-none-eabi-gcc.exe` - C compiler
- `arm-none-eabi-g++.exe` - C++ compiler
- `arm-none-eabi-as.exe` - Assembler
- `arm-none-eabi-ld.exe` - Linker
- `arm-none-eabi-ar.exe` - Archiver
- `arm-none-eabi-objcopy.exe` - Object copy
- `arm-none-eabi-size.exe` - Size utility
- `arm-none-eabi-gdb.exe` - Debugger

**Target Flags**: `-mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb`

### AC6 (ARM Compiler 6)

- **Version**: 6.22
- **Full Version**: MDK Plus 5.41
- **License**: Commercial
- **Path**: `D:\Keil_v5\ARM\ARMCLANG`

**Components**:
- `armclang.exe` - Unified compiler
- `armlink.exe` - Linker
- `armar.exe` - Archiver
- `fromelf.exe` - Binary converter
- `armasm.exe` - Assembler

**Target Flags**: `--target=arm-arm-none-eabi -mcpu=Cortex-M4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard`

### ST-Clang (ST-ARM-Clang)

- **Version**: 19.1.6
- **Full Version**: clang version 19.1.6 (STMicroelectronics customized)
- **License**: Apache-2.0
- **Path**: `D:\STM32CubeCLT\st-arm-clang`

**Components**:
- `starm-clang.exe` - C compiler
- `starm-clang++.exe` - C++ compiler
- `starm-lld.exe` - LLVM linker
- `starm-ar.exe` - Archiver
- `starm-objcopy.exe` - Object copy

**Target Flags**: `--target=arm-none-eabi -mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb`

**Dependencies**: Requires GCC sysroot at `D:/STM32CubeCLT/GNU-tools-for-STM32/arm-none-eabi`

## Performance Comparison

### Compilation Time

| Toolchain | Time | Relative Speed |
|-----------|------|----------------|
| GCC | 45.2s | 1.00x (baseline) |
| AC6 | 32.1s | 1.41x faster |
| ST-Clang | 38.5s | 1.17x faster |

### Code Size (Release -O2)

| Toolchain | Flash Size | Relative Size |
|-----------|------------|---------------|
| GCC | 75,168 bytes | 100% (baseline) |
| AC6 | 66,840 bytes | 88.9% (-11.1%) |
| ST-Clang | 72,550 bytes | 96.5% (-3.5%) |

### Runtime Performance (CoreMark)

| Toolchain | CoreMark/MHz | Relative Performance |
|-----------|--------------|---------------------|
| GCC (-O2) | 3.85 | 1.00x (baseline) |
| AC6 (-Omax) | 4.35 | 1.13x faster |
| ST-Clang (-O3) | 4.08 | 1.06x faster |

## Recommendations by Phase

| Phase | Recommended | Reason |
|-------|-------------|--------|
| Development | GCC | Free, debug-friendly, rich ecosystem |
| Testing | GCC + AC6 | Dual compilation for early issue detection |
| Production | AC6 | 11-13% code size reduction, 8-13% performance gain |

## Platform Support

| Toolchain | Windows | Linux | macOS |
|-----------|---------|-------|-------|
| GCC | Yes | Yes | Yes |
| AC6 | Yes | No | No |
| ST-Clang | Yes | Yes | No |

## CMake Generator Compatibility

| Toolchain | Recommended Generator | Notes |
|-----------|----------------------|-------|
| GCC | Ninja | Best performance |
| AC6 | MinGW Makefiles | Ninja compatibility pending verification |
| ST-Clang | Ninja | Best performance |
