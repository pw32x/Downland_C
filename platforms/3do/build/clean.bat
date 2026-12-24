@echo off
pushd "%~dp0.."
call build\make.bat clean
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
