@echo off
pushd "%~dp0.."
"%DEVKITPRO_GBA%\msys2\usr\bin\make.exe" -f build\makefile clean
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
