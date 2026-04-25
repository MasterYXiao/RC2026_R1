#Requires -Version 7.0
# convert_cmake_to_keil.ps1
# Keil MDK 工程转换工具 PowerShell 脚本
# 用于从 CMakeLists.txt 提取配置并转换到 Keil 工程

[CmdletBinding()]
param(
    # 工程根目录（可选，不指定时自动推断）
    [Parameter(Mandatory = $false)]
    [string]$ProjectRoot,

    # CMakeLists.txt 文件路径
    [Parameter(Mandatory = $false)]
    [string]$CMakeFile = "CMakeLists.txt",

    # .uvprojx 文件路径
    [Parameter(Mandatory = $false)]
    [string]$UvprojxFile = "MDK-ARM/RSCF_A.uvprojx",

    # .uvoptx 文件路径
    [Parameter(Mandatory = $false)]
    [string]$UvoptxFile = "MDK-ARM/RSCF_A.uvoptx",

    # 输出目录
    [Parameter(Mandatory = $false)]
    [string]$OutputDir = "output",

    # 是否备份原文件
    [Parameter(Mandatory = $false)]
    [switch]$Backup = $true,

    # 模拟运行，不修改文件
    [Parameter(Mandatory = $false)]
    [switch]$DryRun = $false
)

# 获取脚本所在目录
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path

# 解析工程根目录（默认从 scripts 向上四级到仓库根目录）
if (-not $ProjectRoot) {
    $ProjectRoot = Join-Path $ScriptDir "..\..\..\.."
}
$ProjectRoot = (Resolve-Path $ProjectRoot).Path

# 设置 Python 工具目录路径
$PythonToolsDir = (Resolve-Path (Join-Path $ScriptDir "..\tools")).Path

# 输出欢迎信息
Write-Host ""
Write-Host "===================================" -ForegroundColor Cyan
Write-Host "Keil MDK 工程转换工具 v1.0.0" -ForegroundColor Cyan
Write-Host "===================================" -ForegroundColor Cyan
Write-Host ""

# 验证文件存在性
Write-Host "[检查] 验证文件存在性..."

$CMakeFullPath = if ([System.IO.Path]::IsPathRooted($CMakeFile)) { $CMakeFile } else { Join-Path $ProjectRoot $CMakeFile }
$UvprojxFullPath = if ([System.IO.Path]::IsPathRooted($UvprojxFile)) { $UvprojxFile } else { Join-Path $ProjectRoot $UvprojxFile }
$UvoptxFullPath = if ([System.IO.Path]::IsPathRooted($UvoptxFile)) { $UvoptxFile } else { Join-Path $ProjectRoot $UvoptxFile }
$OutputFullPath = if ([System.IO.Path]::IsPathRooted($OutputDir)) { $OutputDir } else { Join-Path $ProjectRoot $OutputDir }

if (-not (Test-Path $CMakeFullPath)) {
    Write-Host "[错误] CMakeLists.txt 文件不存在：$CMakeFullPath" -ForegroundColor Red
    exit 1
}

if (-not (Test-Path $UvprojxFullPath)) {
    Write-Host "[错误] .uvprojx 文件不存在：$UvprojxFullPath" -ForegroundColor Red
    exit 1
}

Write-Host "  √ CMakeLists.txt: $CMakeFile" -ForegroundColor Green
Write-Host "  √ .uvprojx 文件：$UvprojxFile" -ForegroundColor Green

if (Test-Path $UvoptxFullPath) {
    Write-Host "  √ .uvoptx 文件：$UvoptxFile" -ForegroundColor Green
} else {
    Write-Host "  ! .uvoptx 文件不存在，将跳过" -ForegroundColor Yellow
}

Write-Host ""

# 设置运行参数
$PythonArgs = @(
    "-m", "keil_config_extractor.cli",
    "--cmake-file", $CMakeFullPath,
    "--uvprojx-file", $UvprojxFullPath,
    "--uvoptx-file", $UvoptxFullPath,
    "--output-dir", $OutputFullPath
)

if ($Backup) {
    $PythonArgs += "--backup"
} else {
    $PythonArgs += "--no-backup"
}

if ($DryRun) {
    $PythonArgs += "--dry-run"
    Write-Host "[模式] 模拟运行模式 - 不修改任何文件" -ForegroundColor Yellow
    Write-Host ""
}

if ($PSBoundParameters.ContainsKey('Verbose')) {
    $PythonArgs += "--verbose"
}

# 切换到 Python 包目录
Push-Location $PythonToolsDir

try {
    # 执行 Python 脚本
    Write-Host "[执行] 开始转换..." -ForegroundColor Cyan
    Write-Host ""

    & python @PythonArgs

    $exitCode = $LASTEXITCODE

    Write-Host ""

    if ($exitCode -eq 0) {
        Write-Host "[成功] 转换完成!" -ForegroundColor Green
    } else {
        Write-Host "[失败] 转换失败，请检查错误信息" -ForegroundColor Red
    }

    exit $exitCode

} catch {
    Write-Host "[错误] 执行失败：$_" -ForegroundColor Red
    exit 1
} finally {
    Pop-Location
}
