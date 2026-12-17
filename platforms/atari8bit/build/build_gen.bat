@echo off
rem Generates the assets, then builds both cartridges.

pushd "%~dp0"

call .\generate.bat
call .\build.bat
set "RESULT=%ERRORLEVEL%"

popd
exit /b %RESULT%
