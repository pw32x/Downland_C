@echo off
setlocal
rem Makes generated\ from downland.rom, with DLExporter, and the sound effects .wav files
rem (DLSoundGenerator). DLExporter empties generated\ first. build.bat turns the .wav files into
rem the sound data.

pushd "%~dp0.."
call ..\shared\tools\DLExporter\build_and_run.bat -atari8bit -background-draw-commands
call ..\shared\tools\DLSoundGenerator\build_and_run.bat -out generated\sounds
python tools\make_atari8bit_data.py generated
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
