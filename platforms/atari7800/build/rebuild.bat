@echo off
rem Deletes the build output, then builds the cartridge. The generated assets are kept.

pushd "%~dp0"

call .\clean.bat
call .\build.bat
set "RESULT=%ERRORLEVEL%"

popd
exit /b %RESULT%
