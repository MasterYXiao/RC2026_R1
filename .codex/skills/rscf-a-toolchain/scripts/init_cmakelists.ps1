#Requires -Version 7.0

<#
.SYNOPSIS
    Initialize CMakeLists.txt for STM32 project.

.DESCRIPTION
    Creates a complete CMakeLists.txt file based on template.
    Automatically scans USER directory for APP, BSP, and Modules subdirectories.
    Generates source file lists and include paths automatically.

.PARAMETER ProjectRoot
    Project root directory. Auto-detected if not specified.

.PARAMETER ProjectName
    Project name. Uses directory name if not specified.

.PARAMETER Force
    Overwrite existing CMakeLists.txt if present.

.PARAMETER Interactive
    Enable interactive mode for confirmation prompts.

.EXAMPLE
    .\init_cmakelists.ps1
    Creates CMakeLists.txt with auto-detected settings.

.EXAMPLE
    .\init_cmakelists.ps1 -ProjectName MyProject -Force
    Creates CMakeLists.txt with specified name, overwriting existing file.
#>

[CmdletBinding()]
param(
    [Parameter()]
    [string]$ProjectRoot,

    [Parameter()]
    [string]$ProjectName,

    [Parameter()]
    [switch]$Force,

    [Parameter()]
    [switch]$Interactive = $true
)

$ErrorActionPreference = "Stop"

# Get script directory and skill root
$scriptDir = $PSScriptRoot
$skillRoot = Split-Path -Parent $scriptDir

# Auto-detect project root if not specified
if (-not $ProjectRoot) {
    # Go up 4 levels: scripts -> rscf-a-toolchain -> skills -> .trae -> project_root
    $ProjectRoot = Join-Path $scriptDir "..\..\..\.."
    $ProjectRoot = Resolve-Path $ProjectRoot
}

# Auto-detect project name if not specified
if (-not $ProjectName) {
    $ProjectName = Split-Path -Leaf $ProjectRoot
}

$cmakeFile = Join-Path $ProjectRoot "CMakeLists.txt"

Write-Host "========================================" -ForegroundColor Cyan
Write-Host "CMakeLists.txt Initialization" -ForegroundColor Cyan
Write-Host "Project Root: $ProjectRoot" -ForegroundColor Cyan
Write-Host "Project Name: $ProjectName" -ForegroundColor Cyan
Write-Host "========================================" -ForegroundColor Cyan
Write-Host ""

# Check if CMakeLists.txt exists
if (Test-Path $cmakeFile) {
    if ($Force) {
        Write-Host "[WARNING] CMakeLists.txt exists and will be overwritten" -ForegroundColor Yellow
    }
    elseif ($Interactive) {
        Write-Host "[INFO] CMakeLists.txt already exists" -ForegroundColor Yellow
        Write-Host "Overwrite? (Y/n): " -NoNewline
        $response = Read-Host
        if ($response -ne 'Y' -and $response -ne 'y' -and $response -ne '') {
            Write-Host "[CANCELLED] Operation cancelled by user" -ForegroundColor Red
            exit 0
        }
    }
    else {
        Write-Host "[ERROR] CMakeLists.txt already exists. Use -Force to overwrite." -ForegroundColor Red
        exit 1
    }
}

# ========================================
# Scan USER directory structure
# ========================================
Write-Host "[SCANNING] Project structure..." -ForegroundColor Gray

$userDir = Join-Path $ProjectRoot "USER"
$appDir = Join-Path $userDir "APP"
$bspDir = Join-Path $userDir "BSP"
$modulesDir = Join-Path $userDir "Modules"

# Check if USER directory exists
if (-not (Test-Path $userDir)) {
    Write-Host "[WARNING] USER directory not found at: $userDir" -ForegroundColor Yellow
    Write-Host "[INFO] Creating minimal CMakeLists.txt..." -ForegroundColor Gray
}

# Collect source files
$sourceFiles = @()
$includePaths = @()

# Scan APP directory
if (Test-Path $appDir) {
    Write-Host "  Found APP directory" -ForegroundColor Gray
    $appSources = Get-ChildItem -Path $appDir -Filter "*.c" -Recurse -ErrorAction SilentlyContinue
    $sourceFiles += $appSources | ForEach-Object { $_.FullName }
    
    # Get all subdirectories for include paths
    $appIncludes = Get-ChildItem -Path $appDir -Directory -Recurse -ErrorAction SilentlyContinue
    $includePaths += $appDir
    $includePaths += $appIncludes | ForEach-Object { $_.FullName }
}

# Scan BSP directory
if (Test-Path $bspDir) {
    Write-Host "  Found BSP directory" -ForegroundColor Gray
    $bspSources = Get-ChildItem -Path $bspDir -Filter "*.c" -Recurse -ErrorAction SilentlyContinue
    $sourceFiles += $bspSources | ForEach-Object { $_.FullName }
    
    $bspIncludes = Get-ChildItem -Path $bspDir -Directory -Recurse -ErrorAction SilentlyContinue
    $includePaths += $bspDir
    $includePaths += $bspIncludes | ForEach-Object { $_.FullName }
}

# Scan Modules directory
if (Test-Path $modulesDir) {
    Write-Host "  Found Modules directory" -ForegroundColor Gray
    $modulesSources = Get-ChildItem -Path $modulesDir -Filter "*.c" -Recurse -ErrorAction SilentlyContinue
    $sourceFiles += $modulesSources | ForEach-Object { $_.FullName }
    
    $modulesIncludes = Get-ChildItem -Path $modulesDir -Directory -Recurse -ErrorAction SilentlyContinue
    $includePaths += $modulesDir
    $includePaths += $modulesIncludes | ForEach-Object { $_.FullName }
}

# Remove duplicates and sort
$sourceFiles = $sourceFiles | Sort-Object -Unique
$includePaths = $includePaths | Sort-Object -Unique

Write-Host "[FOUND] $($sourceFiles.Count) source files" -ForegroundColor Gray
Write-Host "[FOUND] $($includePaths.Count) include paths" -ForegroundColor Gray

# ========================================
# Check for STM32CubeMX generated files
# ========================================
$stm32cubemxDir = Join-Path $ProjectRoot "cmake\stm32cubemx"
$hasStm32cubemx = Test-Path (Join-Path $stm32cubemxDir "CMakeLists.txt")

if ($hasStm32cubemx) {
    Write-Host "[FOUND] STM32CubeMX generated files" -ForegroundColor Gray
}

# ========================================
# Check for Middlewares
# ========================================
$middlewaresDir = Join-Path $ProjectRoot "Middlewares"
$hasMiddlewares = Test-Path $middlewaresDir
$cmsisDspDir = Join-Path $middlewaresDir "Third_Party\ARM\CMSIS-DSP\Source"
$hasCmsisDsp = Test-Path $cmsisDspDir
$seggerRttDir = Join-Path $middlewaresDir "Third_Party\SEGGRE\RTT"
$hasSeggerRtt = Test-Path $seggerRttDir

if ($hasMiddlewares) {
    Write-Host "[FOUND] Middlewares directory" -ForegroundColor Gray
    if ($hasCmsisDsp) { Write-Host "  - CMSIS-DSP" -ForegroundColor Gray }
    if ($hasSeggerRtt) { Write-Host "  - SEGGER RTT" -ForegroundColor Gray }
}

# ========================================
# Generate CMakeLists.txt content
# ========================================
Write-Host ""
Write-Host "[GENERATING] CMakeLists.txt..." -ForegroundColor Green

# Build source file list
$sourceList = ""
foreach ($file in $sourceFiles) {
    $relativePath = $file.Replace($ProjectRoot, "").TrimStart('\', '/')
    $sourceList += "        `"$relativePath`"`n"
}

# Build include path list
$includeList = ""
foreach ($path in $includePaths) {
    $relativePath = $path.Replace($ProjectRoot, "").TrimStart('\', '/')
    $includeList += "        `${CMAKE_SOURCE_DIR}/$relativePath`n"
}

# Generate CMakeLists.txt content
$content = @"
cmake_minimum_required(VERSION 3.22)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif ()

set(CMAKE_PROJECT_NAME $ProjectName)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    # Detect toolchain from environment or default to GCC
    if(DEFINED ENV{TOOLCHAIN})
        if("`$ENV{TOOLCHAIN}" STREQUAL "AC6")
            set(TOOLCHAIN_FILE "armclang-toolchain.cmake")
        elseif("`$ENV{TOOLCHAIN}" STREQUAL "STClang")
            set(TOOLCHAIN_FILE "starm-clang-toolchain.cmake")
        else()
            set(TOOLCHAIN_FILE "gcc-arm-none-eabi.cmake")
        endif()
    else()
        set(TOOLCHAIN_FILE "gcc-arm-none-eabi.cmake")
    endif()
    
    # Check skill resources first, then project cmake folder
    if(EXISTS "`${CMAKE_SOURCE_DIR}/.trae/skills/rscf-a-toolchain/resources/cmake/`${TOOLCHAIN_FILE}")
        set(CMAKE_TOOLCHAIN_FILE "`${CMAKE_SOURCE_DIR}/.trae/skills/rscf-a-toolchain/resources/cmake/`${TOOLCHAIN_FILE}")
    elseif(EXISTS "`${CMAKE_SOURCE_DIR}/cmake/`${TOOLCHAIN_FILE}")
        set(CMAKE_TOOLCHAIN_FILE "`${CMAKE_SOURCE_DIR}/cmake/`${TOOLCHAIN_FILE}")
    endif()
endif()
include("`${CMAKE_TOOLCHAIN_FILE}")

set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

project(`${CMAKE_PROJECT_NAME})

message(STATUS "Build type: `${CMAKE_BUILD_TYPE}")
message(STATUS "Toolchain: `${CMAKE_C_COMPILER}")

enable_language(C ASM)

add_executable(`${CMAKE_PROJECT_NAME})

"@

# Add STM32CubeMX sources if exists
if ($hasStm32cubemx) {
    $content += @"
# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# AC6 compatibility: exclude GCC-style syscalls
if(CMAKE_C_COMPILER_ID STREQUAL "ARMClang")
    get_target_property(ALL_SOURCES `${CMAKE_PROJECT_NAME} SOURCES)
    list(FILTER ALL_SOURCES EXCLUDE REGEX ".*syscalls\\.c`$")
    list(FILTER ALL_SOURCES EXCLUDE REGEX ".*sysmem\\.c`$")
    set_target_properties(`${CMAKE_PROJECT_NAME} PROPERTIES SOURCES "`${ALL_SOURCES}")
endif()

"@
}

# Add CMSIS-DSP if exists
if ($hasCmsisDsp) {
    $content += @"
# Add CMSIS-DSP library
add_subdirectory(Middlewares/Third_Party/ARM/CMSIS-DSP/Source)

target_include_directories(CMSISDSP PRIVATE
        `${CMAKE_SOURCE_DIR}/Drivers/CMSIS/Include
        `${CMAKE_SOURCE_DIR}/Drivers/CMSIS/Device/ST/STM32F4xx/Include
)

"@
}

# Add USER sources
$content += @"
# ========================================
# USER SOURCES (Auto-generated)
# ========================================
file(GLOB_RECURSE BSP_SRC `${CMAKE_SOURCE_DIR}/USER/BSP/*.c)
file(GLOB_RECURSE APP_SRC `${CMAKE_SOURCE_DIR}/USER/APP/*.c)
file(GLOB_RECURSE MODULES_SRC `${CMAKE_SOURCE_DIR}/USER/Modules/*.c)

target_sources(`${CMAKE_PROJECT_NAME} PRIVATE
        `${BSP_SRC}
        `${APP_SRC}
        `${MODULES_SRC}
"@

# Add SEGGER RTT if exists
if ($hasSeggerRtt) {
    $content += @"
        Middlewares/Third_Party/SEGGRE/RTT/SEGGER_RTT.c
        Middlewares/Third_Party/SEGGRE/RTT/SEGGER_RTT_printf.c
"@
}

# Add AC6 compatibility symbols
$content += @"
        # GCC compatibility symbols for AC6
        `$<`$<C_COMPILER_ID:ARMClang>:`${CMAKE_SOURCE_DIR}/build_tools/AC6/gcc_compat_symbols.s>
)

"@

# Add include paths
$content += @"
# ========================================
# INCLUDE PATHS (Auto-generated)
# ========================================
target_include_directories(`${CMAKE_PROJECT_NAME} PRIVATE
"@

foreach ($path in $includePaths) {
    $relativePath = $path.Replace($ProjectRoot, "").TrimStart('\', '/')
    $content += "        `${CMAKE_SOURCE_DIR}/$relativePath`n"
}

# Add middleware includes
if ($hasSeggerRtt) {
    $content += @"
        `${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/SEGGRE/RTT/Config
        `${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/SEGGRE/RTT
"@
}

if ($hasCmsisDsp) {
    $content += "        `${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/ARM/CMSIS-DSP/Include`n"
}

$content += @"
)

# ========================================
# COMPILE DEFINITIONS
# ========================================
target_compile_definitions(`${CMAKE_PROJECT_NAME} PRIVATE
        # Add user defined symbols
)

# ========================================
# LINK LIBRARIES
# ========================================
target_link_libraries(`${CMAKE_PROJECT_NAME}
"@

if ($hasStm32cubemx) {
    $content += "        stm32cubemx`n"
}

if ($hasCmsisDsp) {
    $content += "        CMSISDSP`n"
}

$content += @"
)

# ========================================
# POST-BUILD COMMANDS
# ========================================
if(CMAKE_C_COMPILER_ID STREQUAL "ARMClang")
    add_custom_command(TARGET `${CMAKE_PROJECT_NAME} POST_BUILD
            COMMAND `${CMAKE_OBJCOPY} --i32combined --output=`${PROJECT_BINARY_DIR}/`${CMAKE_PROJECT_NAME}.hex `$<TARGET_FILE:`${CMAKE_PROJECT_NAME}>
            COMMAND `${CMAKE_OBJCOPY} --bincombined --output=`${PROJECT_BINARY_DIR}/`${CMAKE_PROJECT_NAME}.bin `$<TARGET_FILE:`${CMAKE_PROJECT_NAME}>
    )
else()
    add_custom_command(TARGET `${CMAKE_PROJECT_NAME} POST_BUILD
            COMMAND `${CMAKE_OBJCOPY} -O ihex `$<TARGET_FILE:`${CMAKE_PROJECT_NAME}> `${PROJECT_BINARY_DIR}/`${CMAKE_PROJECT_NAME}.hex
            COMMAND `${CMAKE_OBJCOPY} -O binary `$<TARGET_FILE:`${CMAKE_PROJECT_NAME}> `${PROJECT_BINARY_DIR}/`${CMAKE_PROJECT_NAME}.bin
    )
endif()

# ========================================
# FLASH TARGET
# ========================================
find_program(STM32_PROGRAMMER_CLI NAMES STM32_Programmer_CLI STM32_Programmer_CLI.exe)
find_program(ST_FLASH NAMES st-flash st-flash.exe)

if (STM32_PROGRAMMER_CLI)
    add_custom_target(flash
            DEPENDS `${CMAKE_PROJECT_NAME}
            COMMAND `${STM32_PROGRAMMER_CLI} -c port=SWD mode=UR -w `${PROJECT_BINARY_DIR}/`${CMAKE_PROJECT_NAME}.hex -v -rst
    )
elseif (ST_FLASH)
    add_custom_target(flash
            DEPENDS `${CMAKE_PROJECT_NAME}
            COMMAND `${ST_FLASH} --reset write `${PROJECT_BINARY_DIR}/`${CMAKE_PROJECT_NAME}.bin 0x08000000
    )
else ()
    add_custom_target(flash
            COMMAND `${CMAKE_COMMAND} -E echo "No STLink tool found. Install STM32CubeProgrammer or stlink."
    )
endif ()
"@

# Write CMakeLists.txt
$content | Out-File -FilePath $cmakeFile -Encoding UTF8

Write-Host ""
Write-Host "========================================" -ForegroundColor Cyan
Write-Host "[SUCCESS] CMakeLists.txt created!" -ForegroundColor Green
Write-Host "========================================" -ForegroundColor Cyan
Write-Host ""
Write-Host "File: $cmakeFile" -ForegroundColor Gray
Write-Host "Sources: $($sourceFiles.Count) files" -ForegroundColor Gray
Write-Host "Includes: $($includePaths.Count) paths" -ForegroundColor Gray
Write-Host ""
Write-Host "Next steps:" -ForegroundColor Yellow
Write-Host "  1. Review and customize CMakeLists.txt as needed" -ForegroundColor Gray
Write-Host "  2. Run: .\scripts\build_gcc.ps1 -BuildType Debug" -ForegroundColor Gray

exit 0
