# AC6 Scatter Files Reference

Scatter files for ARM Compiler 6 (AC6) linker configuration.

## Available Scatter Files

| File | Target MCU | Description |
|------|------------|-------------|
| `RC2025.sct` | STM32F427IIH6 | Main scatter file for RSCF_A project |
| `RSCF_A.sct` | STM32H723XGH6 | Main scatter file for RSCF_A project |
| `ARMCM0_ac6.sct` | Cortex-M0 | Generic Cortex-M0 scatter file |
| `ARMCM3_ac6.sct` | Cortex-M3 | Generic Cortex-M3 scatter file |
| `ARMCM4_ac6.sct` | Cortex-M4 | Generic Cortex-M4 scatter file |
| `ARMCM7_ac6.sct` | Cortex-M7 | Generic Cortex-M7 scatter file |

## RSCF_A.sct Memory Layout (STM32H723)

```
Flash (LR_IROM1):  0x08000000 - 0x08100000 (1MB)
DTCM/SRAM1 (RW_IRAM1): 0x20000000 - 0x20020000 (128KB)
SRAM2 (ARM_LIB_STACKHEAP): 0x24000000 - 0x24050000 (320KB)
```

### RSCF_A.sct 示例

```sct
; RSCF_A.sct - STM32H723 Scatter File
LR_IROM1 0x08000000 0x00100000  {    ; load region (1MB Flash)
  ER_IROM1 0x08000000 0x00100000  {  ; execution region
   *.o (RESET, +First)              ; Vector table first
   *(InRoot$$Sections)              ; C library initialization
   .ANY (+RO)                       ; Read-only code/data
   .ANY (+XO)                       ; Execute-only code
  }
  
  ; RW data - DTCM/SRAM1 (128KB)
  RW_IRAM1 0x20000000 0x00020000  {  
   .ANY (+RW +ZI)
  }
  
  ; ARM C Library heap and stack (320KB SRAM2)
  ARM_LIB_STACKHEAP 0x24000000 0x00050000  {
  }
}
```

## RC2025.sct Memory Layout (STM32F427)

```
Flash (LR_IROM1):  0x08000000 - 0x08200000 (2MB)
SRAM1 (RW_IRAM1):  0x20000000 - 0x20030000 (192KB)
CCM RAM (RW_IRAM2): 0x10000000 - 0x10010000 (64KB)
Heap:              0x20010000 - 0x20020000 (64KB)
Stack:             0x20020000 - 0x20030000 (64KB, grows downward)
```

## Key Sections

| Section | Description |
|---------|-------------|
| `RESET` | Interrupt vector table (placed at start of Flash) |
| `InRoot$$Sections` | ARM library initialization code |
| `.ANY (+RO)` | Read-only code and constants |
| `.ANY (+XO)` | Execute-only code |
| `.ANY (+RW +ZI)` | Read-write and zero-initialized data |
| `ARM_LIB_STACKHEAP` | Combined heap and stack region |

## ARM_LIB_STACKHEAP vs 分离配置

### 推荐: ARM_LIB_STACKHEAP (简化配置)

```sct
ARM_LIB_STACKHEAP 0x24000000 0x00050000  {
}
```

**优点**:
- 配置简单
- 避免内存区域重叠
- ARM C库自动管理

### 分离配置 (高级用法)

```sct
ARM_LIB_HEAP 0x24000000 0x00040000  {
}
ARM_LIB_STACK 0x24040000 0x00010000  {
}
```

**注意**: 分离配置时必须确保区域不重叠，否则会导致链接错误。

## Usage in CMake

```cmake
# 在armclang-toolchain.cmake中配置
set(SCATTER_FILE "${CMAKE_SOURCE_DIR}/build_tools/AC6/RSCF_A.sct")
set(CMAKE_EXE_LINKER_FLAGS "--scatter=${SCATTER_FILE}")
```

## 常见错误解决

### 错误: Unable to find ARM libraries

**原因**: Scatter文件配置问题，ARM C库无法正确初始化。

**解决方案**: 使用`ARM_LIB_STACKHEAP`代替分离的`ARM_LIB_HEAP`和`ARM_LIB_STACK`。

### 错误: Memory region overlaps

**原因**: 多个内存区域地址范围重叠。

**解决方案**: 检查并修正各区域的起始地址和大小。

## Compatibility

- `gcc_compat_symbols.s` provides GCC startup code compatibility
- `symdefs.txt` contains symbol definitions for GCC/AC6 interoperability

## References

- [AC6 Build Success Guide](../../../build_tools/AC6/AC6_BUILD_SUCCESS_GUIDE.md)
- [ARM Linker Documentation](https://developer.arm.com/documentation/dui0474/m/)
