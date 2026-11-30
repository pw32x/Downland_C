@echo off
setlocal
rem Creates, or refreshes, the Visual Studio solution for the Playdate Simulator in build_vs.
rem Needs the Playdate SDK (PLAYDATE_SDK_PATH) and Visual Studio 2022.
if not defined PLAYDATE_SDK_PATH (
    echo PLAYDATE_SDK_PATH is not set. Set it to the Playdate SDK folder. See README.md
    exit /b 1
)

call "%~dp0setup_visual_studio.bat" || exit /b 1

pushd "%~dp0.."
cmake -S . -B build_vs
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
