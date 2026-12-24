@echo off
setlocal
rem Makes generated\ from downland.rom, with DLExporter, and the sound effects (DLSoundGenerator,
rem then coco2ay for the AY). DLExporter empties generated\ first.

pushd "%~dp0.."
call ..\shared\tools\DLExporter\build_and_run.bat -vectrex
if errorlevel 1 goto done

call ..\shared\tools\DLSoundGenerator\build_and_run.bat -out generated\sounds
if errorlevel 1 goto done

python ..\shared\sound_8bit\ay\coco2ay.py -vectrex generated\sounds generated
if errorlevel 1 goto done

rem -B: no __pycache__ folder for the vector_lists.py it imports
python -B tools\make_vectrex_data.py ..\..\downland.rom generated

:done
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
