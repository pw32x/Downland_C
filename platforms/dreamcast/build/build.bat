@echo off
title Build

where dreamsdk-runner >nul 2>&1
if errorlevel 1 (
    echo dreamsdk-runner was not found on the PATH. Install DreamSDK. See README.md
    exit /b 1
)

pushd "%~dp0"
dreamsdk-runner "make"
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
