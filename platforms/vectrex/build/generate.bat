@echo off
setlocal
rem Makes generated\ from downland.rom, with DLExporter, and the sound effects (DLSoundGenerator,
rem then coco2ay for the AY). DLExporter empties generated\ first.

pushd "%~dp0.."
call ..\shared\tools\DLExporter\build_and_run.bat -vectrex
call ..\shared\tools\DLSoundGenerator\build_and_run.bat -out generated\sounds
python ..\shared\sound_8bit\ay\coco2ay.py -vectrex generated\sounds generated
rem -B: no __pycache__ folder for the vector_lists.py it imports
if not errorlevel 1 python -B tools\make_vectrex_data.py ..\..\downland.rom generated
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
