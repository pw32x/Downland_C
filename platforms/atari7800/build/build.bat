@echo off
rem Builds out\downland.a78, the cartridge.
rem Arguments go to make.
rem Run generate.bat once first.
rem Needs make and Python on the path, and ATARI7800_TOOLS set.
setlocal
if "%ATARI7800_TOOLS%"=="" (
    echo Set the ATARI7800_TOOLS environment variable to the folder holding llvm-mos\ and a7800\.
    exit /b 1
)
make -C "%~dp0.." -f build/Makefile ATARI7800_TOOLS=%ATARI7800_TOOLS:\=/% %*
