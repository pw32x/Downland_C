@echo off
pushd "%~dp0.."
C:\Windows\System32\wsl.exe make clean -f build/Makefile_32X
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
