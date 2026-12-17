@echo off
rem Builds the game and runs it in A7800.
rem
rem   run.bat [file.a78]
rem
rem With a file it runs that instead, without building.
setlocal
if "%ATARI7800_TOOLS%"=="" (
    echo Set the ATARI7800_TOOLS environment variable to the folder holding llvm-mos\ and a7800\.
    exit /b 1
)
set "A7800_FOLDER=%ATARI7800_TOOLS%\a7800"
if not exist "%A7800_FOLDER%\a7800.exe" (
    echo A7800 isn't at %A7800_FOLDER%\a7800.exe.
    exit /b 1
)
set "CARTRIDGE=%~f1"
if "%CARTRIDGE%"=="" (
    call "%~dp0build.bat"
    if errorlevel 1 exit /b 1
    set "CARTRIDGE=%~dp0..\out\downland.a78"
)
rem A7800 looks for its bios and settings in the current folder
start "" /D "%A7800_FOLDER%" "%A7800_FOLDER%\a7800.exe" a7800 -cart "%CARTRIDGE%" -skip_gameinfo -window
