@echo off
rem Builds gamedata\SFX.BIN and src\sfx_clips.h from the Downland WAV files.
rem Uses psxavenc from https://github.com/WonderfulToolchain/psxavenc

if not defined PSXAVENC_PATH (
    echo PSXAVENC_PATH is not set. Set it to the psxavenc executable. See readme.MD
    pause
    exit /b 1
)

set "SOUNDS=%~dp0..\..\..\..\sounds"
set "GAIN=1.5"
set "RATE=18900"

python "%~dp0build_sfx.py" --sounds "%SOUNDS%" --psxavenc "%PSXAVENC_PATH%" --gain %GAIN% --rate %RATE%
if errorlevel 1 pause
