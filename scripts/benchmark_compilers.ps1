# STM32 Compiler Benchmark Script
# Compares GCC, ARMClang (AC6), and ST-ARM-Clang performance

param(
    [string]$BuildType = "Release",
    [int]$Iterations = 3,
    [switch]$CleanBuilds = $true
)

# Configuration
$ProjectRoot = "${PSScriptRoot}\.."
$ResultsDir = "${ProjectRoot}\benchmark_results"
$Timestamp = Get-Date -Format "yyyyMMdd_HHmmss"
$ReportFile = "${ResultsDir}\benchmark_report_${Timestamp}.md"

# Toolchain configurations
$Toolchains = @(
    @{
        Name = "GCC"
        BuildDir = "${ProjectRoot}\build-gcc"
        ToolchainFile = "${ProjectRoot}\cmake\gcc-arm-none-eabi.cmake"
        SizeTool = "${env:ARM_GCC_PATH}\arm-none-eabi-size.exe"
        ElfSuffix = ".elf"
        EnvPath = "D:\STM32CubeCLT\GNU-tools-for-STM32\bin"
    },
    @{
        Name = "ARMClang (AC6)"
        BuildDir = "${ProjectRoot}\build-armclang"
        ToolchainFile = "${ProjectRoot}\cmake\armclang-toolchain.cmake"
        SizeTool = "D:\Keil_v5\ARM\ARMCLANG\bin\fromelf.exe"
        ElfSuffix = ".axf"
        EnvPath = "D:\Keil_v5\ARM\ARMCLANG\bin"
    },
    @{
        Name = "ST-ARM-Clang"
        BuildDir = "${ProjectRoot}\build-starm"
        ToolchainFile = "${ProjectRoot}\cmake\starm-clang-toolchain.cmake"
        SizeTool = "D:\STM32CubeCLT\st-arm-clang\bin\starm-size.exe"
        ElfSuffix = ".elf"
        EnvPath = "D:\STM32CubeCLT\st-arm-clang\bin;D:\STM32CubeCLT\GNU-tools-for-STM32\bin"
    }
)

# Create results directory
if (-not (Test-Path $ResultsDir)) {
    New-Item -ItemType Directory -Path $ResultsDir -Force | Out-Null
}

# Results collection
$Results = @()

function Test-ToolchainAvailable {
    param([hashtable]$Toolchain)
    
    $cmakeExists = Get-Command cmake -ErrorAction SilentlyContinue
    if (-not $cmakeExists) {
        Write-Error "CMake not found in PATH"
        return $false
    }
    
    # Check if toolchain file exists
    if (-not (Test-Path $Toolchain.ToolchainFile)) {
        Write-Warning "Toolchain file not found: $($Toolchain.ToolchainFile)"
        return $false
    }
    
    return $true
}

function Measure-BuildTime {
    param(
        [string]$BuildDir,
        [string]$ToolchainFile,
        [string]$EnvPath
    )
    
    # Clean build directory if requested
    if ($CleanBuilds -and (Test-Path $BuildDir)) {
        Remove-Item -Recurse -Force $BuildDir
    }
    
    # Setup environment
    $env:PATH = "$EnvPath;$env:PATH"
    
    # Configure
    $configArgs = @(
        "-B", $BuildDir,
        "-G", "Ninja",
        "-DCMAKE_TOOLCHAIN_FILE=$ToolchainFile",
        "-DCMAKE_BUILD_TYPE=$BuildType"
    )
    
    $configOutput = & cmake @configArgs 2>&1
    $configExitCode = $LASTEXITCODE
    
    if ($configExitCode -ne 0) {
        Write-Error "CMake configuration failed with exit code $configExitCode"
        return @{ Success = $false; Error = "Configuration failed" }
    }
    
    # Measure build time
    $stopwatch = [System.Diagnostics.Stopwatch]::StartNew()
    $buildOutput = & cmake --build $BuildDir -j16 2>&1
    $buildExitCode = $LASTEXITCODE
    $stopwatch.Stop()
    
    # Count errors and warnings
    $errorCount = ($buildOutput | Select-String -Pattern "error:" | Measure-Object).Count
    $warningCount = ($buildOutput | Select-String -Pattern "warning:" | Measure-Object).Count
    
    return @{
        Success = ($buildExitCode -eq 0)
        Duration = $stopwatch.Elapsed
        ErrorCount = $errorCount
        WarningCount = $warningCount
        Output = $buildOutput
    }
}

function Get-BinarySize {
    param(
        [string]$BuildDir,
        [string]$ProjectName = "RSCF_A",
        [string]$ElfSuffix,
        [string]$SizeTool
    )
    
    $elfFile = Join-Path $BuildDir "${ProjectName}${ElfSuffix}"
    
    if (-not (Test-Path $elfFile)) {
        return @{ Text = 0; Data = 0; Bss = 0; Total = 0 }
    }
    
    # Handle different size tools
    if ($SizeTool -like "*fromelf*") {
        # ARMClang fromelf
        $sizeOutput = & $SizeTool --text -s $elfFile 2>&1
        
        # Parse fromelf output (simplified)
        $text = 0
        $data = 0
        $bss = 0
        
        foreach ($line in $sizeOutput) {
            if ($line -match "Code\s+RO\s+RW\s+ZI") {
                # Parse the size line
                $parts = $line -split '\s+'
                if ($parts.Count -ge 5) {
                    $text = [int]$parts[1]
                    $data = [int]$parts[3]
                    $bss = [int]$parts[4]
                }
            }
        }
        
        return @{
            Text = $text
            Data = $data
            Bss = $bss
            Total = $text + $data + $bss
        }
    }
    else {
        # GCC size or ST-ARM-Clang size
        $sizeOutput = & $SizeTool -B $elfFile 2>&1
        $lines = $sizeOutput -split "`n"
        
        foreach ($line in $lines) {
            if ($line -match "^\s*(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s+") {
                return @{
                    Text = [int]$matches[1]
                    Data = [int]$matches[2]
                    Bss = [int]$matches[3]
                    Total = [int]$matches[4]
                }
            }
        }
    }
    
    return @{ Text = 0; Data = 0; Bss = 0; Total = 0 }
}

# Main benchmark loop
Write-Host "========================================" -ForegroundColor Cyan
Write-Host "STM32 Compiler Benchmark" -ForegroundColor Cyan
Write-Host "Build Type: $BuildType" -ForegroundColor Cyan
Write-Host "Iterations: $Iterations" -ForegroundColor Cyan
Write-Host "========================================" -ForegroundColor Cyan

foreach ($toolchain in $Toolchains) {
    Write-Host "`nTesting $($toolchain.Name)..." -ForegroundColor Yellow
    
    # Check if toolchain is available
    if (-not (Test-ToolchainAvailable $toolchain)) {
        Write-Warning "Skipping $($toolchain.Name) - toolchain not available"
        continue
    }
    
    $iterationResults = @()
    
    for ($i = 1; $i -le $Iterations; $i++) {
        Write-Host "  Iteration $i/$Iterations..." -NoNewline
        
        $buildResult = Measure-BuildTime `
            -BuildDir $toolchain.BuildDir `
            -ToolchainFile $toolchain.ToolchainFile `
            -EnvPath $toolchain.EnvPath
        
        if ($buildResult.Success) {
            Write-Host " SUCCESS ($($buildResult.Duration.ToString('mm\:ss\.ff')))" -ForegroundColor Green
            $iterationResults += $buildResult.Duration.TotalSeconds
        }
        else {
            Write-Host " FAILED" -ForegroundColor Red
            Write-Host "  Error: $($buildResult.Error)"
            break
        }
    }
    
    # Calculate average build time
    if ($iterationResults.Count -gt 0) {
        $avgBuildTime = ($iterationResults | Measure-Object -Average).Average
        $minBuildTime = ($iterationResults | Measure-Object -Minimum).Minimum
        $maxBuildTime = ($iterationResults | Measure-Object -Maximum).Maximum
        
        # Get binary size
        $binarySize = Get-BinarySize `
            -BuildDir $toolchain.BuildDir `
            -ElfSuffix $toolchain.ElfSuffix `
            -SizeTool $toolchain.SizeTool
        
        $result = @{
            Toolchain = $toolchain.Name
            AvgBuildTime = $avgBuildTime
            MinBuildTime = $minBuildTime
            MaxBuildTime = $maxBuildTime
            TextSize = $binarySize.Text
            DataSize = $binarySize.Data
            BssSize = $binarySize.Bss
            TotalSize = $binarySize.Total
            ErrorCount = $buildResult.ErrorCount
            WarningCount = $buildResult.WarningCount
        }
        
        $Results += $result
        
        Write-Host "  Average Build Time: $($avgBuildTime.ToString('F2'))s" -ForegroundColor Cyan
        Write-Host "  Binary Size - Text: $($binarySize.Text), Data: $($binarySize.Data), BSS: $($binarySize.Bss)" -ForegroundColor Cyan
    }
}

# Generate Report
$report = @"
# STM32 Compiler Benchmark Report

**Date:** $(Get-Date -Format "yyyy-MM-dd HH:mm:ss")  
**Build Type:** $BuildType  
**Iterations:** $Iterations per toolchain

## Summary

| Toolchain | Avg Build Time (s) | Min (s) | Max (s) | Text (bytes) | Data (bytes) | BSS (bytes) | Total (bytes) | Errors | Warnings |
|-----------|-------------------|---------|---------|--------------|--------------|-------------|---------------|--------|----------|
"@

foreach ($r in $Results) {
    $report += "| $($r.Toolchain) | $($r.AvgBuildTime.ToString('F2')) | $($r.MinBuildTime.ToString('F2')) | $($r.MaxBuildTime.ToString('F2')) | $($r.TextSize) | $($r.DataSize) | $($r.BssSize) | $($r.TotalSize) | $($r.ErrorCount) | $($r.WarningCount) |`n"
}

$report += @"

## Detailed Results

"@

foreach ($r in $Results) {
    $report += @"
### $($r.Toolchain)

- **Build Time Statistics:**
  - Average: $($r.AvgBuildTime.ToString('F2')) seconds
  - Minimum: $($r.MinBuildTime.ToString('F2')) seconds
  - Maximum: $($r.MaxBuildTime.ToString('F2')) seconds

- **Binary Size:**
  - Text (Code): $($r.TextSize) bytes
  - Data (Initialized): $($r.DataSize) bytes
  - BSS (Zero-initialized): $($r.BssSize) bytes
  - **Total: $($r.TotalSize) bytes**

- **Build Quality:**
  - Errors: $($r.ErrorCount)
  - Warnings: $($r.WarningCount)

"@
}

# Add comparison analysis
if ($Results.Count -ge 2) {
    $gccResult = $Results | Where-Object { $_.Toolchain -eq "GCC" }
    
    $report += @"
## Comparative Analysis

### Build Speed Comparison (relative to GCC)

"@
    
    foreach ($r in $Results) {
        if ($gccResult -and $r.Toolchain -ne "GCC") {
            $speedup = $gccResult.AvgBuildTime / $r.AvgBuildTime
            $percentage = (($speedup - 1) * 100)
            if ($percentage -gt 0) {
                $report += "- **$($r.Toolchain)**: $($speedup.ToString('F2'))x faster (+$($percentage.ToString('F1'))%)`n"
            }
            else {
                $report += "- **$($r.Toolchain)**: $($speedup.ToString('F2'))x slower ($($percentage.ToString('F1'))%)`n"
            }
        }
    }
    
    $report += @"

### Code Size Comparison (relative to GCC)

"@
    
    foreach ($r in $Results) {
        if ($gccResult -and $r.Toolchain -ne "GCC") {
            $sizeRatio = $r.TotalSize / $gccResult.TotalSize
            $savings = ((1 - $sizeRatio) * 100)
            if ($savings -gt 0) {
                $report += "- **$($r.Toolchain)**: $($savings.ToString('F1'))% smaller`n"
            }
            else {
                $report += "- **$($r.Toolchain)**: $([Math]::Abs($savings).ToString('F1'))% larger`n"
            }
        }
    }
}

$report += @"

## Recommendations

Based on the benchmark results:

1. **For Fastest Compilation:** 
2. **For Smallest Code Size:**
3. **For Best Compatibility:**
4. **Overall Recommendation:**

---
*Generated by STM32 Compiler Benchmark Script*
"@

# Save report
$report | Out-File -FilePath $ReportFile -Encoding UTF8

Write-Host "`n========================================" -ForegroundColor Green
Write-Host "Benchmark Complete!" -ForegroundColor Green
Write-Host "Report saved to: $ReportFile" -ForegroundColor Green
Write-Host "========================================" -ForegroundColor Green

# Display summary table
$Results | Format-Table -Property Toolchain, @{Name="Avg Time (s)"; Expression={$_.AvgBuildTime.ToString('F2')}}, @{Name="Total Size"; Expression={$_.TotalSize}} -AutoSize
