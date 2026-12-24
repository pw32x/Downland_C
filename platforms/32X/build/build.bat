@echo off

if not exist "C:\Windows\System32\wsl.exe" (
    echo wsl.exe was not found. The 32X builds inside WSL. See readme.MD
    exit /b 1
)

pushd "%~dp0.."
C:\Windows\System32\wsl.exe make -f build/Makefile_32X
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
