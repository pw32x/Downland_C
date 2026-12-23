@echo off
setlocal
rem Makes generated\ from downland.rom, with DLExporter, and the sound effects
rem (DLSoundGenerator, then make_tia_sounds.py for the TIA). DLExporter empties generated\ first.

pushd "%~dp0.."
call ..\shared\tools\DLExporter\build_and_run.bat -atari7800
call ..\shared\tools\DLSoundGenerator\build_and_run.bat -out generated\sounds
python -B tools\make_tia_sounds.py generated\sounds generated
python -B tools\make_atari7800_data.py generated
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
