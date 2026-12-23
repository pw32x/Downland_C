@echo off
rem Flashes the board without resetting it first, for boards whose auto-reset circuit
rem does not pull GPIO0 low. Put the board in download mode by hand before running this:
rem hold BOOT, tap RST, release RST, release BOOT. Then:
rem   flash.bat COM5

setlocal
call "%~dp0arduino_cli.bat"
if errorlevel 1 exit /b 1

set "PORT=%~1"

if not defined PORT (
    echo Pass the display's port, for example: flash.bat COM5
    exit /b 1
)

if not exist "%~dp0..\out\build\esp32_cyd.ino.bin" (
    echo No build in out\. Run build.bat first.
    exit /b 1
)

rem --before no-reset leaves the board in the download mode it was put into by hand.
"%ESPTOOL%" --chip esp32 --port %PORT% --baud 115200 --before no-reset --after hard-reset ^
    write-flash -z --flash-mode keep --flash-freq keep --flash-size keep ^
    0x1000 "%~dp0..\out\build\esp32_cyd.ino.bootloader.bin" ^
    0x8000 "%~dp0..\out\build\esp32_cyd.ino.partitions.bin" ^
    0xe000 "%BOOT_APP0%" ^
    0x10000 "%~dp0..\out\build\esp32_cyd.ino.bin"

exit /b %ERRORLEVEL%
