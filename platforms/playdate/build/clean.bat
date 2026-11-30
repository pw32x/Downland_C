@echo off
setlocal
rem Deletes what the device and simulator builds compiled, and the out folder.
rem The projects in build_arm and build_vs are kept, so the next build only compiles.
call "%~dp0setup_visual_studio.bat" || exit /b 1
pushd "%~dp0.."

set "RESULT=0"
for %%C in (release debug) do (
    if exist build_arm\%%C\Makefile (
        cmake --build build_arm\%%C --target clean
        if errorlevel 1 set "RESULT=1"
    )
)
if exist build_vs\Downland.sln (
    cmake --build build_vs --config Release --target clean
    if errorlevel 1 set "RESULT=1"
    cmake --build build_vs --config Debug --target clean
    if errorlevel 1 set "RESULT=1"
)
if exist out rmdir /s /q out
if exist out set "RESULT=1"

popd
exit /b %RESULT%
