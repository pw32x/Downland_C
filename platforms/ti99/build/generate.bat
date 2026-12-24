@echo off
setlocal
rem Generates the assets into generated\: tile maps, tiles, sprites, font, strings and resources
rem from downland.rom (the shared DLExporter)

pushd "%~dp0.."

call ..\shared\tools\DLExporter\build_and_run.bat -tms9918 -background-draw-commands

set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
