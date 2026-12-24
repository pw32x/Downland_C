@echo off
setlocal
rem Generates the assets into generated\: tile maps, tiles, sprites, font, strings and resources
rem from downland.rom (the shared DLExporter), and the sound effects (DLSoundGenerator, then
rem coco2ay for the AY). DLExporter empties generated\ first.

pushd "%~dp0.."

call ..\shared\tools\DLExporter\build_and_run.bat -tms9918 -background-draw-commands
if errorlevel 1 goto done

call ..\shared\tools\DLSoundGenerator\build_and_run.bat -out generated\sounds
if errorlevel 1 goto done

python ..\shared\sound_8bit\ay\coco2ay.py -z80 generated\sounds generated

:done
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
