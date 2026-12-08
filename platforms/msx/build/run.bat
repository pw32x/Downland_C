@echo off
setlocal
rem Runs Downland in openMSX with the free C-BIOS MSX1 machine. With no argument it builds
rem out\Downland_msx.rom first and runs that; an argument is a rom file to run instead
rem (without building). The rom uses the ASCII16 mapper, which openMSX has to be told.
rem The MSX_TOOLS environment variable is the folder holding openmsx\.
if not defined MSX_TOOLS (
    echo MSX_TOOLS is not set. Set it to the folder holding openmsx. See README.md
    exit /b 1
)
set "OPENMSX_PROGRAM=%MSX_TOOLS%\openmsx\openmsx.exe"
if not exist "%OPENMSX_PROGRAM%" (
    echo openMSX was not found: "%OPENMSX_PROGRAM%"
    exit /b 1
)
set "ROM=%~f1"
if "%ROM%"=="" (
    call "%~dp0build.bat"
    if errorlevel 1 exit /b 1
    set "ROM=%~dp0..\out\Downland_msx.rom"
)
start "" "%OPENMSX_PROGRAM%" -machine C-BIOS_MSX1 -cart "%ROM%" -romtype ASCII16
