param(
    [string]$OpenOcdExe = '',
    [string]$ConfigFile = '',
    [string]$HexFile = ''
)

$ErrorActionPreference = 'Stop'

if (-not $OpenOcdExe) {
    $command = Get-Command openocd.exe -ErrorAction SilentlyContinue
    if ($command) {
        $OpenOcdExe = $command.Source
    }
}

if (-not $OpenOcdExe -or -not (Test-Path -LiteralPath $OpenOcdExe)) {
    throw 'OpenOCD executable not found.'
}

if (-not $ConfigFile -or -not (Test-Path -LiteralPath $ConfigFile)) {
    throw "OpenOCD config file not found: $ConfigFile"
}

if (-not $HexFile -or -not (Test-Path -LiteralPath $HexFile)) {
    throw "HEX file not found: $HexFile"
}

$configFileForOpenOcd = ($ConfigFile -replace '\\', '/')
$hexFileForOpenOcd = ($HexFile -replace '\\', '/')

$arguments = @(
    '-f', $configFileForOpenOcd,
    '-c', "init; reset halt; flash write_image erase $hexFileForOpenOcd 0x08000000; reset halt; shutdown"
)

& $OpenOcdExe @arguments
exit $LASTEXITCODE
