@echo off
rem Generates the assets into generated\: tile maps, tiles, font, strings and resources from
rem downland.rom (the shared DLExporter), then the sprites from res\ (png2c)

pushd "%~dp0.."

call ..\..\tools\DLExporter\build_and_run.bat -tms9918 -background-draw-commands

dotnet build tools\png2c\png2c.csproj -c Debug --nologo -v quiet

pushd res
call .\convertToC.bat
popd

popd
