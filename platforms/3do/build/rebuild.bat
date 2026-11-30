@echo off
call clean.bat || exit /b 1
call build.bat
exit /b %ERRORLEVEL%
