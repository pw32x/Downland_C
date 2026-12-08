@echo off
call "%~dp0build.bat" clean
call "%~dp0build.bat" -j4
