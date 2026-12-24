@echo off
setlocal
rem Makes generated\ from downland.rom, with DLExporter. DLExporter empties generated\ first.

pushd "%~dp0.."
call ..\shared\tools\DLExporter\build_and_run.bat -sordm5
if errorlevel 1 goto done

python -B tools\make_m5_data.py generated
if errorlevel 1 goto done

python -B tools\pack_sprites.py generated
:done
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
