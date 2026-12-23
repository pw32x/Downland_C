@echo off
setlocal
rem Makes the sound effects in generated\sounds from downland.rom, with DLSoundGenerator.

pushd "%~dp0.."
call ..\shared\tools\DLSoundGenerator\build_and_run.bat -out generated\sounds -aiff -bits 16
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
