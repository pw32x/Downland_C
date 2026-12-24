@echo off
setlocal
rem Makes generated\ from downland.rom, with DLExporter, and the sound effects
rem (DLSoundGenerator, then make_tia_sounds.py for the TIA). DLExporter empties generated\ first.

pushd "%~dp0.."
call ..\shared\tools\DLExporter\build_and_run.bat -atari7800
if errorlevel 1 goto done

call ..\shared\tools\DLSoundGenerator\build_and_run.bat -out generated\sounds
if errorlevel 1 goto done

python -B tools\make_tia_sounds.py generated\sounds generated
if errorlevel 1 goto done

python -B tools\make_atari7800_data.py generated
:done
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
