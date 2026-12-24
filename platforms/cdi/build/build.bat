@echo off
setlocal

if not defined CDI_SDK_PATH (
    echo CDI_SDK_PATH is not set. Set it to your CD-i SDK folder. See README.md
    exit /b 1
)

where make >nul 2>&1
if errorlevel 1 (
    echo make was not found on the PATH. Install MSYS2 and put its usr\bin folder on the PATH. See README.md
    exit /b 1
)

pushd "%~dp0.."
set PATH=%CDI_SDK_PATH%\dos\bin;%PATH%
make -f build\Makefile
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
