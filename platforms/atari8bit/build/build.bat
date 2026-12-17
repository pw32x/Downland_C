@echo off
rem Builds both cartridges, the 5200 and the 400/800.
rem Run generate.bat once first.
setlocal
set "RESULT=0"
call "%~dp0build_5200.bat" %*
if errorlevel 1 set "RESULT=1"
call "%~dp0build_atari8bit.bat" %*
if errorlevel 1 set "RESULT=1"
exit /b %RESULT%
