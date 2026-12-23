@echo off
setlocal
rem Makes the sound effects from downland.rom (DLSoundGenerator), then packs them into
rem generated\SFX.BIN and generated\sfx_clips.h with psxavenc (https://github.com/WonderfulToolchain/psxavenc)

if not defined PSXAVENC_PATH (
    echo PSXAVENC_PATH is not set. Set it to the psxavenc executable. See README.md
    exit /b 1
)

set "GAIN=1.5"
set "RATE=18900"

rem the pickup at full level is a bit loud
pushd "%~dp0.."
call ..\shared\tools\DLSoundGenerator\build_and_run.bat -out generated\sounds -volume pickup 0.45
if errorlevel 1 goto done
python tools\sfx\build_sfx.py --sounds generated\sounds --psxavenc "%PSXAVENC_PATH%" --gain %GAIN% --rate %RATE% --out generated
:done
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
