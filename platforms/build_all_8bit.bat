@echo off
rem Builds the 8-bit platforms (the ones that use game_8bit), then lists the ones that failed.
rem Platforms with generated assets run build\build_gen.bat, the others build\build.bat.
rem Returns 0 when all of them built, 1 otherwise.
setlocal enabledelayedexpansion

set "PLATFORMS=atari7800 atari8bit colecovision gamegear mastersystem msx nabu nabu_tcp nes sg1000 ti99 vectrex"
set "FAILED="

for %%P in (%PLATFORMS%) do (
    set "SCRIPT=build.bat"
    if exist "%~dp0%%P\build\build_gen.bat" set "SCRIPT=build_gen.bat"
    echo.
    echo ===== Building %%P =====
    pushd "%~dp0%%P\build"
    rem its own cmd, so variables a platform script sets do not reach the next platform
    cmd /c .\!SCRIPT!
    if errorlevel 1 set "FAILED=!FAILED! %%P"
    popd
)

echo.
if defined FAILED (
    echo Build failed for:!FAILED!
    exit /b 1
)
echo All 8-bit platforms built.
exit /b 0
