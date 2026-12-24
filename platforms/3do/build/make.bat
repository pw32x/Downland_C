@echo off
call build\activate-env.bat || exit /b 1
make.exe %* -f build\makefile
set "RESULT=%ERRORLEVEL%"
set arg0=%0
if [%arg0:~2,1%]==[:] pause
exit /b %RESULT%
