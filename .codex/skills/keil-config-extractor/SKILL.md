---
name: keil-config-extractor
description: Use when parsing or modifying Keil MDK-ARM project files (.uvprojx/.uvoptx), extracting Options for Target settings, converting CMake configuration to Keil, or automating Keil source/include/define updates.
---

# Keil Configuration Extractor Skill

## Overview

This skill provides comprehensive tools to extract, parse, and modify Keil MDK-ARM project configuration from `.uvprojx` and `.uvoptx` files. It generates structured JSON output with detailed documentation of all "Options for Target" (魔术棒) settings.

### Key Capabilities

1. **Configuration Extraction**: Parse and extract all Keil project settings
2. **Project Modification**: Add source files and include paths programmatically
3. **CMake Integration**: Convert CMake projects to Keil MDK format
4. **JSON Generation**: Export project configuration to structured JSON
5. **Automation Support**: Python APIs and CLI tools for batch operations

## Project Structure Analysis

Before modifying any Keil project, it is essential to analyze the project structure to understand:

### STM32CubeMX Generated Folders (Auto-generated, typically not manually modified)
- `Core/` - Main application core (main.c, interrupt handlers, HAL MSP)
- `Drivers/` - HAL drivers and CMSIS (STM32F4xx_HAL_Driver, CMSIS)
- `Middlewares/ST/` - ST middleware libraries (USB Device Library)
- `Middlewares/Third_Party/` - Third-party libraries (FreeRTOS, SEGGER RTT)
- `USB_DEVICE/` - USB device configuration and descriptors
- `MDK-ARM/` - Keil project files and startup assembly

### User-Defined Folders (Custom application code)
- Any custom folders created by the user for application-specific code
- Typically organized by functionality (e.g., `Application/`, `User/`, `RC/`, `APP/`, `BSP/`, `Modules/`)
- These folders contain the user's business logic and should be the primary target for modifications

**Important**: Always analyze the project structure first to identify which folders contain user-defined code versus auto-generated code.

## Quick Reference

For detailed technical documentation, see:
- [Keil Project Configuration Guide](docs/keil_project_configuration_guide.md) - Complete guide for adding files, paths, and modifying projects

## New Features: CMake to Keil Converter

### Basic Usage (PowerShell)

```powershell
# 从当前技能目录执行（推荐）
./scripts/convert_cmake_to_keil.ps1

# Dry run + 详细输出
./scripts/convert_cmake_to_keil.ps1 -DryRun -Verbose

# 指定工程根目录和输入文件（相对路径）
./scripts/convert_cmake_to_keil.ps1 `
  -ProjectRoot ../../.. `
  -CMakeFile CMakeLists.txt `
  -UvprojxFile MDK-ARM/RSCF_A.uvprojx `
  -UvoptxFile MDK-ARM/RSCF_A.uvoptx `
  -OutputDir output `
  -Backup `
  -Verbose
```

### Basic Usage (Python CLI)

```bash
# 从当前技能目录执行
cd tools
python -m keil_config_extractor.cli --dry-run --verbose
```

### Python API

```python
from keil_config_extractor.models import ConversionConfig
from keil_config_extractor.keil_project_converter import KeilProjectConverter

# Configure conversion
config = ConversionConfig(
    cmake_file="CMakeLists.txt",
    uvprojx_file="MDK-ARM/RSCF_A.uvprojx",
    uvoptx_file="MDK-ARM/RSCF_A.uvoptx",
    backup=True,
    dry_run=False
)

# Execute conversion
converter = KeilProjectConverter(config)
result = converter.convert()

# Check result
if result.success:
    print(f"Added {len(result.added_files)} files")
    print(result.report())
```

### What It Does

1. **Parses CMakeLists.txt**: Extracts source files, include paths, and preprocessor definitions
2. **Parses Keil Project**: Reads `.uvprojx` and `.uvoptx` files
3. **Identifies USER Group**: Finds or creates the USER group in Keil project
4. **Adds Source Files**: Adds USER directory sources to the USER group
5. **Updates Include Paths**: Merges CMake include paths with Keil paths
6. **Updates Preprocessor Defines**: Merges CMake definitions with Keil definitions
7. **Creates Backups**: Automatically backs up original files before modification

## Quick Start

### Basic Usage

```bash
python tools/keil_config_extractor/keil_config_extractor.py \
  --uvprojx MDK-ARM/RSCF_A.uvprojx \
  --uvoptx MDK-ARM/RSCF_A.uvoptx \
  --output output/keil_config.json \
  --generate-docs \
  --verbose
```

### Python API

```python
from tools.keil_config_extractor.parsers.uvprojx_parser import UVProjxParser
from tools.keil_config_extractor.parsers.uvoptx_parser import UVOptxParser
from tools.keil_config_extractor.generators.json_generator import JSONConfigGenerator

# Parse uvprojx
uvprojx_parser = UVProjxParser("MDK-ARM/RSCF_A.uvprojx")
uvprojx_config = uvprojx_parser.parse()

# Parse uvoptx
uvoptx_parser = UVOptxParser("MDK-ARM/RSCF_A.uvoptx")
uvoptx_config = uvoptx_parser.parse()

# Generate JSON
generator = JSONConfigGenerator(uvprojx_config, uvoptx_config)
config = generator.generate()
generator.save_to_file("output/keil_config.json")
```

## Adding Source Files to Keil Project

For detailed instructions on adding C files to Keil projects, see the [Keil Project Configuration Guide](docs/keil_project_configuration_guide.md).

### Quick Example: Adding a C File

```python
import xml.etree.ElementTree as ET

def add_source_file(uvprojx_path, group_name, file_path, file_name):
    """Add a C source file to a Keil project group"""
    tree = ET.parse(uvprojx_path)
    root = tree.getroot()
    
    # Find target group
    for group in root.findall('.//Group'):
        group_name_elem = group.find('GroupName')
        if group_name_elem is not None and group_name_elem.text == group_name:
            files_elem = group.find('Files')
            if files_elem is None:
                files_elem = ET.SubElement(group, 'Files')
            
            # Create File element
            file_elem = ET.SubElement(files_elem, 'File')
            ET.SubElement(file_elem, 'FileName').text = file_name
            ET.SubElement(file_elem, 'FilePath').text = file_path
            ET.SubElement(file_elem, 'FileType').text = '1'  # C source
            
            tree.write(uvprojx_path, encoding='utf-8', xml_declaration=True)
            return True
    return False
```

## Adding Include Paths

### Quick Example: Adding Include Path

```python
import xml.etree.ElementTree as ET

def add_include_path(uvprojx_path, new_path):
    """Add an include path to Keil project"""
    tree = ET.parse(uvprojx_path)
    root = tree.getroot()
    
    include_path_elem = root.find('.//Cads/VariousControls/IncludePath')
    if include_path_elem is not None:
        existing_paths = include_path_elem.text or ''
        if new_path not in existing_paths.split(';'):
            include_path_elem.text = existing_paths + ';' + new_path if existing_paths else new_path
            tree.write(uvprojx_path, encoding='utf-8', xml_declaration=True)
            return True
    return False
```

## Extracted Configuration

### Target Tab
- Device information (name, vendor, pack ID)
- ARM Compiler version
- Memory areas (IROM/IRAM configuration)
- System Viewer file
- Floating point hardware settings

### C/C++ (AC6) Tab
- Preprocessor symbols (Define/Undefine)
- Optimization level
- Language standards (C/C++)
- Warning levels
- Include paths
- Compiler control string

### Asm Tab
- Assembler options
- Conditional assembly symbols
- Include paths
- Assembler control string

### Other Tabs
- Linker settings
- Output configuration
- User programs (Before/After compile/build)
- Debug settings
- Utilities (Flash programming)
- Listing options

## JSON Output Structure

```json
{
  "metadata": {
    "project_name": "RSCF_A",
    "extracted_at": "2026-02-13T01:55:36",
    "uvprojx_schema_version": "2.1",
    "uvoptx_schema_version": "1.0"
  },
  "target": { /* Target configuration */ },
  "c_cpp": { /* C/C++ compiler settings */ },
  "assembler": { /* Assembler settings */ },
  "linker": { /* Linker settings */ },
  "output": { /* Output settings */ },
  "user": { /* User programs */ },
  "debug": { /* Debug settings */ },
  "utilities": { /* Utilities settings */ },
  "listing": { /* Listing settings */ },
  "groups": [ /* File groups */ ],
  "file_structure": { /* File statistics */ }
}
```

Each configuration item includes:
- `source_file`: Source file path
- `xml_path`: XML node path
- `xml_format`: XML format example

## File Structure

```
keil_config_extractor/
├── keil_config_extractor.py    # Main entry point
├── parsers/
│   ├── uvprojx_parser.py       # Parse .uvprojx files
│   └── uvoptx_parser.py        # Parse .uvoptx files
├── generators/
│   └── json_generator.py       # Generate JSON output
└── docs/
    ├── field_mapping.md        # Field mapping documentation
    ├── keil_file_analysis.md   # Detailed file analysis
    └── keil_project_configuration_guide.md  # Complete configuration guide
```

## Command Line Options

| Option | Description |
|--------|-------------|
| `--uvprojx, -p` | Path to .uvprojx file (required) |
| `--uvoptx, -o` | Path to .uvoptx file (optional) |
| `--output, -O` | Output JSON file path |
| `--generate-docs, -d` | Generate field mapping documentation |
| `--docs-output` | Documentation output path |
| `--indent` | JSON indentation (default: 2) |
| `--verbose, -v` | Verbose output |

## XML Node Mapping

### Key XML Nodes

| Configuration | XML Path | File |
|---------------|----------|------|
| Device | `//TargetCommonOption/Device` | .uvprojx |
| ARM Compiler | `//pArmCC` | .uvprojx |
| Preprocessor Defines | `//Cads/VariousControls/Define` | .uvprojx |
| Include Paths | `//Cads/VariousControls/IncludePath` | .uvprojx |
| Memory Areas | `//ArmAdsMisc/OnChipMemories` | .uvprojx |
| Debugger | `//DebugOpt/nTsel` | .uvoptx |
| Listing Options | `//OPTLEX` | .uvoptx |
| File Groups | `//Groups/Group` | .uvprojx |
| Source Files | `//Groups/Group/Files/File` | .uvprojx |

## References

- [Keil Project Configuration Guide](docs/keil_project_configuration_guide.md) - Complete guide for adding files, paths, and modifying projects
- [Keil File Analysis](docs/keil_file_analysis.md) - Detailed XML structure analysis
- [Field Mapping](docs/field_mapping.md) - Complete field mapping documentation

## Best Practices

1. **Always Backup**: Before modifying project files, create backups
2. **Analyze First**: Understand project structure before making changes
3. **Validate XML**: Ensure XML syntax is correct after modifications
4. **Test in Keil**: Open modified projects in Keil uVision to verify
5. **Use Relative Paths**: Paths should be relative to .uvprojx file location
6. **Group Organization**: Organize files logically by functionality
