@echo off
setlocal
rem Makes the sound effects in generated\sounds from downland.rom, with DLSoundGenerator.
rem maxmod loops run and climbing from the .wav files' loops.

pushd "%~dp0.."
call ..\shared\tools\DLSoundGenerator\build_and_run.bat -out generated\sounds -rate 22050 -bits 16 -loop
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
