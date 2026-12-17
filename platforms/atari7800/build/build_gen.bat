@echo off
rem Generates the assets, then builds the cartridge.

pushd "%~dp0"

call .\generate.bat
call .\build.bat
set "RESULT=%ERRORLEVEL%"

popd
exit /b %RESULT%
