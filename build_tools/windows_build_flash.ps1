Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$ProjectRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$DefaultDevice = 'STM32F407IGHx'
$DefaultInterface = 'SWD'
$DefaultSpeedKHz = 4000

function Write-Info {
    param([string]$Message)
    Write-Host "[INFO] $Message" -ForegroundColor Cyan
}

function Write-Success {
    param([string]$Message)
    Write-Host "[OK]   $Message" -ForegroundColor Green
}

function Write-Warn {
    param([string]$Message)
    Write-Host "[WARN] $Message" -ForegroundColor Yellow
}

function Read-ExistingPath {
    param(
        [string]$Prompt,
        [string]$DefaultValue = ''
    )

    while ($true) {
        if ([string]::IsNullOrWhiteSpace($DefaultValue)) {
            $inputPath = Read-Host $Prompt
        }
        else {
            $inputPath = Read-Host "$Prompt [$DefaultValue]"
            if ([string]::IsNullOrWhiteSpace($inputPath)) {
                $inputPath = $DefaultValue
            }
        }

        if ([string]::IsNullOrWhiteSpace($inputPath)) {
            Write-Warn '路径不能为空。'
            continue
        }

        if (Test-Path -LiteralPath $inputPath) {
            return (Resolve-Path -LiteralPath $inputPath).Path
        }

        Write-Warn "路径不存在：$inputPath"
    }
}

function Resolve-ExecutableFromRoot {
    param(
        [Parameter(Mandatory = $true)][string]$Root,
        [Parameter(Mandatory = $true)][string[]]$CandidateNames,
        [string[]]$PreferredRelativePaths = @()
    )

    if ((Test-Path -LiteralPath $Root) -and -not (Test-Path -LiteralPath $Root -PathType Container)) {
        $leaf = Split-Path -Leaf $Root
        if ($CandidateNames -contains $leaf) {
            return (Resolve-Path -LiteralPath $Root).Path
        }
    }

    foreach ($relativePath in $PreferredRelativePaths) {
        $candidate = Join-Path $Root $relativePath
        if (Test-Path -LiteralPath $candidate) {
            return (Resolve-Path -LiteralPath $candidate).Path
        }
    }

    foreach ($candidateName in $CandidateNames) {
        $found = Get-ChildItem -Path $Root -Filter $candidateName -File -Recurse -ErrorAction SilentlyContinue |
            Select-Object -First 1 -ExpandProperty FullName
        if ($found) {
            return [System.IO.Path]::GetFullPath($found)
        }
    }

    return $null
}

function Show-ArrowMenu {
    param(
        [Parameter(Mandatory = $true)][string]$Title,
        [Parameter(Mandatory = $true)][string[]]$Options,
        [int]$DefaultIndex = 0
    )

    if ($Options.Count -eq 0) {
        throw '菜单项不能为空。'
    }

    $selectedIndex = [Math]::Min([Math]::Max($DefaultIndex, 0), $Options.Count - 1)
    $rawUi = $Host.UI.RawUI

    while ($true) {
        Clear-Host
        Write-Host $Title -ForegroundColor Cyan
        Write-Host '使用 ↑ / ↓ 选择，Enter 确认。' -ForegroundColor DarkGray
        Write-Host ''

        for ($index = 0; $index -lt $Options.Count; $index++) {
            if ($index -eq $selectedIndex) {
                Write-Host ("> " + $Options[$index]) -ForegroundColor Green
            }
            else {
                Write-Host ("  " + $Options[$index])
            }
        }

        $key = $rawUi.ReadKey('NoEcho,IncludeKeyDown')
        switch ($key.VirtualKeyCode) {
            38 {
                if ($selectedIndex -gt 0) {
                    $selectedIndex--
                }
            }
            40 {
                if ($selectedIndex -lt ($Options.Count - 1)) {
                    $selectedIndex++
                }
            }
            13 {
                return $selectedIndex
            }
        }
    }
}

function Invoke-ExternalCommand {
    param(
        [Parameter(Mandatory = $true)][string]$Executable,
        [Parameter(Mandatory = $true)][string[]]$Arguments,
        [string]$WorkingDirectory = $ProjectRoot,
        [string]$LogFile = ''
    )

    Write-Host ''
    Write-Info ((Split-Path -Leaf $Executable) + ' ' + ($Arguments -join ' '))

    Push-Location $WorkingDirectory
    try {
        $output = & $Executable @Arguments 2>&1
        if ($output) {
            $output | ForEach-Object { Write-Host $_ }
        }
        if (-not [string]::IsNullOrWhiteSpace($LogFile)) {
            $output | Out-File -FilePath $LogFile -Encoding utf8
        }
        if ($LASTEXITCODE -ne 0) {
            throw "命令执行失败，退出码：$LASTEXITCODE"
        }
    }
    finally {
        Pop-Location
    }
}

function Get-BuildArtifactPaths {
    param([Parameter(Mandatory = $true)][ValidateSet('Debug', 'Release')][string]$BuildType)

    $buildDirName = if ($BuildType -eq 'Debug') { 'debug' } else { 'release' }
    $buildDir = Join-Path $ProjectRoot (Join-Path 'builds\gcc' $buildDirName)
    return @{
        BuildDir = $buildDir
        ElfFile  = Join-Path $buildDir 'RSCF_C.elf'
        HexFile  = Join-Path $buildDir 'RSCF_C.hex'
        BinFile  = Join-Path $buildDir 'RSCF_C.bin'
    }
}

function Get-JLinkProbeList {
    param([Parameter(Mandatory = $true)][string]$JLinkExe)

    $probeOutput = "ShowEmuList`nexit`n" | & $JLinkExe 2>&1 | Out-String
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

function Get-AsciiJLinkTempRoot {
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

function Select-JLinkProbe {
    param([Parameter(Mandatory = $true)][object[]]$ProbeList)

    if ($ProbeList.Count -eq 0) {
        throw '未识别到 J-Link 设备。'
    }

    if ($ProbeList.Count -eq 1) {
        $probe = $ProbeList[0]
        Write-Success "已识别到唯一 J-Link：SN=$($probe.Serial) $($probe.ProductName)"
        return $probe
    }

    Write-Host ''
    Write-Host '识别到多个 J-Link，请输入序号选择：' -ForegroundColor Yellow
    for ($index = 0; $index -lt $ProbeList.Count; $index++) {
        $probe = $ProbeList[$index]
        Write-Host ("[$index] SN={0} {1} ({2})" -f $probe.Serial, $probe.ProductName, $probe.Connection)
    }

    while ($true) {
        $selection = Read-Host '请输入 J-Link 序号'
        if ($selection -match '^\d+$') {
            $selectedIndex = [int]$selection
            if ($selectedIndex -ge 0 -and $selectedIndex -lt $ProbeList.Count) {
                return $ProbeList[$selectedIndex]
            }
        }
        Write-Warn '输入无效，请重新输入。'
    }
}

function Invoke-JLinkFlash {
    param(
        [Parameter(Mandatory = $true)][string]$JLinkExe,
        [Parameter(Mandatory = $true)][string]$FirmwarePath,
        [Parameter(Mandatory = $true)][string]$SerialNumber,
        [string]$Device = $DefaultDevice,
        [string]$Interface = $DefaultInterface,
        [int]$SpeedKHz = $DefaultSpeedKHz
    )

    if (-not (Test-Path -LiteralPath $FirmwarePath)) {
        throw "固件不存在：$FirmwarePath"
    }

    $logsDir = Join-Path $ProjectRoot 'logs\flash'
    if (-not (Test-Path -LiteralPath $logsDir)) {
        New-Item -ItemType Directory -Path $logsDir -Force | Out-Null
    }

    $timestamp = Get-Date -Format 'yyyyMMdd_HHmmss'
    $logFile = Join-Path $logsDir ("jlink_flash_{0}.log" -f $timestamp)
    $jlinkTempRoot = Get-AsciiJLinkTempRoot
    $scriptPath = Join-Path $jlinkTempRoot ("rscf_c_flash_{0}.jlink" -f $timestamp)
    $firmwareCopyPath = Join-Path $jlinkTempRoot ("RSCF_C_{0}{1}" -f $timestamp, [System.IO.Path]::GetExtension($FirmwarePath))

    Copy-Item -LiteralPath $FirmwarePath -Destination $firmwareCopyPath -Force

    @(
        'r'
        'h'
        ('loadfile "{0}"' -f $firmwareCopyPath)
        'r'
        'g'
        'exit'
    ) | Set-Content -Path $scriptPath -Encoding ascii

    try {
        $arguments = @(
            '-device', $Device,
            '-if', $Interface,
            '-speed', "$SpeedKHz",
            '-autoconnect', '1',
            '-SelectEmuBySN', $SerialNumber,
            '-CommandFile', $scriptPath
        )

        Push-Location $ProjectRoot
        try {
            $flashOutput = & $JLinkExe @arguments 2>&1
            $flashOutput | Tee-Object -FilePath $logFile
            if ($LASTEXITCODE -ne 0) {
                throw "J-Link 退出码异常：$LASTEXITCODE"
            }
        }
        finally {
            Pop-Location
        }

        $errorPattern = 'Cannot connect to target|No device found|Error while programming flash|Verification failed|FAILED'
        if (($flashOutput | Out-String) -match $errorPattern) {
            throw "J-Link 输出包含失败标记，日志：$logFile"
        }

        Write-Success "烧录完成，日志：$logFile"
    }
    finally {
        if (Test-Path -LiteralPath $scriptPath) {
            Remove-Item -LiteralPath $scriptPath -Force
        }
        if (Test-Path -LiteralPath $firmwareCopyPath) {
            Remove-Item -LiteralPath $firmwareCopyPath -Force
        }
    }
}

Write-Host '========================================' -ForegroundColor Cyan
Write-Host 'RSCF_C Windows 构建 / 烧录脚本' -ForegroundColor Cyan
Write-Host '========================================' -ForegroundColor Cyan

$buildTypeIndex = Show-ArrowMenu -Title '请选择构建类型' -Options @('Debug', 'Release') -DefaultIndex 0
$buildType = @('Debug', 'Release')[$buildTypeIndex]

$cubeCltRoot = Read-ExistingPath -Prompt '请输入 STM32CubeCLT 安装路径'

$cmakeExe = Resolve-ExecutableFromRoot -Root $cubeCltRoot -CandidateNames @('cmake.exe') -PreferredRelativePaths @(
    'CMake\bin\cmake.exe',
    'cmake\bin\cmake.exe'
)
if (-not $cmakeExe) {
    throw '未在 STM32CubeCLT 路径下找到 cmake.exe。'
}

$ninjaExe = Resolve-ExecutableFromRoot -Root $cubeCltRoot -CandidateNames @('ninja.exe') -PreferredRelativePaths @(
    'Ninja\bin\ninja.exe',
    'ninja\ninja.exe',
    'ninja\bin\ninja.exe'
)
if (-not $ninjaExe) {
    throw '未在 STM32CubeCLT 路径下找到 ninja.exe。'
}

$gccExe = Resolve-ExecutableFromRoot -Root $cubeCltRoot -CandidateNames @('arm-none-eabi-gcc.exe') -PreferredRelativePaths @(
    'GNU-tools-for-STM32\bin\arm-none-eabi-gcc.exe',
    'GNU-tools-for-STM32\arm-none-eabi\bin\arm-none-eabi-gcc.exe',
    'gnu-tools-for-stm32\bin\arm-none-eabi-gcc.exe'
)
if (-not $gccExe) {
    throw '未在 STM32CubeCLT 路径下找到 arm-none-eabi-gcc.exe。'
}

$cmakeDir = Split-Path -Parent $cmakeExe
$ninjaDir = Split-Path -Parent $ninjaExe
$gccBinDir = Split-Path -Parent $gccExe
$gnuToolsRoot = Split-Path -Parent $gccBinDir

$env:PATH = "$cmakeDir;$ninjaDir;$gccBinDir;$env:PATH"
$env:CMAKE_MAKE_PROGRAM = $ninjaExe
$env:GCC_ARM_PATH = $gccBinDir
$env:GNU_TOOLS_FOR_STM32 = $gnuToolsRoot

Write-Info "项目目录：$ProjectRoot"
Write-Info "构建类型：$buildType"
Write-Info "cmake：$cmakeExe"
Write-Info "ninja：$ninjaExe"
Write-Info "GCC：$gccExe"

$buildLogDir = Join-Path $ProjectRoot 'logs\build'
if (-not (Test-Path -LiteralPath $buildLogDir)) {
    New-Item -ItemType Directory -Path $buildLogDir -Force | Out-Null
}
$timestamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$configureLog = Join-Path $buildLogDir ("configure_{0}_{1}.log" -f $buildType.ToLower(), $timestamp)
$buildLog = Join-Path $buildLogDir ("build_{0}_{1}.log" -f $buildType.ToLower(), $timestamp)

Invoke-ExternalCommand -Executable $cmakeExe -Arguments @('--preset', $buildType) -WorkingDirectory $ProjectRoot -LogFile $configureLog
Invoke-ExternalCommand -Executable $cmakeExe -Arguments @('--build', '--preset', $buildType, '--parallel', [Environment]::ProcessorCount.ToString()) -WorkingDirectory $ProjectRoot -LogFile $buildLog

$artifactPaths = Get-BuildArtifactPaths -BuildType $buildType
if (-not (Test-Path -LiteralPath $artifactPaths.ElfFile)) {
    throw "编译完成，但未找到 ELF：$($artifactPaths.ElfFile)"
}

Write-Success "编译完成：$($artifactPaths.ElfFile)"
Write-Info "配置日志：$configureLog"
Write-Info "构建日志：$buildLog"

$flashIndex = Show-ArrowMenu -Title '是否进行 J-Link 烧录？' -Options @('是', '否') -DefaultIndex 1
if ($flashIndex -ne 0) {
    Write-Info '已跳过烧录。'
    exit 0
}

$jlinkRoot = Read-ExistingPath -Prompt '请输入 J-Link 安装路径'
$jlinkExe = Resolve-ExecutableFromRoot -Root $jlinkRoot -CandidateNames @('JLink.exe', 'JLinkExe.exe') -PreferredRelativePaths @(
    'JLink.exe',
    'JLinkExe.exe'
)
if (-not $jlinkExe) {
    throw '未在指定路径下找到 J-Link Commander 可执行文件。'
}

$probeList = Get-JLinkProbeList -JLinkExe $jlinkExe
$selectedProbe = Select-JLinkProbe -ProbeList $probeList
Write-Info ("已选择 J-Link：SN={0} {1}" -f $selectedProbe.Serial, $selectedProbe.ProductName)

Invoke-JLinkFlash -JLinkExe $jlinkExe -FirmwarePath $artifactPaths.ElfFile -SerialNumber $selectedProbe.Serial
