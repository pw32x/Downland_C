@echo off
rem Generates the assets, then builds the game. Stops if generating failed.

call "%~dp0generate.bat" || exit /b 1
call "%~dp0build.bat"
exit /b %ERRORLEVEL%
