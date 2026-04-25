@echo off
setlocal

set "PROJECT_ROOT=%~dp0.."
cd /d "%PROJECT_ROOT%"

set "CONFIG=Debug"
set "JOBS=16"
set "BUILD_DIR=builds\gcc\debug"
set "HEX_PATH=%BUILD_DIR%\RSCF_C.hex"
set "JLINK_EXE=D:\robot\software\jlink_864\JLink_V864\JLink.exe"
set "FLASH_PY=.codex\skills\bfd-flash-programmer\scripts\jlink_flash.py"

echo ========================================
echo RSCF_C Build and Flash
echo ========================================
echo [INFO] Project root: %CD%
echo [INFO] Config: %CONFIG%
echo [INFO] Jobs: %JOBS%

if not exist "%JLINK_EXE%" (
    echo [FAIL] Missing J-Link executable: %JLINK_EXE%
    exit /b 1
)

if not exist "%FLASH_PY%" (
    echo [FAIL] Missing flash helper: %FLASH_PY%
    exit /b 1
)

echo [INFO] Building %CONFIG%
cmake --build --preset %CONFIG% -j %JOBS%
if errorlevel 1 (
    echo [FAIL] Build failed.
    exit /b %errorlevel%
)

if not exist "%HEX_PATH%" (
    echo [FAIL] Missing firmware: %HEX_PATH%
    exit /b 1
)

echo [INFO] Flashing %HEX_PATH%
set "JLINK_EXE=%JLINK_EXE%"
python "%FLASH_PY%" --firmware "%HEX_PATH%" --device STM32F407IGHx --address 0x08000000 --interface SWD --speed 4000
if errorlevel 1 (
    echo [FAIL] Flash failed.
    exit /b %errorlevel%
)

echo [OK] Build and flash finished.
exit /b 0
