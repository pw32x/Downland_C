@echo off
rem Flashes the board and opens its serial output.
rem   run.bat COM5
rem Run it with no port to see the ports the CLI can see.

setlocal
call "%~dp0arduino_cli.bat"
if errorlevel 1 exit /b 1

set "PORT=%~1"

if not defined PORT (
    echo Pass the display's port, for example: run.bat COM5
    echo.
    echo Ports found:
    "%ARDUINO_CLI%" board list
    exit /b 1
)

if not exist "%~dp0..\out\build\esp32_cyd.ino.bin" (
    echo No build in out\. Run build.bat first.
    exit /b 1
)

echo Flashing %PORT%...
"%ARDUINO_CLI%" upload --fqbn %FQBN% --port %PORT% --input-dir "%~dp0..\out\build" "%~dp0.."
if errorlevel 1 (
    echo.
    echo If that said "Wrong boot mode detected", the board's auto-reset does not pull
    echo GPIO0 low. Put it in download mode by hand - hold BOOT, tap RST, release RST,
    echo release BOOT - then run: flash.bat %PORT%
    exit /b 1
)

echo.
echo Serial output on %PORT%. Ctrl-C to stop.
"%ARDUINO_CLI%" monitor --port %PORT% --config baudrate=115200

exit /b 0
