@echo off
rem Cleans the 8-bit platforms (the ones that use game_8bit), then lists the ones that failed.
rem Platforms with generated assets run build\reset.bat, the others build\clean.bat.
rem Returns 0 when all of them cleaned, 1 otherwise.
setlocal enabledelayedexpansion

set "PLATFORMS=atari7800 atari8bit colecovision gamegear mastersystem msx nabu nabu_tcp nes sg1000 ti99 vectrex"
set "FAILED="

for %%P in (%PLATFORMS%) do (
    set "SCRIPT=clean.bat"
    if exist "%~dp0%%P\build\reset.bat" set "SCRIPT=reset.bat"
    echo.
    echo ===== Cleaning %%P =====
    pushd "%~dp0%%P\build"
    rem its own cmd, so variables a platform script sets do not reach the next platform
    cmd /c .\!SCRIPT!
    if errorlevel 1 set "FAILED=!FAILED! %%P"
    popd
)

echo.
if defined FAILED (
    echo Clean failed for:!FAILED!
    exit /b 1
)
echo All 8-bit platforms cleaned.
exit /b 0
