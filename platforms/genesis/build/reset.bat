@echo off
rem Removes the build output (out\) and the generated assets (generated\).
rem Run generate.bat and build.bat to make them again.

pushd "%~dp0.."

if exist out rmdir /s /q out
if exist generated rmdir /s /q generated

popd
