@echo off
rem Removes the build output (out\). Run build.bat to make it again.

pushd "%~dp0.."

if exist out rmdir /s /q out

popd
