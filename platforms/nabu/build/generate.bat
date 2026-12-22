@echo off
rem Generates the assets into generated\: tile maps, tiles, sprites, font, strings and resources
rem from downland.rom (the shared DLExporter), and the sound effects from the recordings in the
rem root sounds folder. DLExporter empties generated\ first.

pushd "%~dp0.."

call ..\shared\tools\DLExporter\build_and_run.bat -tms9918 -background-draw-commands
python ..\shared\sound_8bit\ay\coco2ay.py -z80 ..\..\sounds generated

popd
