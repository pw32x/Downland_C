@echo off

where make >nul 2>&1
if errorlevel 1 (
    echo make was not found on the PATH. Install MSYS2 and put its usr\bin folder on the PATH. See readme.MD
    exit /b 1
)

pushd "%~dp0.."
make -f build/Makefile 
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
