@echo off
rem Builds the sketch. The game sources come from \game; everything built goes to out\.

setlocal
call "%~dp0arduino_cli.bat"
if errorlevel 1 exit /b 1

"%ARDUINO_CLI%" compile ^
    --fqbn %FQBN% ^
    --library "%GAME_FOLDER%" ^
    --build-path "%~dp0..\out\build" ^
    "%~dp0.."

exit /b %ERRORLEVEL%
