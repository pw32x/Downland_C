@echo off
rem Runs on a 16 KB 400/800. run_8bit.bat xl runs on a 64 KB 800XL.
setlocal
set "MACHINE_OPTIONS=/defprofile:800 /hardware:800 /memsize:16K"
if /i "%~1"=="xl" set "MACHINE_OPTIONS=/defprofile:xl /hardware:800xl /memsize:64K"
start "" "%ATARI8BIT_TOOLS%\altirra\Altirra64.exe" %MACHINE_OPTIONS% /ntsc /cart "%~dp0..\out\atari800\dl_a400.car"
