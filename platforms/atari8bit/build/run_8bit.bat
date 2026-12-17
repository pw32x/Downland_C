@echo off
rem Builds the computer cartridge and runs it in Altirra.
rem
rem   run_8bit.bat [xl]
rem
rem By default it's a 16 KB 400/800. xl makes it a 64 KB 800XL.
setlocal
if "%ATARI8BIT_TOOLS%"=="" (
    echo Set the ATARI8BIT_TOOLS environment variable to the folder holding llvm-mos\ and altirra\.
    exit /b 1
)
set ALTIRRA=%ATARI8BIT_TOOLS%\altirra\Altirra64.exe
if not exist "%ALTIRRA%" (
    echo Altirra isn't at %ALTIRRA%.
    exit /b 1
)
set MACHINE_OPTIONS=/defprofile:800 /hardware:800 /memsize:16K
if /i "%~1"=="xl" (
    set MACHINE_OPTIONS=/defprofile:xl /hardware:800xl /memsize:64K
)
call "%~dp0build_atari8bit.bat"
if errorlevel 1 exit /b 1
start "" "%ALTIRRA%" %MACHINE_OPTIONS% /ntsc /cart "%~dp0..\out\atari800\dl_a400.car"
