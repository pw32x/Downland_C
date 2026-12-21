@echo off
rem Generates the assets into generated\ from downland.rom (the shared DLExporter)

pushd "%~dp0.."

call ..\shared\tools\DLExporter\build_and_run.bat -nes

popd
