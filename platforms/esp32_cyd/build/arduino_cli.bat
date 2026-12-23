@echo off
rem Finds the Arduino CLI and the ESP32 tools, and sets the variables the other scripts use:
rem ARDUINO_CLI, FQBN, GAME_FOLDER, and ESPTOOL and BOOT_APP0 for flash.bat.
rem Needs ESP32_CYD_TOOLS set (see platforms\set_environment_variables.bat).

if not defined ESP32_CYD_TOOLS (
    echo ESP32_CYD_TOOLS is not set. Run platforms\set_environment_variables.bat,
    echo then open a new command prompt.
    exit /b 1
)

set "ARDUINO_CLI=%ESP32_CYD_TOOLS%\arduino-cli\arduino-cli.exe"

if not exist "%ARDUINO_CLI%" (
    echo Arduino CLI not found at "%ARDUINO_CLI%".
    echo See platforms\esp32_cyd\readme.md for how to install it.
    exit /b 1
)

rem The Cheap Yellow Display is a plain ESP32-WROOM-32 board.
rem The CH340 on it needs the slower upload speed.
set "FQBN=esp32:esp32:esp32:UploadSpeed=115200"

rem Where the game sources are read from. The Arduino build treats \game as a library, so
rem it compiles the .c files at its top level and adds it to the include path. It writes
rem nothing there: the objects go to the build path that build.bat passes.
set "GAME_FOLDER=%~dp0..\..\..\game"

rem Where the CLI keeps the board support, for flash.bat. The newest of each is used.
for /f "delims=" %%D in ('"%ARDUINO_CLI%" config get directories.data') do set "ARDUINO_DATA=%%D"

for /f "delims=" %%V in ('dir /b /on "%ARDUINO_DATA%\packages\esp32\tools\esptool_py" 2^>nul') do (
    set "ESPTOOL=%ARDUINO_DATA%\packages\esp32\tools\esptool_py\%%V\esptool.exe"
)

for /f "delims=" %%V in ('dir /b /on "%ARDUINO_DATA%\packages\esp32\hardware\esp32" 2^>nul') do (
    set "BOOT_APP0=%ARDUINO_DATA%\packages\esp32\hardware\esp32\%%V\tools\partitions\boot_app0.bin"
)

exit /b 0
