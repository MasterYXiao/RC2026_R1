---
name: rscf-a-toolchain
description: STM32 cross-compilation toolchain management with intelligent path detection, interactive configuration, and multi-toolchain support (GCC, AC6, ST-Clang). Use when (1) building STM32 projects, (2) configuring toolchain paths, (3) setting up cross-compilation environment, (4) migrating toolchain to new projects, (5) managing chip-specific resources, or (6) initializing CMakeLists.txt for new projects.
---

# RSCF_A STM32 Toolchain Management

Manage STM32 cross-compilation toolchains for embedded projects.

## Features

- **Intelligent Path Detection**: Auto-detects toolchains from system environment variables
- **Interactive Configuration**: Prompts for path input when toolchain not found
- **Portable Design**: Uses relative paths, easy to migrate to new projects
- **Multi-Toolchain Support**: GCC, AC6 (ARM Compiler 6), ST-Clang
- **Chip-Specific Resources**: Organized by chip type for easy expansion

## Supported Toolchains

| Toolchain | Description | Recommended Phase |
|-----------|-------------|-------------------|
| **GCC** | GNU Arm Embedded Toolchain | Development |
| **AC6** | ARM Compiler 6 (Keil MDK) | Production |
| **ST-Clang** | ST-ARM-Clang | Testing |

## Quick Start

### 1. Build Project

```bash
# GCC build (Debug)
./build_tools/scripts/build_fast.sh GCC Debug

# GCC build (Release)
./build_tools/scripts/build_fast.sh GCC Release

# Clean build
./build_tools/scripts/build_fast.sh GCC Debug true

# Parallel build with custom job count
./build_tools/scripts/build_fast.sh GCC Debug false $(nproc)
```

### 2. Setup Environment (Optional)

```bash
# Setup GCC environment
source build_tools/env/setup_toolchain_env.sh

# The environment is auto-configured, no manual setup needed
```

## AC6 编译指南

### AC6 编译命令

**Linux (Bash):**
```bash
# 使用项目构建脚本（推荐）
./build_tools/scripts/build_fast.sh AC6 Debug true

# 使用 skills 脚本
./build_tools/env/setup_toolchain_env.sh AC6
cmake -B build_ac6 -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/armclang-toolchain.cmake
cmake --build build_ac6 --parallel 16
```

**PowerShell 脚本示例（Windows）:**

```powershell
# 使用项目构建脚本（推荐）
./build_tools/scripts/build_fast.ps1 -Toolchain AC6 -BuildType Debug -Clean -Jobs 16

# 使用 skills 脚本
./scripts/build_ac6.ps1 -BuildType Debug -Clean
```

> 说明：Linux 下优先使用 `build_fast.sh`，Windows 下可使用 `build_fast.ps1` 或 `./scripts/*.ps1`。

### AC6 编译注意事项

1. **ARMASM语法文件编译**
   - ARMASM语法文件（如启动文件）需要使用`armasm.exe`编译，不是`armclang.exe`
   - CMake不原生支持ARMASM，需要使用`add_custom_command`

2. **FPU参数差异**
   - armclang使用: `fpv5-sp-d16`
   - armasm使用: `FPv5-SP`

3. **Scatter文件配置**
   - 使用`ARM_LIB_STACKHEAP`简化栈堆配置
   - 避免内存区域重叠

4. **启动文件要求**
   - 必须包含栈和堆区域定义
   - 必须导出`__initial_sp`符号

### AC6 编译错误解决

| 错误类型 | 错误信息 | 解决方案 |
|----------|----------|----------|
| 汇编语法错误 | `invalid instruction` | 使用armasm.exe编译ARMASM文件 |
| FPU参数错误 | `Argument 'fpv5-sp-d16' not permitted` | 改用`FPv5-SP` |
| 符号未定义 | `Bad symbol '__initial_sp'` | 添加栈区域定义 |
| ARM库未找到 | `Unable to find ARM libraries` | 简化Scatter文件配置 |

详细错误解决请参考: [build_tools/AC6/AC6_BUILD_SUCCESS_GUIDE.md](../../../build_tools/AC6/AC6_BUILD_SUCCESS_GUIDE.md)

## Path Detection Logic

When a toolchain path is not configured, the system follows this priority:

### Linux (Ubuntu 22.04)
1. **Environment Variables**: Check `~/stm32cubeclt` and system PATH
2. **Default Paths**: `~/stm32cubeclt/GNU-tools-for-STM32/bin` for GCC
3. **Interactive Input**: Prompt user for path

### Windows
1. **JSON Configuration**: Check `resources/config/toolchain_paths.json`
2. **Environment Variables**: Scan system environment variables
3. **PATH Search**: Search in system PATH
4. **Default Paths**: Check common installation locations
5. **Interactive Input**: Prompt user for path

### Environment Variables Detected

| Toolchain | Environment Variables (Linux) | Environment Variables (Windows) |
|-----------|------------------------------|--------------------------------|
| GCC | `GCC_ARM_PATH`, `GNU_TOOLS_FOR_STM32`, `PATH` | `GCC_ARM_PATH`, `GNU_TOOLS_FOR_STM32` |
| AC6 | `ARMCLANG_PATH`, `ARM_COMPILER_6` | `ARMCLANG_PATH`, `ARM_COMPILER_6`, `KEIL_PATH` |
| ST-Clang | `STARM_CLANG_PATH`, `ST_ARM_CLANG` | `STARM_CLANG_PATH`, `ST_ARM_CLANG` |

## Directory Structure

```
./
├── SKILL.md                           # This file
├── scripts/                           # Build scripts
│   ├── init_cmakelists.ps1           # CMakeLists initializer
│   ├── setup_env.ps1                 # Environment setup
│   ├── build_gcc.ps1                 # GCC build
│   ├── build_ac6.ps1                 # AC6 build
│   ├── build_stclang.ps1             # ST-Clang build
│   └── check_toolchain.ps1           # Toolchain checker
├── references/                        # Reference documents
│   ├── toolchain_comparison.md
│   └── scatter_files.md
└── resources/                         # Portable resources
    ├── config/
    │   └── toolchain_paths.json      # Path configuration
    ├── templates/
    │   └── CMakeLists.template.txt   # CMake template
    ├── cmake/                         # Toolchain files
    │   ├── gcc-arm-none-eabi.cmake
    │   ├── armclang-toolchain.cmake
    │   └── starm-clang-toolchain.cmake
    └── chips/                         # Chip-specific files
        ├── STM32F427/
        │   ├── STM32F427.svd
        │   ├── stm32f427.cfg
        │   └── scatter/RC2025.sct
        └── STM32H723/
            └── scatter/RSCF_A.sct
```

## Build Script Parameters

### Common Build Parameters

| Parameter | Description | Default |
|-----------|-------------|---------|
| `-BuildType` | Debug, Release, or MinSizeRel | Release |
| `-Clean` | Clean build directory | False |
| `-BuildDir` | Build directory name | build_gcc/build_ac6/build_stclang |
| `-Jobs` | Parallel jobs | 16 |
| `-ToolchainFile` | Custom toolchain file | Auto-detect |

### AC6-Specific Parameters

| Parameter | Description |
|-----------|-------------|
| `-ScatterFile` | Custom scatter file path |

## Toolchain Comparison

| Feature | GCC | AC6 | ST-Clang |
|---------|-----|-----|----------|
| License | GPL-3.0 | Commercial | Apache-2.0 |
| Compile Speed | Baseline | 41% faster | 17% faster |
| Code Size | Baseline | 11% smaller | 3.5% smaller |
| Runtime Perf | Baseline | 13% faster | 6% faster |
| Debug Support | Excellent | Good | Good |
| ARMASM Support | No | Yes (armasm.exe) | No |

## Troubleshooting

### Toolchain Not Found

**Linux:**
1. Run `source build_tools/env/setup_toolchain_env.sh GCC` to setup environment
2. Check if toolchain is installed in `~/stm32cubeclt`
3. Verify PATH includes toolchain bin directory

**Windows:**
1. Run `./build_tools/env/setup_toolchain_env.sh` and complete interactive prompt
2. Enter the correct path when prompted
3. Configuration will be saved automatically

### AC6 Build Errors

1. **ARMASM syntax errors**: Ensure using `armasm.exe` for ARMASM files
2. **FPU parameter errors**: Use `FPv5-SP` for armasm, `fpv5-sp-d16` for armclang
3. **Symbol undefined**: Add stack/heap definitions in startup file
4. **Library not found**: Simplify scatter file with `ARM_LIB_STACKHEAP`

### CMake Not Found

**Linux:**
```bash
sudo apt install cmake
```

**Windows:**
```bash
winget install Kitware.CMake
```

### Ninja Not Found

**Linux:**
```bash
sudo apt install ninja-build
```

**Windows:**
```bash
winget install Ninja-build.Ninja
```

## References

- [AC6 Build Success Guide](../../../build_tools/AC6/AC6_BUILD_SUCCESS_GUIDE.md)
- [AC6 Build Errors Log](../../../build_tools/build_error_logs/ac6_build_errors_20260221.md)
- [Toolchain Comparison](references/toolchain_comparison.md)
- [Scatter Files](references/scatter_files.md)
