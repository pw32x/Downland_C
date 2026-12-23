@echo off
rem Rebuilds from scratch, ignoring the cached objects in out\build.

setlocal
call "%~dp0arduino_cli.bat"
if errorlevel 1 exit /b 1

"%ARDUINO_CLI%" compile ^
    --clean ^
    --fqbn %FQBN% ^
    --library "%GAME_FOLDER%" ^
    --build-path "%~dp0..\out\build" ^
    "%~dp0.."

exit /b %ERRORLEVEL%
