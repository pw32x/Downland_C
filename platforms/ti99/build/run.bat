@echo off
setlocal
rem Runs Downland in Classic99 (which has the 32KB memory expansion on by default). With no
rem argument it builds out\downland8.bin first and runs that; an argument is a cartridge file
rem to run instead (without building). Classic99 needs the 8.bin at the end of the file name
rem to know the cartridge's banking.
rem Classic99 is started in its own folder, so it uses its own settings (classic99.ini there).
rem The TI99_TOOLS environment variable is the folder holding classic99\.
if not defined TI99_TOOLS (
    echo TI99_TOOLS is not set. Set it to the folder holding classic99. See readme.MD
    exit /b 1
)
set "CLASSIC99_PROGRAM=%TI99_TOOLS%\classic99\classic99.exe"
if not exist "%CLASSIC99_PROGRAM%" (
    echo Classic99 was not found: "%CLASSIC99_PROGRAM%"
    exit /b 1
)
set "CLASSIC99_FOLDER=%TI99_TOOLS%\classic99"
set "CARTRIDGE=%~f1"
if "%CARTRIDGE%"=="" (
    call "%~dp0build.bat"
    if errorlevel 1 exit /b 1
    set "CARTRIDGE=%~dp0..\out\downland8.bin"
)
start "" /D "%CLASSIC99_FOLDER%" "%CLASSIC99_PROGRAM%" -rom "%CARTRIDGE%"
