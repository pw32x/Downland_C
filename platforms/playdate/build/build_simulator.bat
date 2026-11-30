@echo off
setlocal
rem Compiles the release version of the game for the Playdate Simulator into out\simulator\Downland.pdx.
rem The first time, it also creates the Visual Studio solution in build_vs. After that it only compiles;
rem the build reruns cmake by itself when CMakeLists.txt changes.
rem Needs the Playdate SDK (PLAYDATE_SDK_PATH) and Visual Studio 2022.
if not exist "%~dp0..\build_vs\Downland.sln" (
    call "%~dp0create_simulator_project.bat" || exit /b 1
)

call "%~dp0setup_visual_studio.bat" || exit /b 1

pushd "%~dp0.."
cmake --build build_vs --config Release
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
