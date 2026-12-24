@echo off

if not defined DEVKITPRO_GBA (
    echo DEVKITPRO_GBA is not set. Set it to your devkitPro folder. See README.md
    exit /b 1
)
if not exist "%DEVKITPRO_GBA%\msys2\usr\bin\make.exe" (
    echo DEVKITPRO_GBA does not point at devkitPro: "%DEVKITPRO_GBA%\msys2\usr\bin\make.exe" was not found.
    exit /b 1
)

pushd "%~dp0.."
"%DEVKITPRO_GBA%\msys2\usr\bin\make.exe" -f build\makefile
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
