@echo off
rem Generates the assets, then builds the game.

rem from the build folder, since some build.bat files expect to run there
pushd "%~dp0"

call .\generate.bat
call .\build.bat
set "RESULT=%ERRORLEVEL%"

popd
exit /b %RESULT%
