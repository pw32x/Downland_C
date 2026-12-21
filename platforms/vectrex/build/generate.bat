@echo off
setlocal
rem Makes generated\ from downland.rom, with DLExporter, and the sound effects from the
rem recordings in the root sounds folder. DLExporter empties generated\ first.

pushd "%~dp0.."
call ..\shared\tools\DLExporter\build_and_run.bat -vectrex
python tools\coco2ay.py ..\..\sounds generated
rem -B: no __pycache__ folder for the vector_lists.py it imports
if not errorlevel 1 python -B tools\make_vectrex_data.py ..\..\downland.rom generated
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
