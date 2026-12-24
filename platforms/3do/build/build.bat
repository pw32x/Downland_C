@echo off
pushd "%~dp0.."
call build\make.bat
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
