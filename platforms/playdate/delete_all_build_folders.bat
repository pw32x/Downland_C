@echo off
rem Deletes every build folder: the device projects (build_arm), the Visual Studio solution (build_vs),
rem and the built games (out). The next build recreates the projects.
pushd "%~dp0"
if exist build_arm rmdir /s /q build_arm
if exist build_vs rmdir /s /q build_vs
if exist out rmdir /s /q out
set "RESULT=0"
if exist build_arm set "RESULT=1"
if exist build_vs set "RESULT=1"
if exist out set "RESULT=1"
popd
exit /b %RESULT%
