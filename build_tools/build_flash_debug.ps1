param(
    [ValidateSet('Debug', 'Release')]
    [string]$Config = 'Debug',

    [int]$Jobs = 16,

    [switch]$SkipBuild,

    [switch]$SkipFlash
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Write-Info {
    param([string]$Message)
    Write-Host "[INFO] $Message" -ForegroundColor Cyan
}

function Write-Success {
    param([string]$Message)
    Write-Host "[OK]   $Message" -ForegroundColor Green
}

function Write-Fail {
    param([string]$Message)
    Write-Host "[FAIL] $Message" -ForegroundColor Red
}

function Get-BuildDirName {
    param([string]$BuildConfig)

    if ($BuildConfig -eq 'Release') {
        return 'release'
    }

    return 'debug'
}

$ProjectRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$BuildDirName = Get-BuildDirName -BuildConfig $Config
$BuildDir = Join-Path $ProjectRoot (Join-Path 'builds\gcc' $BuildDirName)
$HexPath = Join-Path $BuildDir 'RSCF_C.hex'
$JLinkExe = 'D:\robot\software\jlink_864\JLink_V864\JLink.exe'
$FlashScript = Join-Path $ProjectRoot '.codex\skills\bfd-flash-programmer\scripts\jlink_flash.py'

if (-not (Test-Path -LiteralPath $JLinkExe)) {
    Write-Fail "Missing J-Link executable: $JLinkExe"
    exit 1
}

if (-not (Test-Path -LiteralPath $FlashScript)) {
    Write-Fail "Missing flash helper: $FlashScript"
    exit 1
}

if ($Jobs -le 0) {
    Write-Fail 'Jobs must be greater than 0.'
    exit 1
}

Write-Host '========================================' -ForegroundColor Cyan
Write-Host 'RSCF_C Build and Flash' -ForegroundColor Cyan
Write-Host '========================================' -ForegroundColor Cyan
Write-Info "Project root: $ProjectRoot"
Write-Info "Config: $Config"
Write-Info "Jobs: $Jobs"

Push-Location $ProjectRoot
try {
    if (-not $SkipBuild) {
        Write-Info "Building $Config"
        & cmake --build --preset $Config -j $Jobs
        if ($LASTEXITCODE -ne 0) {
            Write-Fail 'Build failed.'
            exit $LASTEXITCODE
        }
        Write-Success 'Build finished.'
    }
    else {
        Write-Info 'Build skipped.'
    }

    if (-not (Test-Path -LiteralPath $HexPath)) {
        Write-Fail "Missing firmware: $HexPath"
        exit 1
    }

    Write-Info "Firmware: $HexPath"

    if (-not $SkipFlash) {
        Write-Info 'Starting J-Link flash'
        $env:JLINK_EXE = $JLinkExe
        & python $FlashScript `
            --firmware $HexPath `
            --device STM32F407IGHx `
            --address 0x08000000 `
            --interface SWD `
            --speed 4000
        if ($LASTEXITCODE -ne 0) {
            Write-Fail 'Flash failed.'
            exit $LASTEXITCODE
        }
        Write-Success 'Flash finished.'
    }
    else {
        Write-Info 'Flash skipped.'
    }
}
finally {
    Pop-Location
}
