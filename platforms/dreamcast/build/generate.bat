@echo off
setlocal
rem Makes the sound effects in generated\sounds from downland.rom, with DLSoundGenerator.

rem mono, because KallistiOS's stereo loader writes the last few samples to the wrong place
rem the pickup at full level is a bit loud here
pushd "%~dp0.."
call ..\shared\tools\DLSoundGenerator\build_and_run.bat -out generated\sounds -bits 16 -volume pickup 0.45
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
