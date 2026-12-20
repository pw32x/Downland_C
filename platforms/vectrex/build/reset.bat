@echo off
rem Removes the build output (out\ and any out_* folders) and the generated assets (generated\).
rem Run generate.bat and build.bat to make them again.

call "%~dp0clean.bat"

pushd "%~dp0.."
if exist generated rmdir /s /q generated
popd
