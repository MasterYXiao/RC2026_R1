---
name: executing-plans
description: Use when you have a written implementation plan to execute in a separate session with review checkpoints. For embedded projects, includes compilation verification (GCC/AC6/ST-Clang) and flashing verification (ST-Link/J-Link) support. Triggers embedded build verification when (1) code changes affect embedded targets, (2) user requests build verification, (3) plan includes hardware deployment steps.
---

# Executing Plans

## Overview

Load plan, review critically, execute tasks in batches, report for review between batches.

**Core principle:** Batch execution with checkpoints for architect review.

**Announce at start:** "I'm using the executing-plans skill to implement this plan."

## The Process

### Step 1: Load and Review Plan
1. Read plan file
2. Review critically - identify any questions or concerns about the plan
3. If concerns: Raise them with your human partner before starting
4. If no concerns: Create TodoWrite and proceed

### Step 2: Execute Batch
**Default: First 3 tasks**

For each task:
1. Mark as in_progress
2. Follow each step exactly (plan has bite-sized steps)
3. Run verifications as specified
4. Mark as completed

### Step 3: Report
When batch complete:
- Show what was implemented
- Show verification output
- Say: "Ready for feedback."

### Step 4: Continue
Based on feedback:
- Apply changes if needed
- Execute next batch
- Repeat until complete

### Step 5: Complete Development

After all tasks complete and verified:
- Announce: "I'm using the finishing-a-development-branch skill to complete this work."
- **REQUIRED SUB-SKILL:** Use superpowers:finishing-a-development-branch
- Follow that skill to verify tests, present options, execute choice

## When to Stop and Ask for Help

**STOP executing immediately when:**
- Hit a blocker mid-batch (missing dependency, test fails, instruction unclear)
- Plan has critical gaps preventing starting
- You don't understand an instruction
- Verification fails repeatedly

**Ask for clarification rather than guessing.**

## When to Revisit Earlier Steps

**Return to Review (Step 1) when:**
- Partner updates the plan based on your feedback
- Fundamental approach needs rethinking

**Don't force through blockers** - stop and ask.

## Remember
- Review plan critically first
- Follow plan steps exactly
- Don't skip verifications
- Reference skills when plan says to
- Between batches: just report and wait
- Stop when blocked, don't guess
- Never start implementation on main/master branch without explicit user consent

## Embedded Build Verification

**Trigger conditions:**
- Code changes affect embedded targets (STM32, ARM Cortex-M)
- User explicitly requests build verification
- Plan includes hardware deployment steps

### Step E1: Compilation Verification

**Toolchain options:**

| Toolchain | Command | Build Directory |
|-----------|---------|-----------------|
| AC6 (Recommended) | `./build_tools/scripts/build_fast.sh AC6` | `build_ac6/` |
| GCC | `./build_tools/scripts/build_fast.sh GCC` | `build_gcc/` |
| ST-Clang | `./build_tools/scripts/build_fast.sh STClang` | `build_stclang/` |

> 说明：PowerShell 构建命令已弃用，推荐统一使用 Bash `.sh` 命令。

**Compilation verification checklist:**
1. Run build script with appropriate toolchain
2. Verify exit code is 0
3. Check output files exist:
   - `build_<toolchain>/RSCF_A.elf` (ELF format)
   - `build_<toolchain>/RSCF_A.hex` (Intel HEX)
   - `build_<toolchain>/RSCF_A.bin` (Binary)
4. Review compilation warnings - address critical ones

**Build parameters:**
```bash
# Debug build (default)
./build_tools/scripts/build_fast.sh AC6 Debug

# Release build with size optimization
./build_tools/scripts/build_fast.sh AC6 Release

# Clean rebuild
./build_tools/scripts/build_fast.sh AC6 Debug true

# Parallel build (default: 16 jobs)
./build_tools/scripts/build_fast.sh AC6 Debug false 8
```

### Step E2: Flash Verification

**Debugger options:**

| Debugger | Tool Path | Protocol |
|----------|-----------|----------|
| ST-Link | `D:\STM32CubeCLT\STLink-gdb-server\` | SWD |
| J-Link | `D:\STM32CubeCLT\Segger\JLink_V864a\` | SWD/JTAG |

**ST-Link flashing:**
```bash
# Using STM32CubeProgrammer CLI
stlink_cli=~/stm32cubeclt/STLink-gdb-server/STM32_Programmer_CLI
"$stlink_cli" -c port=SWD -d build_ac6/RSCF_A.hex 0x08000000 -v -rst

# Using ST-Link GDB Server
gdb_server=~/stm32cubeclt/STLink-gdb-server/ST-LINK_gdbserver
gdb=~/stm32cubeclt/GNU-tools-for-STM32/bin/arm-none-eabi-gdb
```

**J-Link flashing:**
```bash
# Using JLinkExe
jlink=JLinkExe

# Create J-Link command file
cat > flash_cmd.jlink <<'EOF'
device STM32F427IIH6
si SWD
speed 4000
loadfile build_ac6/RSCF_A.hex
r
g
exit
EOF

"$jlink" -CommandFile flash_cmd.jlink
```

**Flashing verification checklist:**
1. Connect debugger to target board
2. Verify debugger connection (LED status)
3. Execute flash command
4. Verify "Verification OK" or equivalent success message
5. Target should reset and run automatically

### Step E3: Post-Flash Validation

**Runtime verification:**
1. Check debug console output (RTT/UART)
2. Verify LED indicators (if applicable)
3. Monitor power consumption (expected range)
4. Test basic functionality per plan requirements

**Common issues:**
| Issue | Cause | Solution |
|-------|-------|----------|
| "No device found" | Debugger not connected | Check USB cable, driver installation |
| "Flash write failed" | Write protection enabled | Disable flash protection |
| "Verification failed" | Flash corruption | Erase and reflash |
| "Core not responding" | Clock misconfiguration | Check HSE/HSI settings |

## Integration

**Required workflow skills:**
- **superpowers:using-git-worktrees** - REQUIRED: Set up isolated workspace before starting
- **superpowers:writing-plans** - Creates the plan this skill executes
- **superpowers:finishing-a-development-branch** - Complete development after all tasks

**Embedded-specific references:**
- [Embedded Build Commands](references/embedded-build-commands.md) - Detailed command templates
- **rscf-a-toolchain** - Toolchain configuration and management
