@echo off
rem Creates, or recreates, the NMake project for the debug device build in build_arm\debug.
rem "build\build_device.bat debug" compiles it.
call "%~dp0build\create_device_project.bat" debug
exit /b %ERRORLEVEL%
