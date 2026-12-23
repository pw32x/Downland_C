@echo off
setlocal
rem Removes the build output (clean.bat) and the generated assets (generated\).
rem Run generate.bat and build.bat to make them again.
call "%~dp0clean.bat" || exit /b 1

pushd "%~dp0.."
if exist generated rmdir /s /q generated
popd
