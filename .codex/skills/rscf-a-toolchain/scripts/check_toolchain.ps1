#Requires -Version 7.0

<#
.SYNOPSIS
    Detect and display installed STM32 cross-compilation toolchains.

.DESCRIPTION
    Checks for GCC, AC6, and ST-Clang toolchains in standard installation paths.
    If toolchains are not found, displays warnings and provides options to download
    or copy them to the build_tools directory.

.EXAMPLE
    .\check_toolchain.ps1
    Detects all installed toolchains and displays summary.
#>

[CmdletBinding()]
param(
    [Parameter()]
    [switch]$AutoInstall
)

$ScriptDir = $PSScriptRoot
$ProjectRoot = Resolve-Path (Join-Path $ScriptDir "..\..\..\..")
$BuildToolsRoot = Join-Path $ProjectRoot "build_tools"

# Standard installation paths to check
$ToolchainPaths = @{
    GCC = @(
        "D:\STM32CubeCLT\GNU-tools-for-STM32\bin",
        "C:\ST\STM32CubeCLT\GNU-tools-for-STM32\bin",
        "C:\Program Files\STMicroelectronics\STM32CubeCLT\GNU-tools-for-STM32\bin"
    )
    AC6 = @(
        "D:\Keil_v5\ARM\ARMCLANG\bin",
        "C:\Keil_v5\ARM\ARMCLANG\bin",
        "C:\Keil\ARM\ARMCLANG\bin"
    )
    STClang = @(
        "D:\STM32CubeCLT\st-arm-clang\bin",
        "C:\ST\STM32CubeCLT\st-arm-clang\bin",
        "C:\Program Files\STMicroelectronics\STM32CubeCLT\st-arm-clang\bin"
    )
}

# Download URLs for toolchains
$ToolchainDownloads = @{
    GCC = @{
        Name = "GNU Arm Embedded Toolchain"
        Url = "https://developer.arm.com/downloads/-/gnu-rm"
        DownloadPage = "https://developer.arm.com/tools-and-software/open-source-software/developer-tools/gnu-toolchain/gnu-rm/downloads"
        Description = "GNU Arm Embedded Toolchain 10.3-2021.10 or later recommended"
    }
    STClang = @{
        Name = "STM32CubeCLT"
        Url = "https://www.st.com/en/development-tools/stm32cubeclt.html"
        DownloadPage = "https://www.st.com/en/development-tools/stm32cubeclt.html#get-software"
        Description = "STM32CubeCLT includes ST-Clang and GCC toolchains"
    }
}

# Local build_tools paths
$BuildToolsPaths = @{
    Root = $BuildToolsRoot
    GCC = (Join-Path $BuildToolsRoot "GCC")
    STClang = (Join-Path $BuildToolsRoot "STClang")
}

function Find-ToolchainPath {
    param([string]$ToolchainName)
    $paths = $ToolchainPaths[$ToolchainName]
    foreach ($path in $paths) {
        if (Test-Path $path) {
            return $path
        }
    }
    return $null
}

function Get-ToolchainVersion {
    param([string]$ToolchainName, [string]$ToolchainPath)
    try {
        switch ($ToolchainName) {
            "GCC" {
                $exe = Join-Path $ToolchainPath "arm-none-eabi-gcc.exe"
                if (Test-Path $exe) {
                    $output = & $exe --version 2>$null | Select-Object -First 1
                    return $output
                }
            }
            "AC6" {
                $exe = Join-Path $ToolchainPath "armclang.exe"
                if (Test-Path $exe) {
                    $output = & $exe --version 2>$null | Select-Object -First 1
                    return $output
                }
            }
            "STClang" {
                $exe = Join-Path $ToolchainPath "starm-clang.exe"
                if (Test-Path $exe) {
                    $output = & $exe --version 2>$null | Select-Object -First 1
                    return $output
                }
            }
        }
    }
    catch {
        return "Detection failed"
    }
    return "Not found"
}

function Test-ToolchainComponent {
    param([string]$ToolchainName, [string]$ToolchainPath)
    $components = @()
    switch ($ToolchainName) {
        "GCC" {
            $components = @("arm-none-eabi-gcc.exe", "arm-none-eabi-g++.exe", "arm-none-eabi-as.exe", "arm-none-eabi-ld.exe", "arm-none-eabi-objcopy.exe")
        }
        "AC6" {
            $components = @("armclang.exe", "armlink.exe", "armar.exe", "fromelf.exe")
        }
        "STClang" {
            $components = @("starm-clang.exe", "starm-clang++.exe", "starm-lld.exe", "starm-objcopy.exe")
        }
    }
    $found = 0
    $total = $components.Count
    foreach ($comp in $components) {
        $compPath = Join-Path $ToolchainPath $comp
        if (Test-Path $compPath) {
            $found++
        }
    }
    return "$found/$total"
}

function Show-ToolchainNotFoundWarning {
    param([string]$ToolchainName)
    
    Write-Host ""
    Write-Host "[!] WARNING: $ToolchainName toolchain not found!" -ForegroundColor Red
    Write-Host "    This toolchain is required for building the RSCF_A project." -ForegroundColor Yellow
    Write-Host ""
}

function Show-DownloadInstructions {
    param([string]$ToolchainName)
    
    $info = $ToolchainDownloads[$ToolchainName]
    if ($info) {
        Write-Host "    Download Information:" -ForegroundColor Cyan
        Write-Host "    - Name: $($info.Name)" -ForegroundColor Gray
        Write-Host "    - Official URL: $($info.Url)" -ForegroundColor Gray
        Write-Host "    - Download Page: $($info.DownloadPage)" -ForegroundColor Gray
        Write-Host "    - Note: $($info.Description)" -ForegroundColor Gray
        Write-Host ""
    }
}

function Copy-AC6FromKeil {
    param([string]$SourcePath)
    
    $destPath = $BuildToolsPaths.AC6
    Write-Host "    Copying AC6 from Keil installation..." -ForegroundColor Yellow
    Write-Host "    Source: $SourcePath" -ForegroundColor Gray
    Write-Host "    Destination: $destPath" -ForegroundColor Gray
    
    try {
        # Create destination directory
        if (-not (Test-Path $destPath)) {
            New-Item -ItemType Directory -Path $destPath -Force | Out-Null
        }
        
        # Copy AC6 files
        $sourceDir = Split-Path $SourcePath -Parent
        Write-Host "    Copying ARMCLANG files..." -ForegroundColor Gray
        Copy-Item -Path $sourceDir -Destination $destPath -Recurse -Force -ErrorAction Stop
        
        Write-Host "    [SUCCESS] AC6 toolchain copied to build_tools!" -ForegroundColor Green
        return $true
    }
    catch {
        Write-Host "    [FAILED] Could not copy AC6: $_" -ForegroundColor Red
        return $false
    }
}

function Install-GCCFromSTM32CubeCLT {
    Write-Host ""
    Write-Host "    GCC can be installed via STM32CubeCLT:" -ForegroundColor Cyan
    Write-Host "    1. Download STM32CubeCLT from: https://www.st.com/en/development-tools/stm32cubeclt.html" -ForegroundColor Gray
    Write-Host "    2. Run the installer and select 'GNU Tools for STM32'" -ForegroundColor Gray
    Write-Host "    3. Default install path: D:\STM32CubeCLT\GNU-tools-for-STM32" -ForegroundColor Gray
    Write-Host ""
    
    if ($AutoInstall) {
        Write-Host "    Auto-install not supported. Please download manually." -ForegroundColor Yellow
    }
}

function Install-STClangFromSTM32CubeCLT {
    Write-Host ""
    Write-Host "    ST-Clang can be installed via STM32CubeCLT:" -ForegroundColor Cyan
    Write-Host "    1. Download STM32CubeCLT from: https://www.st.com/en/development-tools/stm32cubeclt.html" -ForegroundColor Gray
    Write-Host "    2. Run the installer and select 'ST-ARM-Clang'" -ForegroundColor Gray
    Write-Host "    3. Default install path: D:\STM32CubeCLT\st-arm-clang" -ForegroundColor Gray
    Write-Host ""
    
    if ($AutoInstall) {
        Write-Host "    Auto-install not supported. Please download manually." -ForegroundColor Yellow
    }
}

# Main execution
Write-Host "========================================" -ForegroundColor Cyan
Write-Host "STM32 Toolchain Detection" -ForegroundColor Cyan
Write-Host "Project: RSCF_A (STM32F427)" -ForegroundColor Cyan
Write-Host "========================================" -ForegroundColor Cyan
Write-Host ""

$toolchains = @("GCC", "AC6", "STClang")
$foundCount = 0
$missingToolchains = @()

foreach ($tc in $toolchains) {
    $path = Find-ToolchainPath $tc
    if ($path) {
        $foundCount++
        Write-Host "[$tc] " -NoNewline -ForegroundColor Green
        Write-Host "FOUND" -ForegroundColor Green
        Write-Host "  Path: $path" -ForegroundColor Gray
        Write-Host "  Version: $(Get-ToolchainVersion $tc $path)" -ForegroundColor Gray
        Write-Host "  Components: $(Test-ToolchainComponent $tc $path)" -ForegroundColor Gray
    }
    else {
        $missingToolchains += $tc
        Write-Host "[$tc] " -NoNewline -ForegroundColor Red
        Write-Host "NOT FOUND" -ForegroundColor Red
        Write-Host "  Searched paths:" -ForegroundColor Gray
        foreach ($p in $ToolchainPaths[$tc]) {
            Write-Host "    - $p" -ForegroundColor DarkGray
        }
    }
    Write-Host ""
}

# Handle missing toolchains
if ($missingToolchains.Count -gt 0) {
    Write-Host "========================================" -ForegroundColor Yellow
    Write-Host "MISSING TOOLCHAINS DETECTED" -ForegroundColor Yellow
    Write-Host "========================================" -ForegroundColor Yellow
    Write-Host ""
    
    foreach ($tc in $missingToolchains) {
        Show-ToolchainNotFoundWarning -ToolchainName $tc
        
        switch ($tc) {
            "GCC" {
                Show-DownloadInstructions -ToolchainName "GCC"
                Install-GCCFromSTM32CubeCLT
            }
            "AC6" {
                Write-Host "    AC6 requires Keil MDK installation." -ForegroundColor Cyan
                Write-Host "    - Keil MDK can be downloaded from: https://www.keil.com/download" -ForegroundColor Gray
                Write-Host "    - After installation, AC6 will be available at: D:\Keil_v5\ARM\ARMCLANG" -ForegroundColor Gray
                Write-Host ""
                
                # Check if Keil is installed in any location
                $keilPath = Find-ToolchainPath "AC6"
                if ($keilPath) {
                    Write-Host "    Keil AC6 found at: $keilPath" -ForegroundColor Green
                    Write-Host "    Use the following command to copy AC6 to build_tools:" -ForegroundColor Yellow
                    Write-Host "    Copy-Item -Path '$(Split-Path $keilPath -Parent)' -Destination '$($BuildToolsPaths.Root)\AC6' -Recurse -Force" -ForegroundColor Gray
                }
            }
            "STClang" {
                Show-DownloadInstructions -ToolchainName "STClang"
                Install-STClangFromSTM32CubeCLT
            }
        }
        Write-Host ""
    }
}

# Summary
Write-Host "========================================" -ForegroundColor Cyan
if ($foundCount -eq 3) {
    Write-Host "All toolchains detected successfully!" -ForegroundColor Green
}
else {
    Write-Host "Summary: $foundCount/3 toolchains detected" -ForegroundColor $(if ($foundCount -gt 0) { "Yellow" } else { "Red" })
    Write-Host "Missing: $($missingToolchains -join ', ')" -ForegroundColor Red
}
Write-Host "========================================" -ForegroundColor Cyan

exit $(if ($foundCount -eq 3) { 0 } else { 1 })
