param(
    [Parameter(Mandatory = $true)][string]$FirmwarePath,
    [string]$JLinkExe = '',
    [string]$Device = 'STM32F407IGHx',
    [string]$Interface = 'SWD',
    [int]$SpeedKHz = 4000,
    [string]$SerialNumber = ''
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$projectRoot = Split-Path -Parent $PSScriptRoot

function Resolve-JLinkExe {
    param([string]$Candidate)

    if ($Candidate) {
        if (-not (Test-Path -LiteralPath $Candidate)) {
            throw "J-Link Commander not found: $Candidate"
        }
        return (Resolve-Path -LiteralPath $Candidate).Path
    }

    $command = Get-Command JLink.exe -ErrorAction SilentlyContinue
    if ($command) {
        return $command.Source
    }

    $command = Get-Command JLinkExe.exe -ErrorAction SilentlyContinue
    if ($command) {
        return $command.Source
    }

    $defaultPath = 'D:\robot\software\jlink_864\JLink_V864\JLink.exe'
    if (Test-Path -LiteralPath $defaultPath) {
        return $defaultPath
    }

    throw 'J-Link Commander not found. Set JLINK_EXE or add J-Link to PATH.'
}

function Get-ProbeList {
    param([Parameter(Mandatory = $true)][string]$ResolvedJLinkExe)

    $probeOutput = "ShowEmuList`nexit`n" | & $ResolvedJLinkExe 2>&1 | Out-String
    $pattern = 'J-Link\[(?<Index>\d+)\]:\s+Connection:\s+(?<Connection>[^,]+),\s+Serial number:\s+(?<Serial>\d+),\s+ProductName:\s+(?<Product>.+)$'
    $probeList = @()

    foreach ($line in ($probeOutput -split "`r?`n")) {
        if ($line -match $pattern) {
            $probeList += [PSCustomObject]@{
                Index       = [int]$Matches.Index
                Connection  = $Matches.Connection.Trim()
                Serial      = $Matches.Serial.Trim()
                ProductName = $Matches.Product.Trim()
            }
        }
    }

    return $probeList
}

function Resolve-SerialNumber {
    param(
        [Parameter(Mandatory = $true)][string]$ResolvedJLinkExe,
        [string]$Candidate
    )

    if ($Candidate) {
        return $Candidate
    }

    $probeList = @(Get-ProbeList -ResolvedJLinkExe $ResolvedJLinkExe)
    if ($probeList.Count -eq 1) {
        return $probeList[0].Serial
    }

    if ($probeList.Count -eq 0) {
        throw 'No J-Link probe detected. Connect the probe or pass -SerialNumber explicitly.'
    }

    $serials = ($probeList | ForEach-Object { $_.Serial }) -join ', '
    throw "Multiple J-Link probes detected. Set JLINK_SERIAL to one of: $serials"
}

function Get-AsciiTempRoot {
    $systemDrive = $env:SystemDrive
    if ([string]::IsNullOrWhiteSpace($systemDrive)) {
        $systemDrive = 'C:'
    }

    $tempRoot = Join-Path $systemDrive 'rscf_c_jlink_tmp'
    if (-not (Test-Path -LiteralPath $tempRoot)) {
        New-Item -ItemType Directory -Path $tempRoot -Force | Out-Null
    }

    return $tempRoot
}

if (-not (Test-Path -LiteralPath $FirmwarePath)) {
    throw "Firmware file not found: $FirmwarePath"
}

$resolvedJLinkExe = Resolve-JLinkExe -Candidate $JLinkExe
$resolvedSerialNumber = Resolve-SerialNumber -ResolvedJLinkExe $resolvedJLinkExe -Candidate $SerialNumber

$logsDir = Join-Path $projectRoot 'logs\flash'
if (-not (Test-Path -LiteralPath $logsDir)) {
    New-Item -ItemType Directory -Path $logsDir -Force | Out-Null
}

$timestamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$logFile = Join-Path $logsDir ("jlink_flash_{0}.log" -f $timestamp)
$tempRoot = Get-AsciiTempRoot
$extension = [System.IO.Path]::GetExtension($FirmwarePath)
$firmwareCopyPath = Join-Path $tempRoot ("RSCF_C_{0}{1}" -f $timestamp, $extension)
$commandFilePath = Join-Path $tempRoot ("rscf_c_flash_{0}.jlink" -f $timestamp)

Copy-Item -LiteralPath $FirmwarePath -Destination $firmwareCopyPath -Force

@(
    'r'
    'h'
    ('loadfile "{0}"' -f $firmwareCopyPath)
    'r'
    'g'
    'exit'
) | Set-Content -Path $commandFilePath -Encoding ascii

try {
    $arguments = @()
    $arguments += '-device'
    $arguments += $Device
    $arguments += '-if'
    $arguments += $Interface
    $arguments += '-speed'
    $arguments += "$SpeedKHz"
    $arguments += '-autoconnect'
    $arguments += '1'
    $arguments += '-SelectEmuBySN'
    $arguments += $resolvedSerialNumber
    $arguments += '-CommandFile'
    $arguments += $commandFilePath

    Push-Location $projectRoot
    try {
        $flashOutput = & $resolvedJLinkExe @arguments 2>&1
        $flashOutput | Tee-Object -FilePath $logFile | Out-Host
        if ($LASTEXITCODE -ne 0) {
            throw "J-Link exited with code $LASTEXITCODE. See $logFile"
        }
    }
    finally {
        Pop-Location
    }

    $errorPattern = 'Cannot connect to target|No device found|Error while programming flash|Verification failed|FAILED'
    if (($flashOutput | Out-String) -match $errorPattern) {
        throw "J-Link reported a flash failure. See $logFile"
    }

    Write-Host "Flash completed. Log: $logFile" -ForegroundColor Green
}
finally {
    if (Test-Path -LiteralPath $commandFilePath) {
        Remove-Item -LiteralPath $commandFilePath -Force
    }
    if (Test-Path -LiteralPath $firmwareCopyPath) {
        Remove-Item -LiteralPath $firmwareCopyPath -Force
    }
}
