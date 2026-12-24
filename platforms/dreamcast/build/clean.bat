@echo off
title Build
pushd "%~dp0"
dreamsdk-runner "make clean"
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
