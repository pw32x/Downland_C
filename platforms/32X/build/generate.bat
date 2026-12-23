@echo off
setlocal
rem Makes the sound effects in generated\sounds from downland.rom, with DLSoundGenerator.
rem signed 8 bit samples with no header, at 22050Hz

pushd "%~dp0.."
call ..\shared\tools\DLSoundGenerator\build_and_run.bat -out generated\sounds -raw -rate 22050
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
