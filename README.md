# RSCF_C

`RSCF_C` 是 NCU Robocon 电控项目在 DJI C 板上的 STM32F407 固件工程。当前目录已经按 C 板硬件资源重新收口，顶层说明、文档入口、通信样例配置和板卡资料均以 C 板为准。

## 当前工程范围

- 板卡：DJI C 板，`STM32F407IGHx`
- 时钟：`HSE 12 MHz`，`SYSCLK 168 MHz`
- 电机总线：`CAN1` + `CAN2`，均为 `1 Mbps`
- MCU 间通信：开发板丝印 `UART2`，实际为 `USART1`，`115200 8N1`
- 上下位机通信：`USB OTG FS CDC`
- 外部 IMU / Saber：开发板丝印 `UART1`，实际为 `USART6`，`115200 8N1`
- 板载传感器：`BMI088`，`SPI1`
- 已纳入中间层：`Motor`、`LED`、`buzzer`、`Saber`、`mcu_comm`

## C 板硬件映射

| 功能 | 开发板接口 / STM32 实例 | 引脚 | 当前配置 | 说明 |
|------|--------------------------|------|----------|------|
| MCU 间通信 | 丝印 `UART2` / `USART1` | `PA9 TX` / `PB7 RX` | `115200 8N1` | C 板手册中该接口对应 `USART1` |
| 外部串口 IMU | 丝印 `UART1` / `USART6` | `PG14 TX` / `PG9 RX` | `115200 8N1` | 当前用于 `Saber` |
| 上下位机通信 | `USB_OTG_FS` | `PA11 DM` / `PA12 DP` | `CDC Device` | 与 PC 的主要通信链路 |
| CAN 总线 1 | `CAN1` | `PD0 RX` / `PD1 TX` | `1 Mbps` | 电机总线 |
| CAN 总线 2 | `CAN2` | `PB5 RX` / `PB6 TX` | `1 Mbps` | 电机总线 |
| BMI088 | `SPI1` | `PB3/PB4/PA7` | 主模式 | `ACC_CS=PA4`，`GYRO_CS=PB0` |
| RGB LED | GPIO | `PH10` / `PH11` / `PH12` | 推挽输出 | 蓝 / 绿 / 红 |
| 蜂鸣器 | `TIM4_CH3` | `PD14` | PWM | 板载蜂鸣器 |

## 工程目录

```text
RSCF_C/
├── Core/ Drivers/ Middlewares/ USB_DEVICE/
│   └── STM32CubeMX 生成代码
├── USER/
│   ├── BSP/          # 板级驱动封装
│   ├── Modules/      # Motor / LED / buzzer / Saber / IMU / 通信等模块
│   └── APP/          # 应用层逻辑
├── Docs/
│   ├── 开发板说明书/  # C 板官方资料
│   ├── ioc_json/     # RSCF_C.ioc 解析结果
│   └── *.md          # 项目文档入口
├── mcu_comm/
│   ├── config/       # 当前通信配置样例
│   └── docs/         # 当前有效通信文档
├── build_tools/      # 构建、烧录、调试脚本
├── cmake/
├── RSCF_C.ioc
└── CMakeLists.txt
```

## 文档入口

- 项目文档入口：[Docs/README.md](Docs/README.md)
- 硬件资源说明：[Docs/硬件配置说明.md](Docs/硬件配置说明.md)
- 文档索引：[Docs/文档索引_自研精简版.md](Docs/文档索引_自研精简版.md)
- C 板手册：
  - [Docs/开发板说明书/RoboMaster  开发板 C 型用户手册.pdf](Docs/%E5%BC%80%E5%8F%91%E6%9D%BF%E8%AF%B4%E6%98%8E%E4%B9%A6/RoboMaster%20%20%E5%BC%80%E5%8F%91%E6%9D%BF%20C%20%E5%9E%8B%E7%94%A8%E6%88%B7%E6%89%8B%E5%86%8C.pdf)
  - [Docs/开发板说明书/RoboMaster开发板C型嵌入式软件教程文档.pdf](Docs/%E5%BC%80%E5%8F%91%E6%9D%BF%E8%AF%B4%E6%98%8E%E4%B9%A6/RoboMaster%E5%BC%80%E5%8F%91%E6%9D%BFC%E5%9E%8B%E5%B5%8C%E5%85%A5%E5%BC%8F%E8%BD%AF%E4%BB%B6%E6%95%99%E7%A8%8B%E6%96%87%E6%A1%A3.pdf)
- MCU 通信文档：[mcu_comm/docs/DEVELOPMENT.md](mcu_comm/docs/DEVELOPMENT.md)

## 开发约束

- `Core/`、`Drivers/`、`Middlewares/`、`USB_DEVICE/` 仅允许通过 `STM32CubeMX` 重新生成，不直接手改。
- 任何外设、时钟、GPIO、DMA、NVIC 变更都应修改 [RSCF_C.ioc](RSCF_C.ioc) 后重新导出。
- 当前仓库已经清理旧工程迁移过程中留下的历史计划文档、归档目录、构建产物和调试日志；后续如需生成临时输出，使用本地忽略目录，不要再把一次性结果长期保留在工程根目录。

## 编译

### Debug

```bash
cmake --preset Debug
cmake --build --preset Debug -j16
```

### Release

```bash
cmake --preset Release
cmake --build --preset Release -j16
```

### 显式 GCC 构建目录

```bash
cmake -S . -B build_gcc -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/gcc-arm-none-eabi.cmake -DCMAKE_BUILD_TYPE=Debug
cmake --build build_gcc -j16
```

### Windows PowerShell 一键构建 / 可选 J-Link 烧录

```powershell
Set-Location <项目根目录>
.\build_tools\windows_build_flash.ps1
```

- 脚本启动后会先让用户输入 `STM32CubeCLT` 安装路径，并自动在该路径下查找 `cmake.exe`、`ninja.exe` 和 `arm-none-eabi-gcc.exe`。
- 构建类型使用方向键上下选择，当前支持 `Debug` 和 `Release`。
- 编译完成后会再用方向键上下选择是否进入 `J-Link` 烧录流程。
- 如果选择烧录，脚本会要求输入 `J-Link` 安装路径，自动识别 `JLink.exe` / `JLinkExe.exe`，执行 `ShowEmuList` 枚举探针，并在多探针场景下让用户选择目标设备。
- 当前烧录目标默认使用 `STM32F407IGHx`、`SWD`、`4000 kHz`，烧录文件为对应构建目录下的 `RSCF_C.elf`。
- 构建日志输出到 `logs/build/`，J-Link 烧录日志输出到 `logs/flash/`。

## 当前通信配置文件

- 固件 / ROS2 共享设备快照：[mcu_comm/config/mcu_one_config.json](mcu_comm/config/mcu_one_config.json)
- USB CDC 串口参数样例：[mcu_comm/config/mcu_one_serial_usb_cdc.yaml](mcu_comm/config/mcu_one_serial_usb_cdc.yaml)
- ROS2 包镜像参数样例：[mcu_comm/ros2_package/config/mcu_one_serial_usb_cdc.yaml](mcu_comm/ros2_package/config/mcu_one_serial_usb_cdc.yaml)

如需更换 PC 侧串口路径，只修改配置文件中的 `port_name`，不要再使用旧的 `ttyUSB0` 固定命名样例。
