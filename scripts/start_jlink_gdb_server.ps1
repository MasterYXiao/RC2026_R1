param(
    [string]$JLinkDir = '',
    [string]$ServerExe = '',
    [string]$Device = 'STM32F407IGHx',
    [string]$Interface = 'SWD',
    [int]$SpeedKHz = 4000,
    [int]$GdbPort = 2331,
    [int]$SwoPort = 2332,
    [int]$TelnetPort = 2333,
    [string]$SerialNumber = ''
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Resolve-ServerExe {
    param(
        [string]$CandidateExe,
        [string]$CandidateDir
    )

    if ($CandidateExe) {
        if (-not (Test-Path -LiteralPath $CandidateExe)) {
            throw "J-Link GDB Server not found: $CandidateExe"
        }
        return (Resolve-Path -LiteralPath $CandidateExe).Path
    }

    if ($CandidateDir) {
        $candidate = Join-Path $CandidateDir 'JLinkGDBServerCL.exe'
        if (Test-Path -LiteralPath $candidate) {
            return $candidate
        }
    }

    $command = Get-Command JLinkGDBServerCL.exe -ErrorAction SilentlyContinue
    if ($command) {
        return $command.Source
    }

    $defaultPath = 'D:\robot\software\jlink_864\JLink_V864\JLinkGDBServerCL.exe'
    if (Test-Path -LiteralPath $defaultPath) {
        return $defaultPath
    }

    throw 'J-Link GDB Server not found. Pass -ServerExe / -JLinkDir or add it to PATH.'
}

$resolvedServerExe = Resolve-ServerExe -CandidateExe $ServerExe -CandidateDir $JLinkDir

$arguments = @()
$arguments += '-device'
$arguments += $Device
$arguments += '-if'
$arguments += $Interface
$arguments += '-speed'
$arguments += $SpeedKHz
$arguments += '-port'
$arguments += $GdbPort
$arguments += '-swoport'
$arguments += $SwoPort
$arguments += '-telnetport'
$arguments += $TelnetPort
$arguments += '-singlerun'
$arguments += '-strict'
$arguments += '-nogui'

if ($SerialNumber) {
    $arguments += @('-select', "USB=$SerialNumber")
}

& $resolvedServerExe @arguments
