# Embedded Build Commands Reference

STM32 embedded compilation and flashing command templates for RSCF_A project.

> 说明：PowerShell 命令模板已弃用，建议统一使用 Bash `.sh` 命令示例。

## Toolchain Paths

### Linux (Ubuntu 22.04)

| Tool | Path |
|------|------|
| GCC ARM | `~/stm32cubeclt/GNU-tools-for-STM32/bin` or system path |
| AC6 (ARM Compiler 6) | `~/stm32cubeclt/ARM/ARMCLANG/bin` |
| ST-Clang | `~/stm32cubeclt/st-arm-clang/bin` |
| ST-Link | `~/stm32cubeclt/STLink-gdb-server` |
| J-Link | `/usr/bin` (system installed) or `~/stm32cubeclt/Segger/JLink_*` |

### Windows (参考)

| Tool | Path |
|------|------|
| GCC ARM | `D:\STM32CubeCLT\GNU-tools-for-STM32\bin` |
| AC6 (ARM Compiler 6) | `D:\Keil_v5\ARM\ARMCLANG\bin` |
| ST-Clang | `D:\STM32CubeCLT\st-arm-clang\bin` |
| ST-Link | `D:\STM32CubeCLT\STLink-gdb-server` |
| J-Link | `D:\STM32CubeCLT\Segger\JLink_V864a` |

## Compilation Commands

### GCC ARM - Recommended for Development (Linux)

```bash
# Standard build
./build_tools/scripts/build_fast.sh GCC

# Debug build
./build_tools/scripts/build_fast.sh GCC Debug

# Release build (optimized)
./build_tools/scripts/build_fast.sh GCC Release

# Clean rebuild
./build_tools/scripts/build_fast.sh GCC Release true

# Parallel build with custom job count
./build_tools/scripts/build_fast.sh GCC Release false $(nproc)
```

**Output files:**
- `build_gcc/RSCF_A.elf` - ELF executable
- `build_gcc/RSCF_A.hex` - Intel HEX
- `build_gcc/RSCF_A.bin` - Binary image

### AC6 (ARM Compiler 6) - Recommended for Production

**Linux (Bash):**
```bash
# Standard build
./build_tools/scripts/build_fast.sh AC6

# Debug build
./build_tools/scripts/build_fast.sh AC6 Debug

# Release build (optimized)
./build_tools/scripts/build_fast.sh AC6 Release

# Clean rebuild
./build_tools/scripts/build_fast.sh AC6 Release true
```

**Bash 补充示例（推荐）:**
```bash
# Standard build
./build_tools/scripts/build_fast.sh AC6

# Debug build
./build_tools/scripts/build_fast.sh AC6 Debug

# Release build (optimized)
./build_tools/scripts/build_fast.sh AC6 Release

# Minimum size build
./build_tools/scripts/build_fast.sh AC6 MinSizeRel

# Clean rebuild
./build_tools/scripts/build_fast.sh AC6 Debug true

# Parallel build with custom job count
./build_tools/scripts/build_fast.sh AC6 Debug false 8
```

**Output files:**
- `build_ac6/RSCF_A.elf` - ELF executable
- `build_ac6/RSCF_A.axf` - AXF format (AC6 specific)
- `build_ac6/RSCF_A.hex` - Intel HEX
- `build_ac6/RSCF_A.bin` - Binary image

### GCC ARM

**Linux (Bash):**
```bash
# Standard build
./build_tools/scripts/build_fast.sh GCC

# Debug build
./build_tools/scripts/build_fast.sh GCC Debug

# Release build
./build_tools/scripts/build_fast.sh GCC Release

# Clean rebuild
./build_tools/scripts/build_fast.sh GCC Release true
```

**Bash 补充示例（推荐）:**
```bash
# Standard build
./build_tools/scripts/build_fast.sh GCC

# Debug build
./build_tools/scripts/build_fast.sh GCC Debug

# Release build
./build_tools/scripts/build_fast.sh GCC Release

# Clean rebuild
./build_tools/scripts/build_fast.sh GCC Debug true
```

**Output files:**
- `build_gcc/RSCF_A.elf` - ELF executable
- `build_gcc/RSCF_A.hex` - Intel HEX
- `build_gcc/RSCF_A.bin` - Binary image

### ST-Clang

**Linux (Bash):**
```bash
# Standard build
./build_tools/scripts/build_fast.sh STClang

# Debug build
./build_tools/scripts/build_fast.sh STClang Debug

# Release build
./build_tools/scripts/build_fast.sh STClang Release

# Clean rebuild
./build_tools/scripts/build_fast.sh STClang Release true
```

**Bash 补充示例（推荐）:**
```bash
# Standard build
./build_tools/scripts/build_fast.sh STClang

# Debug build
./build_tools/scripts/build_fast.sh STClang Debug

# Release build
./build_tools/scripts/build_fast.sh STClang Release

# Clean rebuild
./build_tools/scripts/build_fast.sh STClang Debug true
```

**Output files:**
- `build_stclang/RSCF_A.elf` - ELF executable
- `build_stclang/RSCF_A.hex` - Intel HEX
- `build_stclang/RSCF_A.bin` - Binary image

## Flashing Commands

### J-Link (Recommended for Linux)

#### Method 1: Command File (Linux)

Create a command file `flash.jlink`:

```
device STM32F427IIH6
si SWD
speed 4000
jtagconf -1,-1
loadfile build_gcc/RSCF_A.hex
r
g
exit
```

Execute:

```bash
# Linux
JLinkExe -CommandFile flash.jlink

# Or with inline commands
JLinkExe -device STM32F427IIH6 -if SWD -speed 4000 -autoconnect 1 -CommanderScript flash.jlink
```

#### Method 2: Project Script (Linux)

```bash
# Flash firmware
./build_tools/jlink/flash.sh build_gcc

# Debug session
./build_tools/jlink/debug.sh
```

#### Method 3: Interactive Mode (Linux)

```bash
JLinkExe -device STM32F427IIH6 -if SWD -speed 4000
```

### ST-Link

#### Method 1: STM32CubeProgrammer CLI (Linux)

```bash
# Flash and verify
STM32_Programmer_CLI -c port=SWD -d build_gcc/RSCF_A.hex 0x08000000 -v -rst

# Flash only (no verify)
STM32_Programmer_CLI -c port=SWD -d build_gcc/RSCF_A.hex 0x08000000 -rst

# Erase entire flash
STM32_Programmer_CLI -c port=SWD -me

# Read flash to file
STM32_Programmer_CLI -c port=SWD -r flash_backup.hex 0x08000000 0x100000
```

**Bash 补充示例（推荐）:**

```bash
stlink_cli=~/stm32cubeclt/STLink-gdb-server/STM32_Programmer_CLI

# Flash and verify
"$stlink_cli" -c port=SWD -d build_ac6/RSCF_A.hex 0x08000000 -v -rst

# Flash only (no verify)
"$stlink_cli" -c port=SWD -d build_ac6/RSCF_A.hex 0x08000000 -rst

# Erase entire flash
"$stlink_cli" -c port=SWD -me

# Read flash to file
"$stlink_cli" -c port=SWD -r flash_backup.hex 0x08000000 0x100000
```

**ST-LINK_CLI parameters:**
| Parameter | Description |
|-----------|-------------|
| `-c SWD` | Connect via SWD protocol |
| `-P <file>` | Program flash with file |
| `-V` | Verify after programming |
| `-Rst` | Reset target after operation |
| `-ME` | Mass erase |
| `-R <file> <addr> <size>` | Read flash to file |

#### Method 2: ST-Link GDB Server

**Linux:**
```bash
# Start GDB server
gdb_server=~/stm32cubeclt/STLink-gdb-server/ST-LINK_gdbserver
gdb=~/stm32cubeclt/GNU-tools-for-STM32/bin/arm-none-eabi-gdb

# Start server (in background or separate terminal)
"$gdb_server" -p 3333 &

# Connect with GDB and flash
"$gdb" -batch -ex "target remote localhost:3333" -ex "monitor reset halt" -ex "monitor flash write_image erase build_gcc/RSCF_A.elf" -ex "monitor reset run"
```

**Bash 补充示例（推荐）:**

```bash
# Start GDB server
gdb_server=~/stm32cubeclt/STLink-gdb-server/ST-LINK_gdbserver
gdb=~/stm32cubeclt/GNU-tools-for-STM32/bin/arm-none-eabi-gdb

# Start server in background
"$gdb_server" -p 3333 -cp ~/stm32cubeclt/STLink-gdb-server &

# Connect with GDB and flash
"$gdb" -batch -ex "target remote localhost:3333" -ex "monitor reset halt" -ex "monitor flash write_image erase build_ac6/RSCF_A.elf" -ex "monitor reset run"
```

### J-Link

#### Method 1: Command File

**Bash 补充示例（推荐）:**

Create a command file `flash.jlink`:

```
device STM32F427IIH6
si SWD
speed 4000
jtagconf -1,-1
loadfile build_ac6/RSCF_A.hex
r
g
exit
```

Execute:

```bash
jlink=JLinkExe
"$jlink" -CommandFile flash.jlink
```

#### Method 2: Command Line

```bash
jlink=JLinkExe

# Flash with inline commands
"$jlink" -device STM32F427IIH6 -if SWD -speed 4000 -autoconnect 1 -CommanderScript flash.jlink

# Interactive mode
"$jlink" -device STM32F427IIH6 -if SWD -speed 4000
```

**J-Link command file options:**
| Command | Description |
|---------|-------------|
| `device <name>` | Target device name |
| `si SWD` | Select SWD interface |
| `speed <kHz>` | JTAG/SWD speed |
| `loadfile <file>` | Load and program file |
| `loadbin <file> <addr>` | Load binary to address |
| `r` | Reset target |
| `g` | Go (start execution) |
| `halt` | Halt target |
| `erase` | Erase flash |

#### Method 3: J-Link Script (Advanced)

Create `flash_script.jlink`:

```
void Main(void) {
    int result;
    
    JLINK_SYS_Report("STM32H723 Flash Programming");
    
    // Connect and halt
    JLINK_CORE_SelectCore(0);
    JLINK_CORE_Halt();
    
    // Erase and program
    result = JLINK_FLASH_EraseChip();
    if (result != 0) {
        JLINK_SYS_Report("Erase failed!");
        return;
    }
    
    result = JLINK_FLASH_ProgramFile("build_ac6/RSCF_A.hex", 0x08000000);
    if (result != 0) {
        JLINK_SYS_Report("Programming failed!");
        return;
    }
    
    // Verify
    result = JLINK_FLASH_VerifyFile("build_ac6/RSCF_A.hex", 0x08000000);
    if (result == 0) {
        JLINK_SYS_Report("Verification OK!");
    }
    
    // Reset and run
    JLINK_CORE_Reset();
    JLINK_CORE_Go();
}
```

## Verification Checkpoints

### Compilation Verification

| Checkpoint | Command (Linux Bash) | Command (Windows Bash) | Expected Result |
|------------|----------------------|------------------------|-----------------|
| Build success | `test $? -eq 0` | `test $? -eq 0` | Exit code 0 |
| ELF exists | `test -f build_gcc/RSCF_A.elf` | `test -f build_gcc/RSCF_A.elf` | True |
| HEX exists | `test -f build_gcc/RSCF_A.hex` | `test -f build_gcc/RSCF_A.hex` | True |
| BIN exists | `test -f build_gcc/RSCF_A.bin` | `test -f build_gcc/RSCF_A.bin` | True |
| No errors | Build output | Build output | No "error:" lines |

### Flash Verification

| Checkpoint | Tool | Expected Result |
|------------|------|-----------------|
| Device connected | ST-Link/J-Link | Device detected |
| Flash programmed | Flash tool | "Programming successful" |
| Verification pass | Flash tool | "Verification OK" |
| Target running | Debugger | Core status: Running |

### Runtime Verification

| Checkpoint | Method | Expected Result |
|------------|--------|-----------------|
| Console output | RTT/UART | Expected log messages |
| LED status | Visual | Correct LED pattern |
| Power consumption | Multimeter | Within expected range |
| Basic function | Test | Pass |

## Troubleshooting

### Build Errors

| Error | Cause | Solution (Linux) | Solution (Windows Bash) |
|-------|-------|------------------|--------------------------|
| `arm-none-eabi-gcc: not found` | GCC not in PATH | Run `source build_tools/env/setup_toolchain_env.sh` | Run `source build_tools/env/setup_toolchain_env.sh` |
| `armclang.exe not found` | AC6 not in PATH | Check `~/stm32cubeclt/ARM/ARMCLANG/bin` | Check `D:/Keil_v5/ARM/ARMCLANG/bin` and update PATH |
| `undefined reference` | Missing source file | Check CMakeLists.txt | Check CMakeLists.txt |
| `section overflow` | Flash/RAM full | Optimize or reduce code | Optimize or reduce code |
| `multiple definition` | Duplicate symbols | Check for duplicate sources | Check for duplicate sources |

### Flash Errors

| Error | Cause | Solution |
|-------|-------|----------|
| `No ST-Link detected` | Driver not installed | Install ST-Link driver |
| `Target not responding` | Connection issue | Check SWD lines, reset |
| `Flash write failed` | Write protection | Disable flash protection |
| `Verification failed` | Corrupted flash | Mass erase and reflash |

### Runtime Issues

| Issue | Cause | Solution |
|-------|-------|----------|
| No console output | RTT not connected | Connect debugger, check RTT |
| Hard fault | Stack overflow | Increase stack size |
| Watchdog reset | Loop too long | Feed watchdog or disable |
| Clock error | HSE not running | Check crystal, use HSI |

## Quick Reference Script

```bash
# Full build and flash workflow
set -euo pipefail

TOOLCHAIN="${1:-AC6}"   # AC6/GCC/STClang
DEBUGGER="${2:-STLink}" # STLink/JLink

echo "Building with ${TOOLCHAIN}..."
./build_tools/scripts/build_fast.sh "${TOOLCHAIN}"

echo "Build successful!"

# Flash
hex_file="build_$(echo "${TOOLCHAIN}" | tr '[:upper:]' '[:lower:]')/RSCF_A.hex"

if [ "${DEBUGGER}" = "STLink" ]; then
    stlink_cli=~/stm32cubeclt/STLink-gdb-server/STM32_Programmer_CLI
    echo "Flashing with ST-Link..."
    "${stlink_cli}" -c port=SWD -d "${hex_file}" 0x08000000 -v -rst
else
    jlink=JLinkExe
    echo "Flashing with J-Link..."

    cmd_file="flash_temp.jlink"
    cat > "${cmd_file}" <<EOF
device STM32F427IIH6
si SWD
speed 4000
loadfile ${hex_file}
r
g
exit
EOF

    "${jlink}" -CommandFile "${cmd_file}"
    rm -f "${cmd_file}"
fi

echo "Flash complete!"
```

## RTT Logging (Linux)

### View RTT Logs

```bash
# Using JLinkRTTViewer (if available)
JLinkRTTViewer -device STM32F427IIH6 -if SWD -speed 4000

# Using skill script
./.claude/skills/bfd-rtt-logger/scripts/rtt_log.sh -v

# With parameters
./.claude/skills/bfd-rtt-logger/scripts/rtt_log.sh -d 10 -o rtt_log.csv -c 0
```

### RTT Logger Parameters

| Parameter | Short | Description | Default |
|-----------|-------|-------------|---------|
| `-Duration` | `-d` | Duration (seconds) | 10 |
| `-Output` | `-o` | Output file path | rtt_log.csv |
| `-View` | `-v` | View only, don't save | False |
| `-Channel` | `-c` | RTT channel number | 0 |

## Register Capture (Linux)

### Capture Registers

```bash
# Basic capture
./.claude/skills/bfd-register-capture/scripts/capture_registers.sh -p USART1

# With parameters
./.claude/skills/bfd-register-capture/scripts/capture_registers.sh \
    -p USART1 \
    -r ISR,ICR,RDR \
    -i 100 \
    -c 10 \
    -o usart1_capture.csv
```

### Register Capture Parameters

| Parameter | Short | Description | Default |
|-----------|-------|-------------|---------|
| `-Peripheral` | `-p` | Peripheral name (required) | - |
| `-Registers` | `-r` | Register list (comma-separated) | All |
| `-Interval` | `-i` | Capture interval (ms) | 100 |
| `-Count` | `-c` | Capture count | 10 |
| `-Output` | `-o` | Output file path | {peripheral}_capture.csv |

### Supported Peripherals

| Peripheral | Base Address |
|------------|--------------|
| USART1 | 0x40013800 |
| USART2 | 0x40004400 |
| USART3 | 0x40004800 |
| UART7 | 0x40018000 |
| FDCAN1 | 0x4000A000 |
| FDCAN2 | 0x4000A400 |
| FDCAN3 | 0x4000A800 |
| SPI1 | 0x40013000 |
| SPI2 | 0x40003800 |
