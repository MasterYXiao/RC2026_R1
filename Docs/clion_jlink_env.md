# CLion + J-Link 环境说明

本文按 JetBrains CLion 和 SEGGER 官方文档整理，适用于当前项目的 Windows + J-Link 开发环境。

## 官方文档

- CLion Toolchains: https://www.jetbrains.com/help/clion/how-to-create-toolchain-in-clion.html
- CLion CMake Presets: https://www.jetbrains.com/help/clion/cmake-presets.html
- CLion Embedded GDB Server: https://www.jetbrains.com/help/clion/embedded-gdb-server.html
- SEGGER J-Link GDB Server: https://kb.segger.com/J-Link_GDB_Server
- SEGGER J-Link Commander: https://kb.segger.com/J-Link_Commander

## 本机已确认可用路径

- STM32CubeCLT: `D:\robot\software\STM32CubeCLT_1.19.0`
- J-Link: `D:\robot\software\jlink_864\JLink_V864`
- `arm-none-eabi-gcc.exe`: `D:\robot\software\STM32CubeCLT_1.19.0\GNU-tools-for-STM32\bin\arm-none-eabi-gcc.exe`
- `arm-none-eabi-gdb.exe`: `D:\robot\software\STM32CubeCLT_1.19.0\GNU-tools-for-STM32\bin\arm-none-eabi-gdb.exe`
- `JLink.exe`: `D:\robot\software\jlink_864\JLink_V864\JLink.exe`
- `JLinkGDBServerCL.exe`: `D:\robot\software\jlink_864\JLink_V864\JLinkGDBServerCL.exe`

## 1. Toolchain

按 JetBrains 官方文档，在 Windows 下建议使用 `System` 类型 Toolchain，然后把交叉编译工具逐项指到 STM32CubeCLT。

打开 `Settings | Build, Execution, Deployment | Toolchains`，确认以下路径：

- CMake: `D:\robot\software\STM32CubeCLT_1.19.0\CMake\bin\cmake.exe`
- Ninja: `D:\robot\software\STM32CubeCLT_1.19.0\Ninja\bin\ninja.exe`
- C Compiler: `D:\robot\software\STM32CubeCLT_1.19.0\GNU-tools-for-STM32\bin\arm-none-eabi-gcc.exe`
- C++ Compiler: `D:\robot\software\STM32CubeCLT_1.19.0\GNU-tools-for-STM32\bin\arm-none-eabi-g++.exe`
- Debugger: `D:\robot\software\STM32CubeCLT_1.19.0\GNU-tools-for-STM32\bin\arm-none-eabi-gdb.exe`

注意：

- 调试器必须用 `arm-none-eabi-gdb.exe`，不要用 CLion 自带的 `gdb.exe`。
- 如果你本地已经有一个名为 `STM32` 的 Toolchain，也可以继续沿用它；关键是上面这些可执行文件要指向交叉工具链。

## 2. CMake Preset

仓库已经提供 `CMakePresets.json`，并把 CMake、Ninja、GNU Arm 工具链和 J-Link 安装目录加到了 `Debug` / `Release` 预设环境里。

打开 `Settings | Build, Execution, Deployment | CMake`：

1. 启用 `Debug` preset。
2. 让它作为默认开发配置。
3. 不要再手填 `toolchain file` 和 `build dir`。

编译时直接使用 CLion 自动生成的 `RSCF_C` 目标即可。

## 3. 编译

当前项目已经验证可正常配置和编译：

```powershell
cmake --preset Debug
cmake --build --preset Debug -j16
```

在 CLion 中选择 `Debug` preset 后，直接构建 `RSCF_C` 即可。

## 4. 烧录

项目现在提供了专门的 `flash_jlink` CMake target，供 CLion 直接调用。

行为说明：

- 使用 `JLink.exe` 烧录 `builds/gcc/debug/RSCF_C.elf`
- 自动生成 `logs/flash/jlink_flash_*.log`
- 如果机器上只接了一把 J-Link，会自动选中
- 如果接了多把 J-Link，需要显式指定序列号

多探针时，在 CLion 的 CMake options 中增加：

```text
-DJLINK_SERIAL=<你的J-Link序列号>
```

也可以按需覆盖：

```text
-DJLINK_EXE=D:/robot/software/jlink_864/JLink_V864/JLink.exe
-DJLINK_DEVICE=STM32F407IGHx
-DJLINK_INTERFACE=SWD
-DJLINK_SPEED_KHZ=4000
```

## 5. 调试

按 JetBrains 官方的 `Embedded GDB Server` 配置方式，不需要手工先启动 GDB Server；CLion 会直接拉起 `JLinkGDBServerCL.exe`。

打开 `Run | Edit Configurations...`，新增 `Embedded GDB Server`：

- Debug server: `SEGGER J-Link`
- GDB: `D:\robot\software\STM32CubeCLT_1.19.0\GNU-tools-for-STM32\bin\arm-none-eabi-gdb.exe`
- Executable: `builds/gcc/debug/RSCF_C.elf`
- Device / Target: `STM32F407IGHx`
- Interface: `SWD`
- Speed: `4000 kHz`
- J-Link GDB Server executable: `D:\robot\software\jlink_864\JLink_V864\JLinkGDBServerCL.exe`
- Download executable: `Always`

建议第一次调试前先在 `main` 下断点，然后点击 `Debug`。这样 CLion 会自动下载、复位并停在断点处。

如果你同时接了多把 J-Link，可在配置里指定对应探针，或改用下面的手工脚本方式。

## 6. 手工启动 GDB Server（备用）

如果你想保留“先手工起 server，再让 CLion 连 localhost:2331”的旧流程，可以继续使用：

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\start_jlink_gdb_server.ps1
```

脚本现在支持可选序列号：

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\start_jlink_gdb_server.ps1 -SerialNumber 123456789
```

这个备用流程下，`scripts/clion_jlink_init.gdb` 仍然可用于手工 remote 调试。
