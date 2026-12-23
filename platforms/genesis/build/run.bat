@echo off
if not defined GENESIS_EMULATOR_PATH (
    echo GENESIS_EMULATOR_PATH is not set. Set it to your Genesis emulator. See readme.MD
    exit /b 1
)
start "" "%GENESIS_EMULATOR_PATH%" "%~dp0..\out\Downland.bin"
