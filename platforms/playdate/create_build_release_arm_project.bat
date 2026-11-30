@echo off
rem Creates, or recreates, the NMake project for the release device build in build_arm\release.
rem build\build_device.bat compiles it.
call "%~dp0build\create_device_project.bat" release
exit /b %ERRORLEVEL%
