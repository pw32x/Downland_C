@echo off
rem Builds the 5200 version and runs it in Altirra.
rem /defprofile:5200 maps the keyboard to the 5200 stick. Without it only fire works.
setlocal
if "%ATARI8BIT_TOOLS%"=="" (
    echo Set the ATARI8BIT_TOOLS environment variable to the folder holding llvm-mos\ and altirra\.
    exit /b 1
)
set ALTIRRA=%ATARI8BIT_TOOLS%\altirra\Altirra64.exe
if not exist "%ALTIRRA%" (
    echo Altirra isn't at %ALTIRRA%.
    exit /b 1
)
call "%~dp0build_5200.bat"
if errorlevel 1 exit /b 1
start "" "%ALTIRRA%" /defprofile:5200 /hardware:5200 /ntsc /cart "%~dp0..\out\atari5200\dl_5200.car"
