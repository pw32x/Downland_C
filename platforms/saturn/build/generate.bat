@echo off
setlocal
rem Makes the sound effects in generated\sounds from downland.rom, with DLSoundGenerator.
rem 8.3 names for the CD

pushd "%~dp0.."
call ..\shared\tools\DLSoundGenerator\build_and_run.bat -out generated\sounds -name transition trnsitin -name climb_down climb_dn
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
