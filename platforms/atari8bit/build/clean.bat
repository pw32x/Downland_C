@echo off
rem Deletes the build output (the out\ folder)

pushd "%~dp0.."
make clean -f build/Makefile
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
