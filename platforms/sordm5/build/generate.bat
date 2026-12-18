@echo off
setlocal
rem Makes generated\ from downland.rom, with DLExporter, and from platforms\res\sprites\1bit,
rem with 1bitpng2c. DLExporter empties generated\ first.

pushd "%~dp0.."
call ..\..\tools\DLExporter\build_and_run.bat -sordm5
python tools\make_m5_data.py generated
call ..\..\tools\1bitpng2c\build_and_run.bat ..\res\sprites\1bit generated
python tools\pack_sprites.py generated
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
