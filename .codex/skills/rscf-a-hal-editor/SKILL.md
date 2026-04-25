---
name: rscf-a-hal-editor
description: Use when safely modifying STM32CubeMX-generated HAL code in Core, Drivers, Middlewares, or USB_DEVICE, including edits in USER CODE sections, marker validation, and modifiable-region queries.
---

# STM32CubeMX HAL Code Editor

Safely modify CubeMX-generated files while preserving code generation compatibility.

## Critical Rules

### 1. Scope

Applies to: `Core/`, `Drivers/`, `Middlewares/`, `USB_DEVICE/`

### 2. Marker Rule (MANDATORY)

**ALL modifications MUST be inside `/* USER CODE BEGIN */` and `/* USER CODE END */` markers!**

```c
/* USER CODE BEGIN <identifier> */
    // User code here ONLY
/* USER CODE END <identifier> */
```

**Forbidden:**
- Code outside markers
- Modifying markers themselves
- Manual merge after CubeMX regeneration

**Correct Example:**
```c
/* USER CODE BEGIN Includes */
#include "robot.h"
#include "bsp_init.h"
/* USER CODE END Includes */
```

**Wrong Example:**
```c
#include "robot.h"  /* WRONG: outside marker region */
/* USER CODE BEGIN Includes */
#include "bsp_init.h"
/* USER CODE END Includes */
```

## Workflow

### Step 1: Query Regions

```bash
python scripts/validate_hal_markers.py --file <path> --query
```

**Output Example:**
```
Modifiable regions:
  [1] Header        (lines 1-18)
  [2] Includes      (lines 35-39)
  [3] PTD           (lines 42-44)
  ...
```

### Step 2: Validate Markers

```bash
python scripts/validate_hal_markers.py --file <path> --validate
```

### Step 3: Insert Code

Place code ONLY between BEGIN/END markers.

**Common Regions:**

| Identifier | Purpose |
|------------|---------|
| `Header` | File header |
| `Includes` | Include headers |
| `PTD` | Private typedef |
| `PD` | Private define |
| `PV` | Private variables |
| `PFP` | Private function prototypes |
| `0`-`4` | General code areas |
| `Init`, `SysInit` | Post-initialization |
| `Callback 0/1` | Callback extensions |

### Step 4: Error Handling

- **Missing marker pair**: Report error, refuse modification
- **Misaligned markers**: Report location, re-validate
- **Region not found**: List available regions

## Commands

```bash
# Validate single file
python scripts/validate_hal_markers.py --file main.c --validate

# Query modifiable regions
python scripts/validate_hal_markers.py --file main.c --query

# Batch validate directory
python scripts/validate_hal_markers.py --dir Core/Src --validate
```

## Related Skills

- **rscf-a-code-style**: Code style and comment standards
- **rscf-a-toolchain**: Build and compilation operations
- **bfd-ioc-parser**: Parse CubeMX configuration files

## Reference

See [references/marker_patterns.md](references/marker_patterns.md) for detailed marker patterns.
