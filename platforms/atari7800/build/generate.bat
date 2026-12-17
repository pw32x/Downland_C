@echo off
setlocal
rem Makes generated\ from downland.rom, with DLExporter.
rem DLExporter empties generated\ first. build.bat makes the sounds again.

pushd "%~dp0.."
call ..\..\tools\DLExporter\build_and_run.bat -atari7800
python tools\make_atari7800_data.py generated ..\..\game_8bit\terrain_tiles.c
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
