@echo off
setlocal
rem Makes generated\ from downland.rom, with DLExporter, and the sound effects
rem (DLSoundGenerator, then make_pokey_sounds.py for POKEY). DLExporter empties generated\ first.

pushd "%~dp0.."
call ..\shared\tools\DLExporter\build_and_run.bat -atari8bit -background-draw-commands
call ..\shared\tools\DLSoundGenerator\build_and_run.bat -out generated\sounds
python -B tools\make_pokey_sounds.py generated\sounds generated
python -B tools\make_atari8bit_data.py generated
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
