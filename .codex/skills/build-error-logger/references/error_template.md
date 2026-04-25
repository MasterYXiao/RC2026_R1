# 构建错误日志模板

本文档提供构建错误日志的标准格式模板，供错误记录时参考。

---

# [工具链] 编译错误日志

**编译时间**: YYYY-MM-DD
**编译器**: [编译器名称及版本]
**构建类型**: [Debug/Release]

---

## 错误1: [错误简短描述]

### 原始错误信息
```
[完整的编译器错误输出，包含文件路径、行号、错误代码]
```

### 信息解读
- **受影响文件**: `[文件路径]`
- **错误类型**: [错误类型分类]
- **原因分析**: [基于错误信息的客观分析]
- **相关背景**: [与错误相关的技术背景信息]

---

## 错误2: [错误简短描述]

### 原始错误信息
```
[完整的编译器错误输出]
```

### 信息解读
- **受影响文件**: `[文件路径]`
- **错误类型**: [错误类型分类]
- **原因分析**: [基于错误信息的客观分析]
- **相关背景**: [与错误相关的技术背景信息]

---

## 警告信息

### 警告1: [警告简短描述]
```
[完整的编译器警告输出]
```

### 警告2: [警告简短描述]
```
[完整的编译器警告输出]
```

---

## 编译统计

- **总错误数**: [数量] 个编译错误
- **总警告数**: [数量] 个编译警告
- **编译失败文件**:
  1. `[文件路径1]`
  2. `[文件路径2]`
  3. `[文件路径3]`

---

## 成功编译的模块

以下模块在本次编译中成功通过：
- `[模块路径1]` - 编译成功
- `[模块路径2]` - 编译成功

---

## 实际示例

以下是一个实际的错误日志示例：

---

# AC6 编译错误日志

**编译时间**: 2026-02-20
**编译器**: ARM Compiler 6 (AC6)
**构建类型**: Debug

---

## 错误1: memory.h 文件未找到

### 原始错误信息
```
F:/RC2026_STM/h7/RSCF_A/USER/BSP/gpio/bsp_gpio.c:2:10: fatal error: 'memory.h' file not found
    2 | #include "memory.h"
      |          ^~~~~~~~~~
1 error generated.
```

### 信息解读
- **受影响文件**: `USER/BSP/gpio/bsp_gpio.c`
- **错误类型**: 头文件未找到 (fatal error)
- **原因分析**: AC6 编译器使用 ARM C Library，不提供 `memory.h` 头文件。这是 GCC 特有的头文件，在标准 C 库中不存在。
- **相关背景**: `memory.h` 是旧式头文件，现代代码应使用 `string.h` 或 `memory` (C++)

---

## 错误2: CDC_Transmit_FS 函数未声明

### 原始错误信息
```
F:/RC2026_STM/h7/RSCF_A/USER/Modules/comm_manager/transport_usb.c:79:12: error: call to undeclared function 'CDC_Transmit_FS'; ISO C99 and later do not support implicit function declarations [-Wimplicit-function-declaration]
   79 |     return CDC_Transmit_FS(data, len);
      |            ^
F:/RC2026_STM/h7/RSCF_A/USER/Modules/comm_manager/transport_usb.c:79:12: note: did you mean 'CDC_Transmit_HS'?
F:/RC2026_STM/h7/RSCF_A/cmake/stm32cubemx/../../USB_DEVICE/App\usbd_cdc_if.h:109:9: note: 'CDC_Transmit_HS' declared here
  109 | uint8_t CDC_Transmit_HS(uint8_t* Buf, uint16_t Len);
      |         ^
1 error generated.
```

### 信息解读
- **受影响文件**: `USER/Modules/comm_manager/transport_usb.c`
- **错误类型**: 隐式函数声明错误 (implicit function declaration)
- **原因分析**: 代码调用 `CDC_Transmit_FS` 函数，但该函数不存在。编译器提示可能想使用 `CDC_Transmit_HS`。
- **相关背景**: STM32H723 使用 USB High Speed (HS)，而非 Full Speed (FS)。CubeMX 生成的 USB CDC 接口函数为 `CDC_Transmit_HS`。

---

## 编译统计

- **总错误数**: 6 个编译错误
- **总警告数**: 2 个编译警告
- **编译失败文件**:
  1. `USER/BSP/gpio/bsp_gpio.c`
  2. `USER/Modules/remote/remote_control.c`
  3. `USER/Modules/comm_manager/transport_usb.c`
  4. `USER/APP/robot_interface.c`
  5. `USER/APP/robot.c`

---

## 成功编译的模块

以下模块在本次编译中成功通过（与 W25Q64 Flash 移植相关）:
- `USER/BSP/ospi/bsp_ospi.c` - 编译成功
- `USER/Modules/flash/w25q64.c` - 编译成功
