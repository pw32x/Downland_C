@echo off
setlocal
rem Makes generated\ from downland.rom, with DLExporter. DLExporter empties generated\ first.

pushd "%~dp0.."
call ..\shared\tools\DLExporter\build_and_run.bat -sordm5
python tools\make_m5_data.py generated
python tools\pack_sprites.py generated
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
