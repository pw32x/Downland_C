@echo off
setlocal
rem Removes the build output (out\) and the generated assets (generated\).
rem Run generate.bat and build.bat to make them again.

rem clean.bat too, since the .pdx is only made when the game gets linked again
call "%~dp0clean.bat" || exit /b 1

pushd "%~dp0.."
if exist generated rmdir /s /q generated
popd
