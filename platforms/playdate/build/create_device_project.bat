@echo off
setlocal
rem Creates, or recreates, the NMake project for the device build in build_arm\release or build_arm\debug.
rem Argument: release (the default) or debug.
call "%~dp0device_environment.bat" %1 || exit /b 1

if not exist "%DEVICE_BUILD_FOLDER%\" mkdir "%DEVICE_BUILD_FOLDER%"
pushd "%DEVICE_BUILD_FOLDER%"
cmake ..\.. -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=%DEVICE_BUILD_TYPE% "--toolchain=%PLAYDATE_SDK_PATH%\C_API\buildsupport\arm.cmake"
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
