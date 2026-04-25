# STM32 Debugging Reference

## Tool Paths

```
J-Link:  D:\STM32CubeCLT\Segger\JLink_V864a\
ST-Link: D:\STM32CubeCLT\STLink-gdb-server\
```

---

## ST-Link Debug Commands

### Starting ST-Link GDB Server

```bash
# Basic connection
ST-LINK_gdbserver.exe -p 61234 -m 1

# With specific device
ST-LINK_gdbserver.exe -p 61234 -m 1 -d STM32F427IIH6

# With SWD speed setting
ST-LINK_gdbserver.exe -p 61234 -m 1 -s 4000
```

### ST-Link CLI Commands

```bash
# Connect to device
ST-LINK_CLI.exe -c

# Read flash
ST-LINK_CLI.exe -r 0x08000000 0x1000 flash_dump.bin

# Write flash
ST-LINK_CLI.exe -w firmware.bin 0x08000000

# Erase flash
ST-LINK_CLI.exe -e all

# Reset target
ST-LINK_CLI.exe -Rst

# Run/Stop
ST-LINK_CLI.exe -Run
ST-LINK_CLI.exe -Halt
```

### ST-Link GDB Commands

```gdb
# Connect to ST-Link GDB server
target remote localhost:61234

# Load program
load

# Reset and halt
monitor reset halt

# Resume execution
continue

# Step
step
stepi

# Breakpoints
break main
break *0x08001234
delete 1
info breakpoints

# Memory operations
x/10x 0x20000000
x/10i $pc

# Register operations
info registers
p/x $pc
set $pc = 0x08001000
```

---

## J-Link Debug Commands

### Starting J-Link GDB Server

```bash
# Basic GDB server
JLinkGDBServer.exe -device STM32F427IIH6 -if SWD -speed 4000

# With specific interface
JLinkGDBServer.exe -device STM32F427IIH6 -if JTAG -speed 2000

# With RTT enabled
JLinkGDBServer.exe -device STM32F427IIH6 -if SWD -speed 4000 -rtos GDB
```

### J-Link Commander Commands

```bash
# Start J-Link Commander
JLink.exe

# Connect commands
connect
STM32F427IIH6
S
4000
```

### J-Link Commander Script Commands

```
; Connect to device
connect
STM32F427IIH6
S
4000

; Halt target
h

; Read memory
mem 0x20000000, 0x20000100

; Write memory
w4 0x20000000, 0x12345678

; Read register
reg

; Write register
reg PC = 0x08001000

; Set breakpoint
setbp 0x08001234

; Remove breakpoint
rmbp

; Step
s

; Go
g

; Reset
rset
r

; Load binary
loadfile firmware.bin, 0x08000000

; Load ELF
loadfile firmware.elf

; Verify
verifyfile firmware.elf
```

### J-Link RTT Commands

```
; Enable RTT
exec SetRTTAddr = 0x20000000

; Configure RTT
exec SetRTTSize = 4096

; Read RTT buffer
mem 0x20000000, 0x20001000
```

### J-Link GDB Commands

```gdb
# Connect to J-Link GDB server
target remote localhost:2331

# J-Link monitor commands
monitor reset
monitor reset halt
monitor halt
monitor go
monitor regs
monitor speed 4000
monitor flash download = 1
monitor flash breakpoints = 1

# Semihosting
monitor semihosting enable
monitor semihosting IOClient = 1
```

---

## HardFault Analysis Guide

### Fault Status Registers

| Register | Address | Description |
|----------|---------|-------------|
| CFSR | 0xE000ED28 | Configurable Fault Status Register |
| HFSR | 0xE000ED2C | HardFault Status Register |
| DFSR | 0xE000ED30 | Debug Fault Status Register |
| MMFAR | 0xE000ED34 | MemManage Fault Address Register |
| BFAR | 0xE000ED38 | Bus Fault Address Register |
| AFSR | 0xE000ED3C | Auxiliary Fault Status Register |

### CFSR Bit Definitions

**MemManage Fault Status (Bits 0-7):**
- Bit 0: IACCVIOL - Instruction access violation
- Bit 1: DACCVIOL - Data access violation
- Bit 3: MUNSTKERR - MemManage fault on unstacking
- Bit 4: MSTKERR - MemManage fault on stacking
- Bit 5: MLSPERR - MemManage fault on FP lazy state
- Bit 7: MMARVALID - MMAR valid

**Bus Fault Status (Bits 8-15):**
- Bit 8: IBUSERR - Instruction bus error
- Bit 9: PRECISERR - Precise data bus error
- Bit 10: IMPRECISERR - Imprecise data bus error
- Bit 11: UNSTKERR - Bus fault on unstacking
- Bit 12: STKERR - Bus fault on stacking
- Bit 13: LSPERR - Bus fault on FP lazy state
- Bit 15: BFARVALID - BFAR valid

**Usage Fault Status (Bits 16-31):**
- Bit 16: UNDEFINSTR - Undefined instruction
- Bit 17: INVSTATE - Invalid state (Thumb bit)
- Bit 18: INVPC - Invalid PC load
- Bit 19: NOCP - No coprocessor
- Bit 24: UNALIGNED - Unaligned access
- Bit 25: DIVBYZERO - Divide by zero

### HFSR Bit Definitions

- Bit 0: VECTTBL - Vector table read fault
- Bit 1: FORCED - Forced HardFault (escalation)
- Bit 2: DEBUGEVT - Debug event
- Bit 30: DEBUG_VT - Debug VTOR fault

### HardFault Handler Template

```c
void HardFault_Handler(void) {
    __asm volatile (
        "tst lr, #4                                    \n"
        "ite eq                                        \n"
        "mrseq r0, msp                                 \n"
        "mrsne r0, psp                                 \n"
        "b HardFault_C_Handler                         \n"
    );
}

void HardFault_C_Handler(uint32_t *stack) {
    uint32_t r0 = stack[0];
    uint32_t r1 = stack[1];
    uint32_t r2 = stack[2];
    uint32_t r3 = stack[3];
    uint32_t r12 = stack[4];
    uint32_t lr = stack[5];
    uint32_t pc = stack[6];
    uint32_t psr = stack[7];

    uint32_t cfsr = *((volatile uint32_t *)0xE000ED28);
    uint32_t hfsr = *((volatile uint32_t *)0xE000ED2C);
    uint32_t mmfar = *((volatile uint32_t *)0xE000ED34);
    uint32_t bfar = *((volatile uint32_t *)0xE000ED38);

    while(1);
}
```

### GDB HardFault Analysis

```gdb
# When halted at HardFault
info registers

# Read fault status registers
x/x 0xE000ED28
x/x 0xE000ED2C
x/x 0xE000ED34
x/x 0xE000ED38

# Check stacked PC
x/i $pc

# Check stack frame
x/8x $sp

# Backtrace
backtrace
```

---

## Register Viewing and Modification

### GDB Register Commands

```gdb
# View all registers
info registers

# View specific register
p/x $r0
p/x $pc
p/x $sp
p/x $lr

# View floating point registers
info all-registers

# Modify register
set $r0 = 0x12345678
set $pc = 0x08001000
set $sp = 0x20020000
```

### Special Registers

```gdb
# Program Status Register
p/x $xpsr

# Control Register
p/x $control

# Priority Mask
p/x $primask
set $primask = 0

# Fault Mask
p/x $faultmask

# Base Priority
p/x $basepri

# Vector Table Offset
x/x 0xE000ED08
```

### NVIC Registers

```gdb
# Enable registers (ISER)
x/8x 0xE000E100

# Clear enable registers (ICER)
x/8x 0xE000E180

# Set pending registers (ISPR)
x/8x 0xE000E200

# Clear pending registers (ICPR)
x/8x 0xE000E280

# Priority registers (IPR)
x/124x 0xE000E400

# Active registers (IABR)
x/8x 0xE000E300
```

### System Control Block

```gdb
# CPU ID
x/x 0xE000ED00

# Vector Table Offset Register
x/x 0xE000ED08

# Application Interrupt/Reset Control
x/x 0xE000ED0C

# System Control Register
x/x 0xE000ED10

# Configuration Control
x/x 0xE000ED14
```

---

## Memory Operations

### GDB Memory Commands

```gdb
# Examine memory (hex)
x/16x 0x20000000
x/32xb 0x20000000

# Examine memory (decimal)
x/16d 0x20000000

# Examine as instructions
x/10i 0x08000000

# Examine as strings
x/s 0x20001000

# Set memory
set {int}0x20000000 = 0x12345678
set {char[4]}0x20000000 = "ABCD"
```

### Memory Regions (STM32H7)

| Region | Start | End | Description |
|--------|-------|-----|-------------|
| ITCM | 0x00000000 | 0x0000FFFF | Instruction TCM |
| DTCM | 0x20000000 | 0x2001FFFF | Data TCM |
| SRAM1 | 0x30000000 | 0x3001FFFF | SRAM1 |
| SRAM2 | 0x30020000 | 0x3003FFFF | SRAM2 |
| SRAM3 | 0x30040000 | 0x30047FFF | SRAM3 |
| SRAM4 | 0x38000000 | 0x3800FFFF | SRAM4 |
| Flash | 0x08000000 | 0x081FFFFF | Main Flash |
| System | 0x1FF00000 | 0x1FF1FFFF | System Memory |
| Peripheral | 0x40000000 | 0x5FFFFFFF | Peripheral region |

---

## Breakpoint and Watchpoint

### Hardware Breakpoints

```gdb
# Set breakpoint
break main
break *0x08001234
break file.c:100

# Conditional breakpoint
break main if counter > 10

# Hardware breakpoint (forced)
hbreak *0x08001234

# Remove breakpoint
delete 1
clear main
```

### Watchpoints

```gdb
# Write watchpoint
watch variable_name

# Read watchpoint
rwatch variable_name

# Access watchpoint (read/write)
awatch variable_name

# Watchpoint at address
watch *(uint32_t*)0x20001000

# List watchpoints
info watchpoints
```

### Breakpoint Limits

- STM32H7 supports up to 6 hardware breakpoints
- Watchpoints: typically 4
- Use software breakpoints in Flash (requires flash patch)

---

## Common Debug Scenarios

### Scenario 1: Debugging Boot Issues

```gdb
# Connect and halt
target remote localhost:2331
monitor reset halt

# Check initial PC
p/x $pc

# Check vector table
x/2x 0x08000000

# Step through reset handler
stepi
```

### Scenario 2: Debugging Interrupt Issues

```gdb
# Check NVIC enable
x/x 0xE000E100

# Check pending
x/x 0xE000E200

# Check priority
x/x 0xE000E400

# Check active
x/x 0xE000E300
```

### Scenario 3: Debugging Peripheral Issues

```gdb
# Check RCC enable registers
x/x 0x58024430

# Check GPIO mode
x/x 0x58020000

# Check alternate function
x/x 0x58020020

# Check peripheral registers
x/x 0x40013000
```

### Scenario 4: Stack Overflow Detection

```gdb
# Check current SP
p/x $sp

# Check MSP/PSP
p/x $msp
p/x $psp

# Check stack canary
x/x 0x2001FFF0

# Fill stack pattern
set {int[256]}0x2001F000 = {0xDEADBEEF}
```

---

## Debug Script Examples

### J-Link Script for Auto-Connect

```
device STM32F427IIH6
si SWD
speed 4000
jtagconf -1,-1

connect
h

loadfile build/firmware.elf

setbp 0x08001234
g
```

### GDB Init Script

```gdb
set pagination off
set confirm off

target remote localhost:2331
monitor reset halt

file build/firmware.elf
load

break main
break HardFault_Handler

continue
```

### HardFault Analysis Script

```gdb
define dump_fault
  echo \n=== Fault Status ===\n
  printf "CFSR:  0x%08X\n", *((unsigned int*)0xE000ED28)
  printf "HFSR:  0x%08X\n", *((unsigned int*)0xE000ED2C)
  printf "MMFAR: 0x%08X\n", *((unsigned int*)0xE000ED34)
  printf "BFAR:  0x%08X\n", *((unsigned int*)0xE000ED38)
  echo \n=== Registers ===\n
  info registers
  echo \n=== Stack ===\n
  x/8x $sp
end
```
