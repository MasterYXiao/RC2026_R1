# BFD Project Init Report

- Generated at: 2026-04-14T20:36:37+08:00
- Project root: .
- MCU family: STM32F4
- MCU name: STM32F407I(E-G)Hx
- Debug device: STM32F407IGHx

## Artifacts
- IOC: RSCF_C.ioc
- Startup: startup_stm32f407xx.s
- Linker: STM32F407XX_FLASH.ld
- SVD: 
- ELF: build_gcc/RSCF_C.elf
- HEX: build_gcc/RSCF_C.hex
- MAP: build_gcc/RSCF_C.map

## Gaps
### Blockers
- Missing SVD file (*.svd)
- Warnings: none

## Generated Files
- none

## Next Commands
```bash
# Flash
./build_tools/jlink/flash.sh

# RTT
./build_tools/jlink/rtt.sh logs/rtt/bootstrap_check.log 5 --mode quick

# Orchestrated debug campaign
./.codex/skills/bfd-debug-orchestrator/scripts/run_fault_campaign.sh --skip-build
```
