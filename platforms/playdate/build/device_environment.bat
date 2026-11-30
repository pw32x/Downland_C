@echo off
rem Prepares the calling script for a device build: checks the environment variables, puts the
rem Visual Studio tools and the ARM compiler on the PATH, and sets DEVICE_BUILD_FOLDER and DEVICE_BUILD_TYPE.
rem Argument: release (the default) or debug. Callers use setlocal, so the changes stay local to them.
if not defined PLAYDATE_SDK_PATH (
    echo PLAYDATE_SDK_PATH is not set. Set it to the Playdate SDK folder. See README.md
    exit /b 1
)
if not defined PLAYDATE_ARM_GCC_PATH (
    echo PLAYDATE_ARM_GCC_PATH is not set. Set it to the folder holding arm-none-eabi-gcc.exe. See README.md
    exit /b 1
)

set "DEVICE_CONFIGURATION=%~1"
if "%DEVICE_CONFIGURATION%"=="" set "DEVICE_CONFIGURATION=release"
if /i "%DEVICE_CONFIGURATION%"=="release" (
    set "DEVICE_BUILD_TYPE=Release"
) else if /i "%DEVICE_CONFIGURATION%"=="debug" (
    set "DEVICE_BUILD_TYPE=Debug"
) else (
    echo Unknown device build "%DEVICE_CONFIGURATION%". Use release or debug.
    exit /b 1
)
set "DEVICE_BUILD_FOLDER=%~dp0..\build_arm\%DEVICE_CONFIGURATION%"

call "%~dp0setup_visual_studio.bat" || exit /b 1

rem the Playdate SDK's arm.cmake finds the ARM compiler on the PATH
set "PATH=%PLAYDATE_ARM_GCC_PATH%;%PATH%"
exit /b 0
