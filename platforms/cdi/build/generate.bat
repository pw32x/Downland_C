@echo off
setlocal
rem Makes generated\ from downland.rom: the sprites, resources and background draw commands
rem (DLExporter, which empties generated\ first), then the sound effects (DLSoundGenerator),
rem packed into generated\SFX.BIN and generated\sfx_clips.h with psxavenc
rem (https://github.com/WonderfulToolchain/psxavenc)

if not defined PSXAVENC_PATH (
    echo PSXAVENC_PATH is not set. Set it to the psxavenc executable. See README.md
    exit /b 1
)

set "GAIN=1.5"
set "RATE=18900"

pushd "%~dp0.."
call ..\shared\tools\DLExporter\build_and_run.bat -cdi -background-draw-commands
if errorlevel 1 goto done

rem the pickup at full level is a bit loud
call ..\shared\tools\DLSoundGenerator\build_and_run.bat -out generated\sounds -volume pickup 0.45
if errorlevel 1 goto done
python tools\sfx\build_sfx.py --sounds generated\sounds --psxavenc "%PSXAVENC_PATH%" --gain %GAIN% --rate %RATE% --out generated
:done
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
