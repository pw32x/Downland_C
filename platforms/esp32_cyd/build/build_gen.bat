@echo off
rem Builds the game. There are no assets to generate: the game sources come from \game
rem and the rom is read off the SD card, so there's no generate.bat to call.

call "%~dp0build.bat"
exit /b %ERRORLEVEL%
