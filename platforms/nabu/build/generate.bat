@echo off
rem Generates the assets into generated\: tile maps, tiles, font, strings and resources from
rem downland.rom (the shared DLExporter), then the sprites from
rem platforms\res\sprites\1bit (the shared 1bitpng2c)

pushd "%~dp0.."

call ..\..\tools\DLExporter\build_and_run.bat -tms9918 -background-draw-commands

call ..\..\tools\1bitpng2c\build_and_run.bat ..\res\sprites\1bit generated

popd
