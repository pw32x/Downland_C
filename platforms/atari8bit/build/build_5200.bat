@echo off
rem Builds out\atari5200\dl_5200.car, the 5200 cartridge.
rem Arguments go to make.
rem Run generate.bat once first.
rem Needs make and Python on the path, and ATARI8BIT_TOOLS set.
setlocal
if "%ATARI8BIT_TOOLS%"=="" (
    echo Set the ATARI8BIT_TOOLS environment variable to the folder holding llvm-mos\ and altirra\.
    exit /b 1
)
make -C "%~dp0.." -f build/Makefile MACHINE=atari5200 ATARI8BIT_TOOLS=%ATARI8BIT_TOOLS:\=/% %*
