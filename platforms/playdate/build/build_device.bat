@echo off
setlocal
rem Compiles the game for the Playdate device into out\device\Downland.pdx.
rem Argument: release (the default) or debug.
rem The first time, it also creates the NMake project in build_arm\release or build_arm\debug.
rem After that it only compiles; nmake reruns cmake by itself when CMakeLists.txt changes.
rem Needs the Playdate SDK (PLAYDATE_SDK_PATH), the ARM compiler (PLAYDATE_ARM_GCC_PATH),
rem and Visual Studio 2022 for nmake and cmake.
call "%~dp0device_environment.bat" %1 || exit /b 1

if not exist "%DEVICE_BUILD_FOLDER%\Makefile" (
    call "%~dp0create_device_project.bat" %DEVICE_CONFIGURATION% || exit /b 1
)

pushd "%DEVICE_BUILD_FOLDER%"
nmake
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
