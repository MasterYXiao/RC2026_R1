---
name: rscf-a-code-style
description: RSCF_A project C/C++ code style and comment formatting standards. Use when creating new source files, writing function comments, or checking code style compliance. Triggers on requests for (1) creating header/source files, (2) writing function documentation, (3) code formatting questions, (4) applying project coding standards.
---

# RSCF_A Code Style Standards

Enforce consistent code formatting and documentation standards for the RSCF_A STM32 project.

## CRITICAL REQUIREMENTS

### 1. Comment Language (MANDATORY)

**All comments MUST be written in Chinese (UTF-8 encoding).**

**File Header Example:**
```c
  File Name    : template.c
  Version      : V20250101.1
  Author       : 肖景煊
  Created Date : (${system_time})
  Description  : 模板模块源文件，提供基础功能实现
  Supplement   : 无
```

**Function Comment Example:**
```c
/**
 * @brief   初始化模板模块
 * @param   config: 配置结构体指针
 * @retval  TEMPLATE_STATUS_OK 成功，否则返回错误码
 * @note    必须在调用其他函数前初始化
 * @todo    添加配置字段参数验证
 */
```

**Inline Comment Example:**
```c
/* 检查参数有效性 */
if (config == NULL) {
    return TEMPLATE_STATUS_ERROR;
}

/* 复制配置参数 */
g_templateConfig = *config;
```

### 2. Inline Comment Format (MANDATORY)

**❌ FORBIDDEN - End-of-line comments:**
```c
data[i] = data[i];  /* Placeholder */
```

**✅ REQUIRED - Comments above code:**
```c
/* 占位操作 */
data[i] = data[i];
```

**Rules:**
- Use `/* */` format for all inline comments
- Comments MUST be placed on the line BEFORE the code
- NEVER place comments at the end of a code line
- All comments MUST be in Chinese (UTF-8)
- Keep comments concise and meaningful

### 3. System Time for File Headers (MANDATORY)

When creating file headers, MUST get current system time:

**Step 1: Execute terminal command (Linux):**
```bash
date +%Y-%m-%d
```

**Step 2: Use the returned date in file header:**
```c
Created Date : (${system_time})
```

**统一命令（Bash）:** `date +%Y-%m-%d`

> 说明：PowerShell 时间命令已弃用，建议统一使用 Bash 命令。

### 4. Function Comments with TODO

Include `@todo` tag for future work:

```c
/**
 * @brief   串口接收回调函数
 * @param   id: 模块实例指针
 * @param   data: 接收数据指针
 * @param   len: 数据长度
 * @todo    添加无效数据长度错误处理
 * @todo    实现超时机制
 */
```

## File Organization Standards

### Header Files (.h)

Required sections in order:
1. **File header comment** - Copyright and file information
2. **Include guards** - `#ifndef/#define/#endif`
3. **Includes** - External header files
4. **Macros** - File-specific macro definitions
5. **Type definitions** - Structs, enums, typedefs
6. **Global variables** - External declarations
7. **Function prototypes** - Public API declarations

### Source Files (.c)

Required sections in order:
1. **File header comment** - Copyright and file information
2. **Includes** - Header files
3. **Global variables** - File-scope variables
4. **Static variables** - File-private variables
5. **Function implementations** - With proper documentation

## Comment Format Standards

### File Header Comment

```c
/*******************************************************************************

                      Copyright (C), 2025-2026, NCU_Roboteam

 *******************************************************************************
  File Name    : filename.c
  Version      : VYYYYMMDD.N
  Author       : 作者姓名
  Created Date : YYYY-MM-DD
  Description  : 文件功能简要描述
  Supplement   : 补充说明

*******************************************************************************/
```

**Getting Current Date:**
Always execute `date +%Y-%m-%d` to get the correct date.

### Function Comment Format (Doxygen Style)

```c
/**
 * @brief   函数功能简要描述
 * @param   param_name: 参数描述
 * @retval  返回值描述
 * @note    额外说明（可选）
 * @todo    待完成工作或改进项
 */
```

**Required tags:**
- `@brief` - 函数功能简要描述
- `@param` - 参数描述（每个参数一行）
- `@retval` - 返回值描述

**Optional tags:**
- `@note` - 额外实现说明
- `@warning` - 重要警告
- `@see` - 相关函数或文档
- `@todo` - 待完成工作或改进项

### Section Markers

Use these markers to organize file sections:

```c
/*============================== 包含头文件 ===============================*/

/*============================ 宏定义 =============================*/

/*=========================== 类型定义 ===============================*/

/*========================== 全局变量 ================================*/

/*========================== 函数声明 =============================*/

/*=========================== 函数实现 =======================*/
```

## Naming Conventions

| Type | Convention | Example |
|------|------------|---------|
| Functions | PascalCase | `HAL_UART_RxCpltCallback` |
| Variables | camelCase | `uartHandle` |
| Constants | UPPER_SNAKE_CASE | `MAX_BUFFER_SIZE` |
| Macros | UPPER_SNAKE_CASE | `DEBUG_ENABLE` |
| Types | PascalCase + _t | `MotorConfig_t` |
| Global vars | g_ prefix + camelCase | `g_systemStatus` |
| Static vars | s_ prefix + camelCase | `s_isInitialized` |

## Code Templates

Use templates from `assets/templates/`:
- `header_template.h` - Header file template
- `source_template.c` - Source file template

## Reference Documents

- [Header File Template](references/header_template.txt)
- [Source File Template](references/source_template.txt)
- [Function Comment Guide](references/function_comment_guide.md)

## Quick Reference

### Creating New Files

1. Execute `date +%Y-%m-%d` to get current date
2. Copy appropriate template from `assets/templates/`
3. Update file header with correct information (including date from step 1)
4. Fill in sections following the standard order
5. Document all public functions with Doxygen comments in Chinese
6. Add `@todo` tags where future work is needed

### Function Comment Checklist

- [ ] `@brief` describes what the function does (in Chinese)
- [ ] All parameters have `@param` tags (in Chinese)
- [ ] Return value documented with `@retval` (in Chinese)
- [ ] Special notes added with `@note` if needed (in Chinese)
- [ ] Future work added with `@todo` if applicable (in Chinese)
- [ ] Comment uses `/** */` format (not `/* */`)

### Inline Comment Checklist

- [ ] Uses `/* */` format
- [ ] Placed ABOVE the code line (not at end)
- [ ] Written in Chinese (UTF-8)
- [ ] Describes the purpose clearly
- [ ] ❌ NO end-of-line comments like `code; /* comment */`
