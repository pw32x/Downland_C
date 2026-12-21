@echo off
setlocal
rem Makes generated\ from downland.rom, with DLExporter.
rem DLExporter empties generated\ first. build.bat makes the sounds again.

pushd "%~dp0.."
call ..\shared\tools\DLExporter\build_and_run.bat -atari8bit -background-draw-commands
python tools\make_atari8bit_data.py generated
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
