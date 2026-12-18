@echo off
rem Builds out\downland_m5.rom, the cartridge.
rem Arguments go to make.
rem Run generate.bat once first.
rem Needs make and Python on the path, and M5_SDCC_PATH set.
setlocal
if "%M5_SDCC_PATH%"=="" (
    echo Set the M5_SDCC_PATH environment variable to the SDCC 4.6 folder.
    exit /b 1
)
make -C "%~dp0.." -f build/Makefile M5_SDCC_PATH=%M5_SDCC_PATH:\=/% %*
