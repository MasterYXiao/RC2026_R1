#Requires -Version 7.0

<#
.SYNOPSIS
    Setup STM32 cross-compilation toolchain environment with intelligent path detection.

.DESCRIPTION
    Configures environment variables for GCC, AC6, and ST-Clang toolchains.
    Features:
    - Reads configuration from JSON file
    - Auto-detects toolchains from system environment variables
    - Interactive path input when toolchain not found
    - Saves configuration for future use

.PARAMETER Toolchain
    Specifies which toolchain to activate. Valid values: GCC, AC6, STClang, All.
    Default is GCC.

.PARAMETER ShowInfo
    Displays environment variables after setup.

.PARAMETER ForceInteractive
    Forces interactive mode even if path is configured.

.PARAMETER ConfigPath
    Path to toolchain_paths.json. Default is ../resources/config/toolchain_paths.json.

.EXAMPLE
    .\setup_env.ps1 -Toolchain GCC
    Sets up environment for GCC toolchain.

.EXAMPLE
    .\setup_env.ps1 -Toolchain All -ShowInfo
    Sets up environment for all toolchains and displays info.
#>

[CmdletBinding()]
param(
    [Parameter()]
    [ValidateSet("GCC", "AC6", "STClang", "All")]
    [string]$Toolchain = "GCC",

    [Parameter()]
    [switch]$ShowInfo,

    [Parameter()]
    [switch]$ForceInteractive,

    [Parameter()]
    [string]$ConfigPath
)

$ErrorActionPreference = "Stop"
$script:SkillRoot = Split-Path -Parent $PSScriptRoot
if (-not $ConfigPath) {
    $ConfigPath = Join-Path $script:SkillRoot "resources\config\toolchain_paths.json"
}

# Toolchain executable names
$script:ToolchainExecutables = @{
    GCC = @("arm-none-eabi-gcc.exe", "arm-none-eabi-gcc")
    AC6 = @("armclang.exe", "armclang")
    STClang = @("starm-clang.exe", "starm-clang")
    CMake = @("cmake.exe", "cmake")
    Ninja = @("ninja.exe", "ninja")
}

# Environment variable mappings
$script:EnvVarMappings = @{
    GCC = @("GCC_ARM_PATH", "GNU_TOOLS_FOR_STM32")
    AC6 = @("ARMCLANG_PATH", "ARM_COMPILER_6", "KEIL_PATH")
    STClang = @("STARM_CLANG_PATH", "ST_ARM_CLANG")
    CMake = @("CMAKE_PATH")
    Ninja = @("NINJA_PATH")
}

function Write-Header {
    param([string]$Title)
    Write-Host "========================================" -ForegroundColor Cyan
    Write-Host $Title -ForegroundColor Cyan
    Write-Host "========================================" -ForegroundColor Cyan
}

function Write-Success {
    param([string]$Message)
    Write-Host "[SUCCESS] $Message" -ForegroundColor Green
}

function Write-Error {
    param([string]$Message)
    Write-Host "[ERROR] $Message" -ForegroundColor Red
}

function Write-Info {
    param([string]$Message)
    Write-Host "[INFO] $Message" -ForegroundColor Yellow
}

function Write-Step {
    param([int]$Step, [string]$Message)
    Write-Host "[Step $Step] $Message" -ForegroundColor Gray
}

function Load-Config {
    if (Test-Path $ConfigPath) {
        try {
            $json = Get-Content $ConfigPath -Raw | ConvertFrom-Json
            return $json
        }
        catch {
            Write-Warning "Failed to load config file: $_"
        }
    }
    return $null
}

function Save-Config {
    param([object]$Config)
    try {
        $Config | ConvertTo-Json -Depth 10 | Set-Content $ConfigPath -Encoding UTF8
        Write-Info "Configuration saved to: $ConfigPath"
    }
    catch {
        Write-Warning "Failed to save config file: $_"
    }
}

function Find-InPath {
    param([string[]]$Executables)
    foreach ($exe in $Executables) {
        $found = Get-Command $exe -ErrorAction SilentlyContinue
        if ($found) {
            return Split-Path -Parent $found.Source
        }
    }
    return $null
}

function Find-FromEnvVars {
    param([string[]]$EnvVars)
    foreach ($var in $EnvVars) {
        $value = [Environment]::GetEnvironmentVariable($var)
        if ($value -and (Test-Path $value)) {
            return @{ Path = $value; Source = "env:$var" }
        }
        # Check if it's a root path with bin subdirectory
        if ($value) {
            $binPath = Join-Path $value "bin"
            if (Test-Path $binPath) {
                return @{ Path = $binPath; Source = "env:$var" }
            }
        }
    }
    return $null
}

function Find-FromSearchPaths {
    param([object]$Config, [string]$ToolchainName)
    if ($Config) {
        $searchPaths = $null
        if ($Config.searchPaths) {
            $searchPaths = $Config.searchPaths.$ToolchainName
        }
        elseif ($Config.search_paths) {
            $searchPaths = $Config.search_paths.$ToolchainName
        }
        if ($searchPaths) {
            foreach ($path in $searchPaths) {
                if (Test-Path $path) {
                    return @{ Path = $path; Source = "search_paths" }
                }
            }
        }
    }
    return $null
}

function Test-ToolchainPath {
    param([string]$Path, [string]$ToolchainName)
    if (-not (Test-Path $Path)) {
        return $false
    }
    $executables = $script:ToolchainExecutables[$ToolchainName]
    foreach ($exe in $executables) {
        $fullPath = Join-Path $Path $exe
        if (Test-Path $fullPath) {
            return $true
        }
    }
    return $false
}

function Get-ToolchainVersion {
    param([string]$ToolchainName, [string]$ToolchainPath)
    try {
        $executables = $script:ToolchainExecutables[$ToolchainName]
        foreach ($exe in $executables) {
            $fullPath = Join-Path $ToolchainPath $exe
            if (Test-Path $fullPath) {
                $output = & $fullPath --version 2>$null | Select-Object -First 1
                return $output
            }
        }
    }
    catch {}
    return "Version detection failed"
}

function Get-UserInputPath {
    param(
        [string]$ToolchainName,
        [array]$FoundPaths
    )
    
    Write-Host ""
    Write-Host "========================================" -ForegroundColor Yellow
    Write-Host "[$ToolchainName] Toolchain Path Required" -ForegroundColor Yellow
    Write-Host "========================================" -ForegroundColor Yellow
    
    if ($FoundPaths.Count -gt 0) {
        Write-Host "Found possible paths from system:" -ForegroundColor Gray
        for ($i = 0; $i -lt $FoundPaths.Count; $i++) {
            Write-Host "  $($i + 1). $($FoundPaths[$i].Path) ($($FoundPaths[$i].Source))" -ForegroundColor Gray
        }
        Write-Host ""
        Write-Host "Select a path (enter number) or enter custom path (or 'q' to quit):" -ForegroundColor White
    }
    else {
        Write-Host "No paths found in system environment variables." -ForegroundColor Gray
        Write-Host "Please enter $ToolchainName path (or 'q' to quit):" -ForegroundColor White
    }
    
    Write-Host "> " -NoNewline
    $input = Read-Host
    
    if ($input -eq 'q' -or $input -eq 'Q') {
        return $null
    }
    
    # Check if input is a number selection
    if ($FoundPaths.Count -gt 0) {
        $selection = 0
        if ([int]::TryParse($input, [ref]$selection) -and $selection -ge 1 -and $selection -le $FoundPaths.Count) {
            return $FoundPaths[$selection - 1].Path
        }
    }
    
    # Treat as custom path
    $input = $input.Trim('"').Trim("'")
    if (Test-Path $input) {
        return $input
    }
    else {
        Write-Error "Path not found: $input"
        return $null
    }
}

function Setup-Toolchain {
    param(
        [string]$ToolchainName,
        [object]$Config,
        [bool]$Interactive
    )
    
    Write-Host ""
    Write-Header "[$ToolchainName] Toolchain Setup"
    
    $foundPaths = @()
    $selectedPath = $null
    
    # Step 1: Check JSON config
    Write-Step 1 "Checking JSON configuration..."
    if ($Config -and $Config.toolchains.$ToolchainName.path) {
        $configPath = $Config.toolchains.$ToolchainName.path
        if ($configPath -and (Test-ToolchainPath -Path $configPath -ToolchainName $ToolchainName)) {
            Write-Host "  Found in config: $configPath" -ForegroundColor Gray
            $selectedPath = $configPath
        }
    }
    
    # Step 2: Check environment variables
    if (-not $selectedPath) {
        Write-Step 2 "Scanning system environment variables..."
        $envResult = Find-FromEnvVars -EnvVars $script:EnvVarMappings[$ToolchainName]
        if ($envResult) {
            Write-Host "  Found: $($envResult.Path) ($($envResult.Source))" -ForegroundColor Gray
            $foundPaths += $envResult
        }
    }
    
    # Step 3: Check PATH
    if (-not $selectedPath -and $foundPaths.Count -eq 0) {
        Write-Step 3 "Searching in PATH..."
        $pathResult = Find-InPath -Executables $script:ToolchainExecutables[$ToolchainName]
        if ($pathResult) {
            Write-Host "  Found in PATH: $pathResult" -ForegroundColor Gray
            $foundPaths += @{ Path = $pathResult; Source = "PATH" }
        }
    }
    
    # Step 4: Check search paths
    if (-not $selectedPath -and $foundPaths.Count -eq 0) {
        Write-Step 4 "Checking default search paths..."
        $searchResult = Find-FromSearchPaths -Config $Config -ToolchainName $ToolchainName
        if ($searchResult) {
            Write-Host "  Found: $($searchResult.Path)" -ForegroundColor Gray
            $foundPaths += $searchResult
        }
    }
    
    # Interactive mode if needed
    if (-not $selectedPath) {
        if ($foundPaths.Count -eq 1 -and -not $Interactive) {
            # Auto-select single found path
            $selectedPath = $foundPaths[0].Path
            Write-Host "  Auto-selected: $selectedPath" -ForegroundColor Gray
        }
        elseif ($Interactive -or $foundPaths.Count -gt 1 -or $foundPaths.Count -eq 0) {
            $selectedPath = Get-UserInputPath -ToolchainName $ToolchainName -FoundPaths $foundPaths
        }
    }
    
    if (-not $selectedPath) {
        Write-Error "$ToolchainName toolchain not configured"
        return $false
    }
    
    # Validate path
    Write-Host ""
    Write-Host "[Validating] Checking path validity..." -ForegroundColor Gray
    if (-not (Test-ToolchainPath -Path $selectedPath -ToolchainName $ToolchainName)) {
        Write-Error "Invalid toolchain path: $selectedPath"
        return $false
    }
    
    Write-Success "Path validated: $selectedPath"
    
    # Set environment variables
    switch ($ToolchainName) {
        "GCC" {
            $env:GCC_ARM_PATH = $selectedPath
            $env:GNU_TOOLS_FOR_STM32 = Split-Path $selectedPath -Parent
            if ($env:Path -notlike "*$selectedPath*") {
                $env:Path = "$selectedPath;$env:Path"
            }
        }
        "AC6" {
            $env:ARMCLANG_PATH = $selectedPath
            $env:ARM_COMPILER_6 = Split-Path $selectedPath -Parent
            if ($env:Path -notlike "*$selectedPath*") {
                $env:Path = "$selectedPath;$env:Path"
            }
        }
        "STClang" {
            $env:STARM_CLANG_PATH = $selectedPath
            $env:ST_ARM_CLANG = Split-Path $selectedPath -Parent
            $gccPath = $env:GCC_ARM_PATH
            if ($gccPath) {
                $env:STARM_SYSROOT = Join-Path (Split-Path $gccPath -Parent) "arm-none-eabi"
            }
            if ($env:Path -notlike "*$selectedPath*") {
                $env:Path = "$selectedPath;$env:Path"
            }
        }
    }
    
    # Get version
    $version = Get-ToolchainVersion -ToolchainName $ToolchainName -ToolchainPath $selectedPath
    Write-Host "  Version: $version" -ForegroundColor Gray
    
    # Save to config
    if ($Config) {
        $Config.toolchains.$ToolchainName.path = $selectedPath
        Save-Config -Config $Config
    }
    
    Write-Success "$ToolchainName environment configured"
    return $true
}

# Main execution
Write-Header "STM32 Toolchain Environment Setup"
Write-Host "Config file: $ConfigPath" -ForegroundColor Gray
Write-Host ""

$config = Load-Config

$setupResults = @()
switch ($Toolchain) {
    "GCC" { $setupResults += Setup-Toolchain -ToolchainName "GCC" -Config $config -Interactive $ForceInteractive }
    "AC6" { $setupResults += Setup-Toolchain -ToolchainName "AC6" -Config $config -Interactive $ForceInteractive }
    "STClang" { $setupResults += Setup-Toolchain -ToolchainName "STClang" -Config $config -Interactive $ForceInteractive }
    "All" {
        $setupResults += Setup-Toolchain -ToolchainName "GCC" -Config $config -Interactive $ForceInteractive
        $setupResults += Setup-Toolchain -ToolchainName "AC6" -Config $config -Interactive $ForceInteractive
        $setupResults += Setup-Toolchain -ToolchainName "STClang" -Config $config -Interactive $ForceInteractive
    }
}

Write-Host ""
Write-Header "Setup Summary"

if ($ShowInfo) {
    Write-Host "Environment Variables:" -ForegroundColor Yellow
    Get-ChildItem Env: | Where-Object {
        $_.Name -match "ARM|GCC|STM32|CLANG" -and
        $_.Name -notmatch "PROCESSOR|PROGRAM|COMMON"
    } | Format-Table -AutoSize
}

if ($setupResults -contains $true) {
    Write-Success "Setup completed successfully!"
    exit 0
}
else {
    Write-Error "Failed to configure any toolchain"
    exit 1
}
