@echo off
if not defined SEGA32X_EMULATOR_PATH (
    echo SEGA32X_EMULATOR_PATH is not set. Set it to your 32X emulator. See readme.MD
    exit /b 1
)
start "" "%SEGA32X_EMULATOR_PATH%" "%~dp0..\out\Downland.32x"
